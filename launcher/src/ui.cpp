// ui.cpp - see ui.h. Phase 1 actions run the tools\ scripts through engine_command():
//   Install / Build  tools\build.ps1 -WhatIf, then tools\build.ps1 for real (set shadow)
//   Play             tools\phase2_play_manual.ps1 -NoRecord -ShotEvery 0 (the jogar.bat route)
//   Open saves       the game's savedata0 folder in the system file manager
//   Diagnostics      tools\collect-diagnostics.ps1, then its folder
#include "ui.h"

#include "engine.h"
#include "project.h"

#include <SDL3/SDL.h>
#include "imgui.h"

#include <mutex>
#include <string>
#include <vector>

namespace {

enum class Task { None, Check, Build, Play, Diag };

// build.ps1 stages as logged in logs\20_stage_times.tsv, weighted by measured seconds (2026-12-17 run)
struct Stage { const char *name; float seconds; };
const Stage kStages[] = {{"build_firmware", 10}, {"build_add", 29},       {"build_import", 1},
                         {"build_analyze", 126}, {"build_recompile", 237}, {"build_build", 9}};
const char *kBuildSet = "shadow";
const size_t kLogMax = 2000;

SDL_Window *g_window = nullptr;
Project g_project;
Settings g_settings;
bool g_ready = false;
Job g_job;
Task g_task = Task::None;
std::vector<std::string> g_log;
std::string g_status;
std::string g_stage_log;        // logs\20_stage_times.tsv
size_t g_stage_offset = 0;      // its size when the build started
float g_progress = 0.0f;
Uint64 g_next_poll = 0;
std::string g_diag_zip;

std::mutex g_pick_mu;           // SDL may call the file dialog callback on another thread
std::string *g_pick_target = nullptr;
std::string g_pick_result;
bool g_pick_done = false;

void log_line(const std::string &line) {
    g_log.push_back(line);
    if (g_log.size() > kLogMax) g_log.erase(g_log.begin(), g_log.begin() + (g_log.size() - kLogMax));
}

size_t file_size(const std::string &path) {
    SDL_PathInfo info;
    return SDL_GetPathInfo(path.c_str(), &info) ? (size_t)info.size : 0;
}

bool run(Task task, const std::string &script, const std::vector<std::string> &args, const char *status) {
    std::vector<std::string> cmd = engine_command(g_project.root, script, args);
    if (cmd.empty()) {
        g_status = "This platform needs the Phase 2 engine (tools/chronovan.py).";
        return false;
    }
    log_line("> " + script);
    if (!g_job.start(cmd, g_project.root)) {
        g_job.take_lines(g_log);
        g_status = "Could not start " + script + ".";
        g_task = Task::None;
        return false;
    }
    g_task = task;
    g_status = status;
    return true;
}

std::vector<std::string> build_args(bool what_if) {
    std::vector<std::string> a = {"-Pkg", g_settings.pkg, "-Rif", g_settings.rif, "-Pup", g_settings.pup, "-Set", kBuildSet};
    if (what_if) a.push_back("-WhatIf");
    return a;
}

void start_build() {
    std::string missing;
    if (!g_project.nativ_ready(missing)) { g_status = "Missing: " + missing + "."; return; }
    if (g_settings.pkg.empty() || g_settings.rif.empty() || g_settings.pup.empty()) {
        g_status = "Pick your PKG, RIF and PSVUPDAT.PUP first.";
        return;
    }
    g_settings.save();
    g_progress = 0.0f;
    run(Task::Check, "build.ps1", build_args(true), "Checking your files and the patch set...");
}

// progress from the stage lines build.ps1 appended since the build started
void poll_stages() {
    size_t size = 0;
    void *data = SDL_LoadFile(g_stage_log.c_str(), &size);
    if (!data) return;
    std::string text(static_cast<const char *>(data), size);
    SDL_free(data);
    if (g_stage_offset > text.size()) g_stage_offset = 0;
    std::string fresh = text.substr(g_stage_offset);
    float total = 0, done = 0;
    for (const Stage &s : kStages) {
        total += s.seconds;
        if (fresh.find(std::string(s.name) + "\t") != std::string::npos) done += s.seconds;
    }
    g_progress = total > 0 ? 0.97f * done / total : 0.0f;   // the last 3 %: publishing the build to the out folder
}

void on_job_finished() {
    int code = g_job.exit_code();
    Task task = g_task;
    g_task = Task::None;
    switch (task) {
    case Task::Check:
        if (code != 0) { g_status = "The check failed: see the log below."; break; }
        g_stage_log = g_project.path(std::string("logs") + kSep + "20_stage_times.tsv");
        g_stage_offset = file_size(g_stage_log);
        run(Task::Build, "build.ps1", build_args(false), "Building the game (about 7 to 9 minutes)...");
        break;
    case Task::Build:
        if (code == 0) { g_progress = 1.0f; g_status = "Installed. Press Play."; }
        else g_status = "The build failed: see the log below and logs\\20_<stage>.log.";
        break;
    case Task::Play:
        g_status = code == 0 ? "Game closed." : "The game ended with code " + std::to_string(code) + ": see logs\\40_play_manual_*.log.";
        break;
    case Task::Diag:
        if (code == 0 && !g_diag_zip.empty()) {
            g_status = "Diagnostics ready: " + g_diag_zip;
            SDL_OpenURL(file_url(g_project.path("out")).c_str());
        } else g_status = "Could not make the diagnostics ZIP: see the log below.";
        break;
    case Task::None:
        break;
    }
}

void SDLCALL on_file_picked(void *, const char *const *files, int) {
    std::lock_guard<std::mutex> lock(g_pick_mu);
    g_pick_result = (files && files[0]) ? files[0] : "";   // NULL: error; empty list: cancelled
    g_pick_done = true;
}

void pick_file(std::string *target, const SDL_DialogFileFilter *filters, int nfilters) {
    {
        std::lock_guard<std::mutex> lock(g_pick_mu);
        g_pick_target = target;
        g_pick_done = false;
    }
    SDL_ShowOpenFileDialog(on_file_picked, nullptr, g_window, filters, nfilters, nullptr, false);
}

void file_row(const char *label, std::string &value, const SDL_DialogFileFilter *filters, int nfilters, bool busy) {
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    ImGui::SameLine(ImGui::GetFontSize() * 9);
    ImGui::SetNextItemWidth(-ImGui::GetFontSize() * 6);
    ImGui::BeginDisabled(true);
    std::string shown = value.empty() ? "(not chosen)" : value;
    ImGui::InputText("##path", &shown[0], shown.size() + 1, ImGuiInputTextFlags_ReadOnly);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(busy);
    if (ImGui::Button("Browse...", ImVec2(-1, 0))) pick_file(&value, filters, nfilters);
    ImGui::EndDisabled();
    ImGui::PopID();
}

void apply_style() {
    ImGui::StyleColorsDark();
    ImGuiStyle &st = ImGui::GetStyle();
    st.WindowRounding = 0.0f;
    st.FrameRounding = 6.0f;
    st.GrabRounding = 6.0f;
    st.FramePadding = ImVec2(10, 7);
    st.ItemSpacing = ImVec2(10, 9);
    ImVec4 *c = st.Colors;
    const ImVec4 accent(0.16f, 0.62f, 0.68f, 1.0f), accent_hi(0.22f, 0.74f, 0.80f, 1.0f);   // ChronoVan teal
    c[ImGuiCol_WindowBg] = ImVec4(0.07f, 0.08f, 0.10f, 1.0f);
    c[ImGuiCol_Button] = accent;
    c[ImGuiCol_ButtonHovered] = accent_hi;
    c[ImGuiCol_ButtonActive] = ImVec4(0.12f, 0.50f, 0.55f, 1.0f);
    c[ImGuiCol_PlotHistogram] = accent_hi;
    c[ImGuiCol_Header] = ImVec4(0.16f, 0.62f, 0.68f, 0.45f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.16f, 0.62f, 0.68f, 0.65f);
    c[ImGuiCol_NavCursor] = accent_hi;
}

} // namespace

bool app_init(SDL_Window *window) {
    g_window = window;
    apply_style();
    g_ready = g_project.load();
    if (!g_ready) { g_status = g_project.error; return false; }
    g_settings.load();
    g_status = g_project.build_installed() ? "Installed. Press Play." : "Not installed yet: pick your files, then Install.";
    return true;
}

void app_shutdown() {
    if (g_task == Task::Play) g_job.release();   // closing the launcher does not close the game
    else g_job.kill();
}

void app_frame() {
    // finished file dialog
    {
        std::lock_guard<std::mutex> lock(g_pick_mu);
        if (g_pick_done) {
            if (g_pick_target && !g_pick_result.empty()) { *g_pick_target = g_pick_result; g_settings.save(); }
            g_pick_done = false;
            g_pick_target = nullptr;
        }
    }
    // job output and state
    std::vector<std::string> lines;
    g_job.take_lines(lines);
    for (const std::string &l : lines) {
        log_line(l);
        const std::string tag = "attach this to the bug report: ";   // collect-diagnostics.ps1's last line
        if (g_task == Task::Diag && l.compare(0, tag.size(), tag) == 0) g_diag_zip = l.substr(tag.size());
    }
    if (g_task == Task::Build && SDL_GetTicks() >= g_next_poll) { poll_stages(); g_next_poll = SDL_GetTicks() + 500; }
    if (g_task != Task::None && g_job.finished()) on_job_finished();

    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("ChronoVan", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.6f);
    ImGui::TextUnformatted("ChronoVan");
    ImGui::PopFont();
    ImGui::TextDisabled("Native PC port built from your own copy with Project Nativ");
    ImGui::Separator();

    const bool busy = g_task != Task::None;
    if (g_ready) {
        const bool installed = g_project.build_installed();
        ImGui::Text("Build: %s  (%s)", g_project.play_build.c_str(), installed ? "installed" : "not installed");
        std::string missing;
        if (!g_project.nativ_ready(missing)) ImGui::TextColored(ImVec4(0.95f, 0.70f, 0.30f, 1), "Missing: %s", missing.c_str());

        static const SDL_DialogFileFilter pkg_f[] = {{"PS Vita package", "pkg"}, {"All files", "*"}};
        static const SDL_DialogFileFilter any_f[] = {{"All files", "*"}};
        static const SDL_DialogFileFilter pup_f[] = {{"PS Vita firmware", "PUP"}, {"All files", "*"}};
        ImGui::Spacing();
        file_row("Game PKG", g_settings.pkg, pkg_f, 2, busy);
        file_row("License (RIF)", g_settings.rif, any_f, 1, busy);
        file_row("Firmware PUP", g_settings.pup, pup_f, 2, busy);
        ImGui::Spacing();

        const float w = (ImGui::GetContentRegionAvail().x - 3 * ImGui::GetStyle().ItemSpacing.x) / 4;
        const ImVec2 size(w, ImGui::GetFontSize() * 2.6f);
        ImGui::BeginDisabled(busy);
        if (ImGui::Button(installed ? "Rebuild" : "Install", size)) start_build();
        ImGui::SameLine();
        ImGui::BeginDisabled(!installed);
        if (ImGui::Button("Play", size)) run(Task::Play, "phase2_play_manual.ps1", {"-NoRecord", "-ShotEvery", "0"}, "Game running...");
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Open saves", size)) {
            std::string dir = g_project.save_dir();
            if (dir_exists(dir)) SDL_OpenURL(file_url(dir).c_str());
            else g_status = "No saves yet: play once first. Backups of each session go to out\\saves.";
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(busy);
        if (ImGui::Button("Diagnostics", size)) {
            g_diag_zip.clear();
            run(Task::Diag, "collect-diagnostics.ps1", {}, "Collecting diagnostics...");
        }
        ImGui::EndDisabled();

        ImGui::Spacing();
        if (g_task == Task::Build || g_task == Task::Check || g_progress > 0.0f)
            ImGui::ProgressBar(g_task == Task::Check ? -1.0f * (float)ImGui::GetTime() : g_progress, ImVec2(-1, 0));
        // only the check and the diagnostics can be cancelled: killing a real build would leave the patched files in
        // tools\nativ\runtime (build.ps1 puts yours back only when it ends on its own)
        if ((g_task == Task::Check || g_task == Task::Diag) && ImGui::Button("Cancel")) {
            g_job.kill();
            g_task = Task::None;
            g_status = "Cancelled.";
        }
    }
    ImGui::TextWrapped("%s", g_status.c_str());

    ImGui::Spacing();
    if (ImGui::CollapsingHeader("Log")) {
        ImGui::BeginChild("log", ImVec2(0, 0), ImGuiChildFlags_Borders);
        for (const std::string &l : g_log) ImGui::TextUnformatted(l.c_str());
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) ImGui::SetScrollHereY(1.0f);
        ImGui::EndChild();
    }
    ImGui::End();
}
