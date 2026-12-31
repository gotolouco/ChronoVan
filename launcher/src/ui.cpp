// ui.cpp - see ui.h. Phase 1 actions run the tools\ scripts through engine_command():
//   Build / Rebuild    tools\setup.ps1 when Nativ, its toolchain, the venv or Git are missing, then tools\build.ps1 -WhatIf,
//                      then tools\build.ps1 for real (the set of builds.json's play build)
//   Play               tools\phase2_play_manual.ps1: no recording, no screenshots
//   Saves              the game's savedata0 folder in the system file manager
//   Diagnostics        tools\collect-diagnostics.ps1, then its folder
// Look: the Figma frame "ChronoVan Launcher" (960 x 640) exported to assets\launcher\ui at 2x: base.png is the screen
// without the parts that change, every other PNG is one control in one state, drawn at the design's own position.
// The grid is scaled to the window (u = pixels per design unit); text is Truculenta (assets\fonts, OFL).
#include "ui.h"

#include "engine.h"
#include "input_profiles.h"
#include "project.h"
#include "texture.h"
#include "update.h"

#include <SDL3/SDL.h>
#include "imgui.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace {

enum class Task { None, Setup, Check, Build, Play, Diag };
enum class Panel { None, Log, Settings, Controls };

// build.ps1 stages as logged in logs\20_stage_times.tsv, weighted by the seconds of a first install (clean builds of 1689 s
// and 2144 s). A rebuild reuses compiled objects, so its last stage takes seconds and the bar jumps to the end.
struct Stage { const char *name; const char *label; float seconds; };
const Stage kStages[] = {{"build_firmware", "preparing", 20}, {"build_add", "unpacking your game", 115}, {"build_import", "reading the game", 1},
                         {"build_analyze", "analysing the game", 218}, {"build_recompile", "converting the game", 320}, {"build_build", "compiling the game", 1244}};
const char *kReleases = "https://github.com/gotolouco/ChronoVan/releases";
const char *kHowToPlay = "https://github.com/gotolouco/ChronoVan#how-to-play";
// Sony's own page for the PS Vita system software (version 3.74, the one tools\nativ.lock expects); it offers PSVUPDAT.PUP
const char *kFirmwarePage = "https://www.playstation.com/support/hardware/psvita/system-software/";
const size_t kLogMax = 2000;
const double kNeedGB = 15;          // free space a build needs (Nativ library + out\)
const Uint64 kForceAfterMs = 90000; // a cancelled build that got Ctrl+C and has not stopped by itself by then is ended by force
const Uint64 kForceIfNotSentMs = 10000;  // the same when the Ctrl+C could not be sent (or the helper has not answered)
const float kDesignW = 960.0f, kDesignH = 640.0f;

// sprite names in assets\launcher\ui (all 2x)
const char *kSprites[] = {"base", "stamp_red", "stamp_green", "browse", "browse_hover", "play", "play_hover", "play_disabled",
                          "install", "install_hover", "install_disabled", "rebuild", "rebuild_hover", "rebuild_disabled",
                          "saves", "saves_hover", "saves_disabled", "diag", "diag_hover", "diag_disabled", "log", "log_hover",
                          "log_open", "log_open_hover", "settings", "settings_hover", "spark", "progress_fill", "icon_refresh",
                          "icon_refresh_disabled", "icon_download", "icon_download_disabled", "small", "small_hover", "small_disabled",
                          // gold masks (white where the art is gold) for the shine: whole screen, the track, one per control
                          "glint_base", "glint_track", "glint_play", "glint_small", "glint_log", "glint_settings", "glint_browse",
                          "idle_track"};   // the background texture where the progress track is, shown while idle

SDL_Window *g_window = nullptr;
SDL_GPUDevice *g_gpu = nullptr;
Project g_project;
std::vector<std::string> g_languages;   // what the game runs in (the pack's LANGUAGES); empty: no choice is shown
Settings g_settings;
bool g_ready = false;
Job g_job;
Task g_task = Task::None;
Panel g_panel = Panel::None;
std::vector<std::string> g_log;
std::string g_status;
std::string g_stage_log;        // logs\20_stage_times.tsv
size_t g_stage_offset = 0;      // its size when the build started
float g_progress = 0.0f;
const char *g_stage_now = "";   // label of the stage running now
int g_stage_idx = 0;            // its number, 1..6
int g_patch_k = 0, g_patch_n = 0;   // dry run: patches checked so far, patches in the set
std::string g_setup_step;       // setup.ps1: its last "[setup k/n] <step>" line, as "k of n: <step>"
Uint64 g_cancel_at = 0;         // when the player cancelled a real build (0: not cancelling)
bool g_cancel_reported = false; // the --ctrl-c helper's answer is in the log
bool g_ask_running = false;     // show the "a build is already running" choice
bool g_ask_quit = false;        // show "Stop the build and quit?"
bool g_ask_setup = false;       // show what setup downloads and ask before it runs
std::string g_setup_missing;    // what nativ_ready said is missing, for that question
bool g_quit_ok = false;         // the player confirmed: the next close request quits
bool g_ask_failed = false;      // show the Retry / Copy diagnostics choice after a failed setup, check or build
bool g_diag_copy = false;       // the problem report was asked from that choice: its ZIP path goes to the clipboard
std::string g_missing_word;     // the game stopped at code the build lacks: its pack seed ("0x8165924c:thumb"), for Copy address
std::string g_ctl_sel = "keyboard";   // Controls: the profile shown
bool g_ask_reset = false;       // show "Reset to the standard layout?"
std::string g_reset_id;         // what it resets: one profile's id, or "" for all of them
bool g_ask_update = false;      // show "Replace ChronoVan?" before an update or a roll back
bool g_update_back = false;     // it asks about the roll back
struct BuildLock { unsigned long pid = 0; long long started = 0; size_t stages_offset = 0; } g_lock;
std::string g_logpath;          // logs\launcher\<stamp>.log: every log line of this launcher session
Uint64 g_next_poll = 0;
std::string g_diag_zip;

std::map<std::string, Texture> g_spr;

// ---- animation: procedural, timed after the Figma "motion_spec" frame; Settings > Animations turns it all off
struct Particle { ImVec2 p, v; float age, life, size, grav; ImU32 col; int kind; };   // kind 0 dot, 1 streak, 2 confetti
std::vector<Particle> g_parts;
float g_t = 0, g_dt = 0;
int g_was_installed = -1;   // -1: first frame
float g_stamp_age = 10;     // seconds since the stamp changed (stamp_slam)
float g_shine_age = 10;     // seconds since the PLAY shine started (play_shine)
float g_glint_at = 4;       // next idle glint on PLAY
bool g_play_hover_was = false;
bool g_confetti = false;    // install finished: burst on the next frame

// facts for the info panel, read again after every job and settings change
struct Info { std::string version, built, last_played, saves; } g_info;
// build_installed and nativ_ready look at the disk: asked once a second, not every frame (#11); refresh_info() asks again
struct Disk { bool installed = false, outdated = false, nativ = false, game = false; std::string missing; Uint64 next = 0; } g_disk;
std::string g_option_error;   // why the last change on the Controls page was not saved
ImFont *g_font = nullptr, *g_font_bold = nullptr;

std::mutex g_pick_mu;           // SDL may call the file dialog callback on another thread
std::string *g_pick_target = nullptr;
std::string g_pick_result;
bool g_pick_done = false;
std::string g_save_path;        // Log > Save as: chosen file (written on the main thread)
std::string g_save_text;        // the log as it was when Save as was pressed
std::string g_update_zip;       // Settings > Update from a zip: the chosen file

// one input file's state, checked again when its path changes and once a second (it can be moved or replaced)
struct Field { std::string path, name, size, reason; bool ok = false; Uint64 next = 0; };
Field g_fields[3];              // PKG, RIF, PUP

// ---------------------------------------------------------------------------------------------------------------------
// jobs

void log_line(const std::string &line) {
    // opened per line: SDL opens a file for writing without sharing, and the player must be able to read it meanwhile
    if (SDL_IOStream *f = g_logpath.empty() ? nullptr : SDL_IOFromFile(g_logpath.c_str(), "ab")) {
        SDL_WriteIO(f, line.data(), line.size());
        SDL_WriteIO(f, "\n", 1);
        SDL_CloseIO(f);
    }
    g_log.push_back(line);
    if (g_log.size() > kLogMax) g_log.erase(g_log.begin(), g_log.begin() + (g_log.size() - kLogMax));
}

size_t file_size(const std::string &path) {
    SDL_PathInfo info;
    return SDL_GetPathInfo(path.c_str(), &info) ? (size_t)info.size : 0;
}

const std::string &play_build() { return g_project.play_build; }

std::string read_all(const std::string &path) {
    size_t n = 0;
    void *d = SDL_LoadFile(path.c_str(), &n);
    std::string t = d ? std::string(static_cast<const char *>(d), n) : std::string();
    SDL_free(d);
    return t;
}

std::string when(SDL_Time t) {
    SDL_DateTime dt;
    if (!SDL_TimeToDateTime(t, &dt, true)) return "?";
    char b[32];
    SDL_snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d", dt.year, dt.month, dt.day, dt.hour, dt.minute);
    return b;
}

// newest modification time of the files matching pattern in dir; 0 when none
SDL_Time newest(const std::string &dir, const char *pattern, int *count = nullptr) {
    int n = 0;
    SDL_Time best = 0;
    char **names = SDL_GlobDirectory(dir.c_str(), pattern, 0, &n);
    for (int i = 0; i < n; ++i) {
        SDL_PathInfo pi;
        if (SDL_GetPathInfo((dir + kSep + names[i]).c_str(), &pi) && pi.modify_time > best) best = pi.modify_time;
    }
    SDL_free(names);
    if (count) *count = n;
    return best;
}

void refresh_info() {
    Info i;
    const std::string log = read_all(g_project.path("CHANGELOG.md"));
    size_t v = log.find("## [v");
    if (v != std::string::npos) i.version = log.substr(v + 4, log.find(']', v) - v - 4);
    SDL_PathInfo pi;
    const std::string exe = g_project.build_dir(play_build()) + kSep + "game_host.exe";
    i.built = SDL_GetPathInfo(exe.c_str(), &pi) ? when(pi.modify_time) : "not built yet";
    SDL_Time played = newest(g_project.path("logs"), "40_play_manual_*.log");
    i.last_played = played ? when(played) : "never";
    int slots = 0;
    newest(g_project.save_dir(), "data*.bin", &slots);
    i.saves = slots ? std::to_string(slots) + (slots == 1 ? " slot" : " slots") : "none yet";
    g_info = i;
    g_disk.next = 0;
}

const Disk &disk() {
    if (SDL_GetTicks() >= g_disk.next) {
        g_disk.installed = g_project.build_installed(play_build());
        if (g_task != Task::Build && !update::busy())   // both replace the files compared: reading them then can make them fail
            g_disk.outdated = g_disk.installed && build_outdated(g_project.root, play_build());
        g_disk.nativ = g_project.nativ_ready(g_disk.missing);
        const bool game = engine_process_running("game_host.exe");
        if (game != g_disk.game) {
            input::reload_settings();              // the rows lock or unlock on what the files hold now
            if (!game) g_option_error.clear();     // "the game just started" is over once it has closed
        }
        g_disk.game = game;
        g_disk.next = SDL_GetTicks() + 1000;
    }
    return g_disk;
}

bool run(Task task, const std::string &script, const std::vector<std::string> &args, const char *status) {
    std::vector<std::string> cmd = engine_command(g_project.root, script, args);
    if (cmd.empty()) {
        g_status = "This launcher does not run on this system yet.";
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

// build.ps1 -Set: builds.json names the play build <TitleId>_<set>, the folder build.ps1 publishes to
std::string play_set() {
    const std::string &b = play_build(), pre = g_project.title_id + "_";
    return b.compare(0, pre.size(), pre) == 0 ? b.substr(pre.size()) : b;   // not that shape: build.ps1 refuses it in the dry run
}

std::vector<std::string> build_args(bool what_if) {
    std::vector<std::string> a = {"-Pkg", g_settings.pkg, "-Rif", g_settings.rif, "-Pup", g_settings.pup, "-Set", play_set()};
    if (what_if) a.push_back("-WhatIf");
    return a;
}

std::vector<std::string> play_args() {
    return {"-NoRecord", "-ShotEvery", "0"};   // no recording, no screenshots
}

std::string human_size(Sint64 n) {
    char b[32];
    if (n >= (Sint64)1 << 30) SDL_snprintf(b, sizeof b, "%.2f GB", n / 1073741824.0);
    else if (n >= (Sint64)1 << 20) SDL_snprintf(b, sizeof b, "%.1f MB", n / 1048576.0);
    else SDL_snprintf(b, sizeof b, "%d bytes", (int)n);
    return b;
}

// i: 0 PKG (starts with 7F 50 4B 47, as build.ps1 checks), 1 RIF (512 bytes), 2 PUP (exists and can be read)
void check_field(int i, const std::string &path) {
    Field &f = g_fields[i];
    if (f.path == path && SDL_GetTicks() < f.next) return;
    f = Field();
    f.path = path;
    f.next = SDL_GetTicks() + 1000;
    if (path.empty()) return;
    const size_t slash = path.find_last_of("\\/");
    f.name = slash == std::string::npos ? path : path.substr(slash + 1);
    SDL_PathInfo pi;
    if (!SDL_GetPathInfo(path.c_str(), &pi) || pi.type != SDL_PATHTYPE_FILE) { f.reason = "moved or deleted: pick it again"; return; }
    f.size = human_size(pi.size);
    unsigned char m[4] = {};
    SDL_IOStream *io = SDL_IOFromFile(path.c_str(), "rb");
    if (!io) { f.reason = "cannot be read"; return; }
    const size_t got = SDL_ReadIO(io, m, sizeof m);
    SDL_CloseIO(io);
    if (i == 0 && (got < 4 || m[0] != 0x7F || m[1] != 'P' || m[2] != 'K' || m[3] != 'G')) f.reason = "not a PS Vita PKG file";
    else if (i == 1 && pi.size != 512) f.reason = "not a .rif: must be 512 bytes";
    else f.ok = true;
}

bool inputs_ok() { return g_fields[0].ok && g_fields[1].ok && g_fields[2].ok; }

// the lowest free space, in GB, of the drives a build writes to (-1: unknown); where gets that drive
double free_space(std::string &where) {
    double low = -1;
    for (std::string d : {g_project.library, g_project.root}) {
        if (!dir_exists(d) && d.size() > 3) d = d.substr(0, 3);   // the library is made by the first build: its drive
        const double gb = free_gb(d);
        if (gb >= 0 && (low < 0 || gb < low)) { low = gb; where = d.substr(0, 2); }
    }
    return low;
}

void reset_progress() {
    g_progress = 0.0f;
    g_stage_now = "";
    g_stage_idx = 0;
    g_patch_k = g_patch_n = 0;
}

// logs\build_running, written by build.ps1 (ConvertTo-Json: "pid":  1234, ...); true when that build is still running
long long json_number(const std::string &t, const char *key) {
    const size_t k = t.find(std::string("\"") + key + "\"");
    const size_t c = k == std::string::npos ? k : t.find(':', k);
    return c == std::string::npos ? -1 : std::strtoll(t.c_str() + c + 1, nullptr, 10);
}

bool running_build(BuildLock &l) {
    const std::string t = read_all(g_project.path(std::string("logs") + kSep + "build_running"));
    if (t.empty()) return false;
    const long long pid = json_number(t, "pid"), started = json_number(t, "started"), off = json_number(t, "stages_offset");
    if (pid <= 0 || started <= 0) return false;
    l.pid = (unsigned long)pid;
    l.started = started;
    l.stages_offset = off > 0 ? (size_t)off : 0;
    return engine_build_alive(l.pid, l.started);   // a lock whose process is gone: build.ps1 ignores it, so do we
}

void start_check() {
    reset_progress();
    run(Task::Check, "build.ps1", build_args(true), "Checking your files...");
}

void start_build() {
    std::string missing, drive;
    if (running_build(g_lock)) { g_ask_running = true; return; }   // never a second build over a running one
    if (!inputs_ok()) { g_status = "Pick a valid PKG, RIF and PSVUPDAT.PUP first."; return; }
    const double gb = free_space(drive);
    if (gb >= 0 && gb < kNeedGB) {
        char b[160];
        SDL_snprintf(b, sizeof b, "Only %.1f GB free on %s: a build needs about %.0f GB. Free some space first.", gb, drive.c_str(), kNeedGB);
        g_status = b;
        return;
    }
    g_settings.save();
    if (g_project.nativ_ready(missing)) { start_check(); return; }
    g_setup_missing = missing;
    g_ask_setup = true;   // nothing is downloaded before the player says yes
}

void begin_setup() {
    reset_progress();
    g_setup_step.clear();
    run(Task::Setup, "setup.ps1", {}, "Installing what the game needs first (about 300 MB to download, once)...");
}

// share of the bar (0..0.97; the last 3 %: publishing the build to the out folder) with `done` seconds of stages finished and
// the stage of `now` seconds running for t seconds: it creeps towards that stage's end and does not pass it
float build_fraction(float done, float now, float total, float t) {
    const float inside = now > 0 && t > 0 ? now * (1.0f - std::exp(-2.0f * t / now)) : 0.0f;
    return total > 0 ? 0.97f * (done + inside) / total : 0.0f;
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
    float total = 0, done = 0, now = 0;
    g_stage_now = "";
    g_stage_idx = 0;
    for (const Stage &s : kStages) {
        total += s.seconds;
        if (fresh.find(std::string(s.name) + "\t") != std::string::npos) done += s.seconds;
        else if (!*g_stage_now) { g_stage_now = s.label; g_stage_idx = (int)(&s - kStages) + 1; now = s.seconds; }
    }
    // the running stage started when the file was last written (the one before it ended): right after Attach too
    float t = 0;
    SDL_PathInfo info;
    SDL_Time clock;
    if (done > 0 && SDL_GetPathInfo(g_stage_log.c_str(), &info) && SDL_GetCurrentTime(&clock))
        t = (float)((clock - info.modify_time) / 1e9);
    g_progress = build_fraction(done, now, total, t);
}

// The game's log has "the run found a function the analysis missed: 0x8165924c thumb in seeds.txt (...)" when it stopped at code
// the build lacks. Returns that seed as the pack writes it ("0x8165924c:thumb"), or "" (no such line in this run, or the
// line is for a firmware module: its number is an offset, not for the pack). Only this run: back to its "> script" line.
std::string missed_function() {
    const std::string key = "the analysis missed: ";
    for (size_t i = g_log.size(); i-- > 0;) {
        const std::string &l = g_log[i];
        if (l.rfind("> phase2_play_manual.ps1", 0) == 0) break;
        const size_t p = l.find(key);
        if (p == std::string::npos) continue;
        const std::string rest = l.substr(p + key.size());   // "0x8165924c thumb in seeds.txt (re-run analyze ...)"
        const size_t a = rest.find(' ');
        const size_t b = a == std::string::npos ? a : rest.find(' ', a + 1);
        if (b == std::string::npos || rest.compare(b, 13, " in seeds.txt") != 0) return "";
        const std::string addr = rest.substr(0, a), kind = rest.substr(a + 1, b - a - 1);
        if (addr.size() < 3 || addr.compare(0, 2, "0x") != 0 || kind.empty()) return "";
        for (size_t k = 2; k < addr.size(); k++) {
            const char c = addr[k];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return "";
        }
        for (char c : kind) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return "";
        return addr + ":" + kind;
    }
    return "";
}

void on_job_finished() {
    int code = g_job.exit_code();
    struct Refresh { ~Refresh() { refresh_info(); } } refresh;   // whatever the job was, the facts may have changed
    Task task = g_task;
    g_task = Task::None;
    log_line("< exit code " + std::to_string(code));
    if (task != Task::Play) g_missing_word.clear();   // the Copy address button belongs to a game that stopped, not to a later failure
    if (task == Task::Build && g_cancel_at) {   // the cancelled build stopped by itself (build.ps1's finally block ran)
        g_cancel_at = 0;
        reset_progress();
        log_line("--- build.ps1 ended by itself (your files in tools\\nativ are back)");
        g_status = "Build cancelled. Press Rebuild to start again.";
        return;
    }
    switch (task) {
    case Task::Setup: {
        std::string missing;
        if (code == 0 && g_project.nativ_ready(missing)) { log_line("--- setup complete"); start_check(); break; }
        g_status = "Could not install what the game needs. Check your internet connection, then press Build again.";
        g_panel = Panel::Log;
        g_ask_failed = true;
        break;
    }
    case Task::Check:
        if (code != 0) { g_status = "Something is wrong with your files: open the log for details."; g_panel = Panel::Log; g_ask_failed = true; break; }
        g_stage_log = g_project.path(std::string("logs") + kSep + "20_stage_times.tsv");
        g_stage_offset = file_size(g_stage_log);
        run(Task::Build, "build.ps1", build_args(false),
            ("Building " + play_build() + ": about 30 to 40 minutes the first time.").c_str());
        break;
    case Task::Build:
        if (code == 0) { g_progress = 1.0f; g_stage_now = "done"; g_status = "Build finished. Press Play."; g_confetti = true; }
        else { g_status = "The build did not finish. Open the log for details, or send a problem report (Diagnostics)."; g_panel = Panel::Log; g_ask_failed = true; }
        break;
    case Task::Play:
        g_status = code == 0 ? "Game closed." : "The game closed unexpectedly. If it happens again, send a problem report (Diagnostics).";
        {   // the reader thread can queue its last lines after this frame's take_lines: the game's last words come first
            std::vector<std::string> rest;
            g_job.take_lines(rest);
            for (const std::string &l : rest) log_line(l);
        }
        g_missing_word.clear();
        if (code != 0) g_missing_word = missed_function();
        if (!g_missing_word.empty()) {
            g_status = "The game stopped at code this build does not have (" + g_missing_word.substr(0, g_missing_word.find(':')) +
                       "). Press Copy address and send it with a problem report (Diagnostics): it has to be added to the game's pack.";
            log_line("--- missing function " + g_missing_word + " (pack setting FUNCTION_SEEDS; see docs/STATUS.md)");
            g_ask_failed = true;
        }
        if (g_settings.minimize_on_play) { SDL_RestoreWindow(g_window); SDL_RaiseWindow(g_window); }
        break;
    case Task::Diag:
        if (code == 0 && !g_diag_zip.empty()) {
            g_status = "Problem report ready (the folder just opened): attach the ZIP to a bug report.";
            if (g_diag_copy) { SDL_SetClipboardText(g_diag_zip.c_str()); g_status += " Its path is on your clipboard."; }
            SDL_OpenURL(file_url(g_project.path("out")).c_str());
        } else { g_status = "Could not make the problem report: open the log for details."; g_panel = Panel::Log; }
        break;
    case Task::None:
        break;
    }
    g_diag_copy = false;
}

// Cancel. A dry run or a problem report changes nothing: ended at once. A real build is first asked to stop (Ctrl+C), so
// that build.ps1's finally block puts the working files in tools\nativ back; force ends it at once (no finally block).
void cancel_job(bool force) {
    if (g_task == Task::Build && !force && !g_cancel_at) {
        log_line("--- build cancelled by the player: asking build.ps1 to stop (Ctrl+C)");   // first: the log explains the rest
        if (g_job.interrupt()) {
            g_cancel_at = SDL_GetTicks();
            g_cancel_reported = false;
            g_status = "Stopping: putting your files back, this can take a minute...";
            return;
        }
        log_line("--- the Ctrl+C helper could not be started");
    }
    const bool build = g_task == Task::Build;
    g_job.kill();
    g_task = Task::None;
    g_cancel_at = 0;
    reset_progress();
    if (build) {
        log_line("--- build.ps1 ended by force: the next build puts your files in tools\\nativ back; the originals are in "
                 "logs\\build_saved\\<stamp>");
        g_status = "Build cancelled. Press Rebuild to start again.";
    } else {
        log_line("--- cancelled by the player");
        g_status = "Cancelled.";
    }
    refresh_info();
}

void SDLCALL on_save_picked(void *, const char *const *files, int) {
    std::lock_guard<std::mutex> lock(g_pick_mu);
    if (files && files[0]) g_save_path = files[0];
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

// ---------------------------------------------------------------------------------------------------------------------
// drawing on the design grid

ImDrawList *g_dl = nullptr;
ImVec2 g_org;   // top-left of the design grid on screen
float g_u = 1;  // pixels per design unit

ImVec2 P(float x, float y) { return ImVec2(g_org.x + x * g_u, g_org.y + y * g_u); }
float S(float v) { return v * g_u; }
ImU32 rgba(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }
const ImU32 kCream = IM_COL32(242, 229, 198, 255), kWhite = IM_COL32(255, 255, 255, 255), kGold = IM_COL32(232, 176, 58, 255),
            kAmber = IM_COL32(255, 196, 90, 255), kRed = IM_COL32(255, 112, 100, 255);

ImFont *font(bool bold) { ImFont *f = bold ? g_font_bold : g_font; return f ? f : ImGui::GetFont(); }

// a sprite at its design position; size is the PNG's (2x) size / 2
void sprite(const char *name, float x, float y, ImU32 tint = IM_COL32_WHITE) {
    auto it = g_spr.find(name);
    if (it == g_spr.end() || !it->second) return;
    const Texture &t = it->second;
    g_dl->AddImage((ImTextureID)(intptr_t)t.tex, P(x, y), P(x + t.w * 0.5f, y + t.h * 0.5f), ImVec2(0, 0), ImVec2(1, 1), tint);
}

bool anim() { return g_settings.animations; }
float hash01(int a, int b) {   // stable pseudo-random in 0..1 (a frame index and a slot give the same shape every time)
    unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}
ImU32 alpha(ImU32 c, float a) { return (c & 0x00ffffffu) | ((ImU32)(std::fmax(0.0f, std::fmin(1.0f, a)) * ((c >> 24) & 0xffu)) << 24); }

void emit(ImVec2 p, ImVec2 v, float life, float size, ImU32 col, float grav, int kind = 0) {
    if (g_parts.size() < 700) g_parts.push_back({p, v, 0, life, size, grav, col, kind});
}

// draws a sprite scaled around its centre (stamp slam, hover halo)
void sprite_scaled(const char *name, float x, float y, float scale, ImU32 tint) {
    auto it = g_spr.find(name);
    if (it == g_spr.end() || !it->second) return;
    const float w = it->second.w * 0.5f, h = it->second.h * 0.5f, cx = x + w * 0.5f, cy = y + h * 0.5f;
    g_dl->AddImage((ImTextureID)(intptr_t)it->second.tex, P(cx - w * scale * 0.5f, cy - h * scale * 0.5f),
                   P(cx + w * scale * 0.5f, cy + h * scale * 0.5f), ImVec2(0, 0), ImVec2(1, 1), tint);
}

// rim_glow: a pulsing gold halo of the control's own shape, under it (12 fps sine pulse)
void rim_glow(const char *name, float x, float y) {
    if (!anim()) return;
    const float pulse = 0.5f + 0.5f * std::sin(g_t * 6.2832f * 0.9f);
    sprite_scaled(name, x, y, 1.035f, IM_COL32(255, 213, 107, (int)(70 + 80 * pulse)));
}

// hover_embers: gold and cyan embers rising from the hovered control's lower edge
void hover_embers(float x, float y, float w, float h) {
    if (!anim() || hash01((int)(g_t * 60), 7) > 0.35f) return;
    const ImU32 c = hash01((int)(g_t * 60), 9) < 0.6f ? IM_COL32(255, 200, 90, 255) : IM_COL32(110, 215, 255, 255);
    emit(ImVec2(x + w * (float)SDL_randf(), y + h - 2), ImVec2((SDL_randf() - 0.5f) * 14, -30 - 35 * SDL_randf()),
         0.8f + 0.5f * SDL_randf(), 0.9f + 0.9f * SDL_randf(), c, -8);
}

// chrono_motes: ambient dust drifting up over the whole window, wrapping (no state: positions come from the clock)
void chrono_motes() {
    if (!anim()) return;
    for (int i = 0; i < 46; ++i) {
        const float speed = 6 + 14 * hash01(i, 1), x0 = 960 * hash01(i, 2), ph = 700 * hash01(i, 3);
        const float y = 660 - std::fmod(g_t * speed + ph, 700.0f);
        const float x = x0 + std::sin(g_t * (0.4f + 0.5f * hash01(i, 4)) + i) * 7;
        const float a = 0.18f + 0.22f * (0.5f + 0.5f * std::sin(g_t * 1.3f + i * 1.7f));
        const ImU32 c = hash01(i, 5) < 0.55f ? IM_COL32(110, 200, 255, 255) : IM_COL32(255, 205, 110, 255);
        g_dl->AddCircleFilled(P(x, y), S(0.8f + 1.2f * hash01(i, 6)), alpha(c, a));
    }
}

// seasonal decorations by the PC's clock, under the same Animations setting: Christmas from 20 to 31 December, New Year from
// the first second of 1 January to the 6th
enum class Season { None, Christmas, NewYear };
constexpr Season season_of(int month, int day) {
    return month == 12 && day >= 20 ? Season::Christmas : month == 1 && day <= 6 ? Season::NewYear : Season::None;
}
static_assert(season_of(12, 19) == Season::None && season_of(12, 20) == Season::Christmas && season_of(12, 31) == Season::Christmas &&
              season_of(1, 1) == Season::NewYear && season_of(1, 6) == Season::NewYear &&
              season_of(1, 7) == Season::None && season_of(11, 31) == Season::None, "season bounds");
Season season(int *new_year = nullptr) {   // new_year: the year to greet
    static Uint64 next = 0;
    static Season on = Season::None;
    static int year = 0;
    if (SDL_GetTicks() >= next) {   // the clock is read once a second, not every frame
        SDL_Time now = 0;
        SDL_DateTime d = {};
        on = SDL_GetCurrentTime(&now) && SDL_TimeToDateTime(now, &d, true) ? season_of(d.month, d.day) : Season::None;
        year = d.year;
        next = SDL_GetTicks() + 1000;
    }
    if (new_year) *new_year = year;
    return on;
}

// snow() and lights(): like chrono_motes, no state (positions and colours come from the clock)
void snow() {
    for (int i = 0; i < 90; ++i) {
        const float depth = hash01(i, 11);   // near flakes are larger, faster and brighter
        const float y = std::fmod(g_t * (14 + 30 * depth) + 660 * hash01(i, 12), 660.0f) - 10;
        const float x = 960 * hash01(i, 13) + std::sin(g_t * (0.5f + 0.7f * hash01(i, 14)) + i) * (6 + 10 * depth);
        g_dl->AddCircleFilled(P(x, y), S(0.8f + 1.9f * depth), IM_COL32(235, 244, 255, (int)(70 + 150 * depth)));
    }
}

void lights() {
    static const ImU32 cols[] = {IM_COL32(255, 80, 70, 255), IM_COL32(255, 205, 80, 255), IM_COL32(90, 220, 110, 255),
                                 IM_COL32(100, 180, 255, 255)};
    const float span = 80, top = 5, sag = 9;
    for (int k = 0; k < 12; ++k) {   // the wire, sagging between hooks
        ImVec2 last = P(k * span, top);
        for (int j = 1; j <= 8; ++j) {
            const float u = j / 8.0f;
            const ImVec2 now = P((k + u) * span, top + 4 * sag * u * (1 - u));
            g_dl->AddLine(last, now, IM_COL32(40, 90, 55, 255), S(1.4f));
            last = now;
        }
        for (int j = 0; j < 3; ++j) {
            const float u = (j + 0.5f) / 3, x = (k + u) * span, y = top + 4 * sag * u * (1 - u) + 4.5f;
            const int n = k * 3 + j;
            const float lit = 0.55f + 0.45f * std::sin(g_t * 2.6f + n * 2.1f);
            const ImU32 c = cols[n % 4];
            g_dl->AddCircleFilled(P(x, y), S(7.5f), alpha(c, 0.22f * lit));
            g_dl->AddCircleFilled(P(x, y), S(3.2f), alpha(c, 0.35f + 0.65f * lit));
            g_dl->AddRectFilled(P(x - 1.5f, y - 5.5f), P(x + 1.5f, y - 2.5f), IM_COL32(60, 60, 70, 255));
        }
    }
}

// New Year: fireworks, falling tinsel, pennants and the greeting; no state either
void fireworks() {
    static const ImU32 cols[] = {IM_COL32(255, 205, 80, 255), IM_COL32(63, 184, 255, 255), IM_COL32(255, 110, 120, 255),
                                 IM_COL32(170, 240, 150, 255), IM_COL32(215, 150, 255, 255)};
    for (int k = 0; k < 6; ++k) {
        const float period = 3.4f + 1.8f * hash01(k, 21), at = g_t + period * hash01(k, 22), rise = 0.9f;
        const int shot = (int)(at / period);   // every launch has its own place, colour and size
        const float t = at - shot * period, px = hash01(shot * 7 + k, 23), py = hash01(shot * 7 + k, 24);
        const float x = k < 2 ? 50 + 430 * px : 580 + 330 * px, y = k < 2 ? 350 + 110 * py : 95 + 330 * py;   // clear of the Your files card
        const ImU32 c = cols[(int)(hash01(shot * 7 + k, 25) * 4.99f)];
        if (t < rise) {   // the rocket, slowing down on its way up, with a short tail
            const float u = 1 - (1 - t / rise) * (1 - t / rise), y0 = 650 + (y - 650) * u;
            g_dl->AddLine(P(x, y0), P(x, y0 + 26 * (1 - u) + 5), alpha(c, 0.55f), S(1.8f));
            g_dl->AddCircleFilled(P(x, y0), S(1.8f), IM_COL32(255, 244, 214, 230));
            continue;
        }
        const float age = (t - rise) / 2.0f;
        if (age >= 1) continue;
        const float out = 1 - (1 - age) * (1 - age) * (1 - age), size = 58 + 48 * hash01(shot * 7 + k, 26), fade = 1 - age * age * age;
        if (age < 0.12f) g_dl->AddCircleFilled(P(x, y), S(size * 0.45f), alpha(c, 0.35f * (1 - age / 0.12f)));
        for (int ring = 0; ring < 2; ++ring) {
            const int n = ring ? 14 : 26;
            for (int i = 0; i < n; ++i) {
                const float a = 6.2832f * (i + 0.5f * ring) / n, reach = size * (ring ? 0.55f : 0.9f + 0.2f * hash01(i, shot + 27));
                const float cs = std::cos(a) * reach, sn = std::sin(a) * reach, tail = std::fmax(0.0f, out - 0.30f * (1 - age)), fall = 34 * age * age;
                const float blink = age > 0.6f ? 0.5f + 0.5f * std::sin(g_t * 22 + i * 2.4f) : 1;
                g_dl->AddLine(P(x + cs * tail, y + sn * tail + fall * 0.8f), P(x + cs * out, y + sn * out + fall), alpha(c, 0.7f * fade * blink), S(1.9f));
                g_dl->AddCircleFilled(P(x + cs * out, y + sn * out + fall), S(2.1f), alpha(ring ? IM_COL32(255, 244, 214, 255) : c, fade * blink));
            }
        }
    }
}

void tinsel() {
    static const ImU32 cols[] = {IM_COL32(232, 176, 58, 255), IM_COL32(255, 226, 140, 255), IM_COL32(214, 222, 235, 255), IM_COL32(63, 184, 255, 255)};
    for (int i = 0; i < 48; ++i) {
        const float depth = hash01(i, 31), y = std::fmod(g_t * (20 + 26 * depth) + 660 * hash01(i, 32), 660.0f) - 10;
        const float x = 960 * hash01(i, 33) + std::sin(g_t * (0.7f + 0.8f * hash01(i, 34)) + i) * (8 + 10 * depth);
        const float turn = g_t * (1.6f + 2 * hash01(i, 35)) + i, flip = std::cos(turn * 1.7f);   // a strip of foil, turning as it falls
        const float w = 1.2f + 1.3f * depth, h = (3 + 3 * depth) * flip, cs = std::cos(turn * 0.4f), sn = std::sin(turn * 0.4f);
        auto at = [&](float u, float v) { return P(x + u * cs - v * sn, y + u * sn + v * cs); };
        g_dl->AddQuadFilled(at(-w, -h), at(w, -h), at(w, h), at(-w, h), alpha(cols[i % 4], (0.30f + 0.45f * depth) * (0.55f + 0.45f * std::fabs(flip))));
    }
}

void pennants() {
    static const ImU32 cols[] = {IM_COL32(232, 176, 58, 255), IM_COL32(40, 104, 170, 255), IM_COL32(226, 230, 238, 255)};
    const float span = 120, top = 3, sag = 10;
    for (int k = 0; k < 8; ++k) {
        auto line = [&](float u) { return top + 4 * sag * u * (1 - u); };
        for (int j = 0; j < 5; ++j) {
            const float u0 = (j + 0.14f) / 5, u1 = (j + 0.86f) / 5, um = (u0 + u1) / 2, sway = 1.6f * std::sin(g_t * 1.5f + k + j * 0.7f);
            const ImU32 c = cols[(k * 5 + j) % 3];
            const ImVec2 a = P((k + u0) * span, line(u0)), b = P((k + u1) * span, line(u1)), tip = P((k + um) * span + sway, line(um) + 17);
            g_dl->AddTriangleFilled(a, b, tip, alpha(c, 0.92f));
            g_dl->AddTriangle(a, b, tip, IM_COL32(12, 9, 18, 150), S(1));
        }
        ImVec2 last = P(k * span, top);
        for (int j = 1; j <= 10; ++j) {
            const float u = j / 10.0f;
            const ImVec2 now = P((k + u) * span, line(u));
            g_dl->AddLine(last, now, IM_COL32(240, 214, 150, 255), S(1.4f));
            last = now;
        }
    }
}

void particles_draw() {
    for (size_t i = 0; i < g_parts.size();) {
        Particle &q = g_parts[i];
        q.age += g_dt;
        if (q.age >= q.life) { q = g_parts.back(); g_parts.pop_back(); continue; }
        q.v.y += q.grav * g_dt;
        q.p.x += q.v.x * g_dt;
        q.p.y += q.v.y * g_dt;
        const float a = 1.0f - q.age / q.life;
        const ImU32 c = alpha(q.col, a);
        if (q.kind == 1) g_dl->AddLine(P(q.p.x, q.p.y), P(q.p.x - q.v.x * 0.035f, q.p.y - q.v.y * 0.035f), c, S(q.size));
        else if (q.kind == 2) {
            const float r = q.size, ang = q.age * 9 + i;
            const ImVec2 o = P(q.p.x, q.p.y);
            const float cs = std::cos(ang) * S(r), sn = std::sin(ang) * S(r * 0.55f);
            g_dl->AddQuadFilled(ImVec2(o.x - cs, o.y - sn), ImVec2(o.x + sn, o.y - cs), ImVec2(o.x + cs, o.y + sn), ImVec2(o.x - sn, o.y + cs), c);
        } else g_dl->AddCircleFilled(P(q.p.x, q.p.y), S(q.size), c);
        ++i;
    }
}

// stamp_slam: 140 % to 92 % to 100 % with a dust puff when it lands (24 fps, back-out)
void stamp(bool installed) {
    if (g_was_installed != (int)installed) { g_stamp_age = 0; g_was_installed = installed; }
    const char *name = installed ? "stamp_green" : "stamp_red";
    if (!anim() || g_stamp_age >= 0.3f) { sprite(name, 53.2f, 80.3f); return; }
    const float t = g_stamp_age, prev = t - g_dt;
    const float sc = t < 0.12f ? 1.4f - 0.48f * (t / 0.12f) : 0.92f + 0.08f * std::sin((t - 0.12f) / 0.18f * 1.5708f);
    sprite_scaled(name, 53.2f, 80.3f, sc, IM_COL32(255, 255, 255, (int)(255 * std::fmin(1.0f, t / 0.06f))));
    if (prev < 0.12f && t >= 0.12f)
        for (int k = 0; k < 14; ++k)
            emit(ImVec2(55 + 100 * SDL_randf(), 116 + 2 * SDL_randf()), ImVec2((SDL_randf() - 0.5f) * 90, -10 - 30 * SDL_randf()),
                 0.45f + 0.3f * SDL_randf(), 1.6f + 1.6f * SDL_randf(), IM_COL32(200, 190, 170, 150), 30);
}

// install_confetti_burst: gold, time-blue and parchment pieces from PLAY when an install finishes
void confetti() {
    if (!g_confetti) return;
    g_confetti = false;
    if (!anim()) return;
    const ImU32 cols[] = {IM_COL32(232, 176, 58, 255), IM_COL32(63, 184, 255, 255), IM_COL32(242, 229, 198, 255)};
    for (int k = 0; k < 90; ++k) {
        const float ang = -1.5708f + (SDL_randf() - 0.5f) * 2.4f, sp = 160 + 220 * SDL_randf();
        emit(ImVec2(265 + (SDL_randf() - 0.5f) * 120, 382), ImVec2(std::cos(ang) * sp, std::sin(ang) * sp), 1.2f + 0.7f * SDL_randf(),
             2 + 1.8f * SDL_randf(), cols[k % 3], 420, 2);
    }
}

// play_shine: a diagonal light sweep over the PLAY face, on hover and every 4 s while ready (20 fps, ease-out)
void play_shine(bool enabled, bool hovered) {
    if (!anim() || !enabled) { g_play_hover_was = hovered; return; }
    if (hovered && !g_play_hover_was) g_shine_age = 0;
    g_play_hover_was = hovered;
    if (!hovered && g_t >= g_glint_at) { g_shine_age = 0; g_glint_at = g_t + 4; }
    if (g_shine_age >= 0.5f) return;
    const float p = g_shine_age / 0.5f, e = 1 - (1 - p) * (1 - p) * (1 - p);
    const float cx = 20 + 480 * e;
    g_dl->PushClipRect(P(46, 362), P(484, 404), true);
    for (int layer = 0; layer < 2; ++layer) {
        const float hw = layer ? 9.0f : 22.0f;
        const ImU32 c = IM_COL32(255, 255, 255, layer ? 70 : 34);
        g_dl->AddQuadFilled(P(cx - hw + 14, 362), P(cx + hw + 14, 362), P(cx + hw - 14, 404), P(cx - hw - 14, 404), c);
    }
    g_dl->PopClipRect();
}

// gold_shine: every 6 s a diagonal light sweeps over every gold part of the art (frame, banner, rims), left to right in
// 1.4 s. The masks are drawn in horizontal strips, each clipped to the band where the diagonal crosses it.
float sweep_x() {
    const float p = std::fmod(g_t, 6.0f) / 1.4f;
    if (p >= 1) return -1000;
    const float e = p < 0.5f ? 2 * p * p : 1 - (-2 * p + 2) * (-2 * p + 2) * 0.5f;   // ease in-out
    return -120 + 1200 * e;
}

void glint(const char *mask, float x, float y) {
    if (!anim()) return;
    auto it = g_spr.find(mask);
    if (it == g_spr.end() || !it->second) return;
    const float cx = sweep_x();
    const float w = it->second.w * 0.5f, h = it->second.h * 0.5f;
    if (cx < -200) return;
    const ImTextureID tex = (ImTextureID)(intptr_t)it->second.tex;
    const int strips = std::max(1, (int)(h / 8));
    for (int layer = 0; layer < 2; ++layer) {
        const float hw = layer ? 9.0f : 34.0f;
        const ImU32 tint = IM_COL32(255, 255, 255, layer ? 230 : 110);
        for (int i = 0; i < strips; ++i) {
            const float y0 = y + h * i / strips, y1 = y + h * (i + 1) / strips;
            const float bx = cx + ((y0 + y1) * 0.5f - 320) * 0.45f;   // the band leans to the right going up
            if (bx + hw < x || bx - hw > x + w) continue;
            g_dl->PushClipRect(P(std::max(x, bx - hw), y0), P(std::min(x + w, bx + hw), y1), true);
            g_dl->AddImage(tex, P(x, y), P(x + w, y + h), ImVec2(0, 0), ImVec2(1, 1), tint);
            g_dl->PopClipRect();
        }
    }
}

// gold twinkles: small four-point stars blinking on the banner's gold (3 at a time, each 0.7 s)
void twinkles() {
    if (!anim()) return;
    static const float pts[][2] = {{114, 89}, {205, 82}, {360, 27}, {497, 48}, {162, 84.5f}, {50, 84}, {253, 80.5f}, {431.5f, 22},
                                   {376, 72}, {297.5f, 80.5f}, {424, 77.5f}, {167.5f, 40}, {285.5f, 38.5f}, {219.5f, 43}, {325, 50.5f}};
    const int n = (int)(sizeof pts / sizeof pts[0]);
    for (int slot = 0; slot < 3; ++slot) {
        const float period = 1.9f, t = g_t + slot * 0.63f;
        const int cycle = (int)(t / period);
        const float ph = std::fmod(t, period) / 0.7f;
        if (ph >= 1) continue;
        const float* q = pts[(int)(hash01(cycle, slot) * n) % n];
        const float r = 6 * std::sin(ph * 3.1416f), r2 = r * 0.22f;
        const ImVec2 c = P(q[0], q[1]);
        const ImU32 col = IM_COL32(255, 248, 220, (int)(235 * std::sin(ph * 3.1416f)));
        g_dl->AddQuadFilled(ImVec2(c.x, c.y - S(r)), ImVec2(c.x + S(r2), c.y), ImVec2(c.x, c.y + S(r)), ImVec2(c.x - S(r2), c.y), col);
        g_dl->AddQuadFilled(ImVec2(c.x - S(r), c.y), ImVec2(c.x, c.y - S(r2)), ImVec2(c.x + S(r), c.y), ImVec2(c.x, c.y + S(r2)), col);
        g_dl->AddCircleFilled(c, S(r * 0.18f + 0.6f), col);
    }
}

void text(bool bold, float px, float x, float y, ImU32 col, const std::string &s, float clip_w = 0) {
    if (clip_w > 0) g_dl->PushClipRect(P(x, y - 2), P(x + clip_w, y + px * 1.6f), true);
    g_dl->AddText(font(bold), S(px), P(x, y), col, s.c_str());
    if (clip_w > 0) g_dl->PopClipRect();
}

// the tail of s that fits max_w design units, "..." in front when cut (a path keeps its file name visible)
std::string fit_tail(bool bold, float px, std::string s, float max_w) {
    auto width = [&](const std::string &t) { return font(bold)->CalcTextSizeA(S(px), FLT_MAX, 0.0f, t.c_str()).x; };
    if (width(s) <= S(max_w)) return s;
    while (!s.empty() && width("..." + s) > S(max_w)) {
        size_t n = 1;
        while (n < s.size() && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) ++n;   // whole UTF-8 characters only
        s.erase(0, n);
    }
    return "..." + s;
}

// text slanted like the design's button labels (shear of the glyph vertices around the line's middle)
void text_italic(bool bold, float px, float x, float y, ImU32 col, const std::string &s) {
    const int v0 = g_dl->VtxBuffer.Size;
    g_dl->AddText(font(bold), S(px), P(x, y), col, s.c_str());
    const float mid = P(0, y + px * 0.6f).y;
    for (int i = v0; i < g_dl->VtxBuffer.Size; ++i) g_dl->VtxBuffer[i].pos.x += (mid - g_dl->VtxBuffer[i].pos.y) * 0.2f;
}

void text_centered(bool bold, float px, float cx, float y, ImU32 col, const std::string &s) {
    const float w = font(bold)->CalcTextSizeA(S(px), FLT_MAX, 0.0f, s.c_str()).x;
    g_dl->AddText(font(bold), S(px), ImVec2(P(cx, 0).x - w * 0.5f, P(0, y).y), col, s.c_str());
}

// between the banner and the Your files card, where nothing else is written
void new_year_greeting(int year) {
    const std::string s = "Happy New Year " + std::to_string(year) + "!";
    const float cx = 336, y = 110;
    for (int k = 0; k < 8; ++k) text_centered(true, 25, cx + 1.8f * std::cos(k * 0.7854f), y + 1.8f * std::sin(k * 0.7854f), IM_COL32(12, 9, 18, 235), s);
    const float glow = 0.5f + 0.5f * std::sin(g_t * 1.8f);
    text_centered(true, 25, cx, y, IM_COL32(255, 200 + (int)(26 * glow), 90 + (int)(60 * glow), 255), s);
}

// an invisible hit area on the design grid; hovered tells whether to draw the hover sprite
bool hit(const char *id, float x, float y, float w, float h, bool enabled, bool &hovered) {
    ImGui::SetCursorScreenPos(P(x, y));
    const bool pressed = ImGui::InvisibleButton(id, ImVec2(S(w), S(h)));
    hovered = enabled && ImGui::IsItemHovered();
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return pressed && enabled;
}

// one control with normal / hover / disabled sprites (name, name_hover, name_disabled)
bool control(const char *name, float sx, float sy, float hx, float hy, float hw, float hh, bool enabled) {
    bool hov = false;
    const bool pressed = hit(name, hx, hy, hw, hh, enabled, hov);
    std::string n = name;
    if (!enabled && g_spr.count(n + "_disabled")) n += "_disabled";
    else if (hov) n += "_hover";
    if (hov) { rim_glow(n.c_str(), sx, sy); hover_embers(hx, hy, hw, hh); }
    sprite(n.c_str(), sx, sy, ImGui::IsItemActive() && enabled ? IM_COL32(220, 220, 220, 255) : IM_COL32_WHITE);
    if (enabled) glint(std::strcmp(name, "play") == 0 ? "glint_play" : "glint_small", sx, sy);   // saves and diag share the small plate
    return pressed;
}

// a small plate whose icon and label are drawn here (the art's plate is blank): Build / Rebuild
bool small_button(const char *id, float sx, float sy, const char *icon, const char *label, bool enabled) {
    bool hov = false;
    const bool pressed = hit(id, sx + 3, sy + 2.6f, 150, 29, enabled, hov);
    if (hov) { rim_glow("small_hover", sx, sy); hover_embers(sx + 3, sy + 2.6f, 150, 29); }
    sprite(!enabled ? "small_disabled" : hov ? "small_hover" : "small", sx, sy,
           ImGui::IsItemActive() && enabled ? IM_COL32(220, 220, 220, 255) : IM_COL32_WHITE);
    if (enabled) glint("glint_small", sx, sy);
    const float tw = font(true)->CalcTextSizeA(S(15), FLT_MAX, 0.0f, label).x / g_u;
    const float x = sx + (156.6f - (18 + 6 + tw)) * 0.5f;   // icon, gap, label centred as in the design
    sprite((std::string(icon) + (enabled ? "" : "_disabled")).c_str(), x, sy + 8);
    text_italic(true, 15, x + 24, sy + 7.6f, enabled ? kWhite : IM_COL32(201, 204, 210, 255), label);
    return pressed;
}

// "Update to vX" with its beta badge, between the small buttons and the progress caption
void update_offer(const std::string &tag) {
    const std::string label = "Update to " + tag;
    const float tw = font(true)->CalcTextSizeA(S(15), FLT_MAX, 0.0f, label.c_str()).x / g_u;
    const float bw = font(true)->CalcTextSizeA(S(11), FLT_MAX, 0.0f, "BETA").x / g_u + 10;
    const float w = tw + bw + 30, x = 265 - w * 0.5f, y = 454;
    bool hov = false;
    if (hit("##update", x, y, w, 24, true, hov)) { g_ask_update = true; g_update_back = false; }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Downloads the release, checks its SHA-256, replaces ChronoVan and restarts it");
    g_dl->AddRectFilled(P(x, y), P(x + w, y + 24), hov ? IM_COL32(32, 48, 84, 255) : IM_COL32(23, 34, 59, 255), S(5));
    g_dl->AddRect(P(x, y), P(x + w, y + 24), hov ? IM_COL32(255, 213, 107, 255) : kGold, S(5), 0, S(1.5f));
    text(true, 15, x + 10, y + 3, kCream, label);
    g_dl->AddRectFilled(P(x + w - bw - 8, y + 5), P(x + w - 8, y + 19), kAmber, S(3));
    text(true, 11, x + w - bw - 3, y + 6, IM_COL32(20, 14, 26, 255), "BETA");
}

void firmware_link(bool busy) {
    if (g_fields[2].ok) return;
    bool hov = false;
    const char *label = "Get it from PlayStation";
    const float w = font(true)->CalcTextSizeA(S(12.5f), FLT_MAX, 0.0f, label).x / g_u;
    if (hit("##firmware", 40, 298, w, 15, !busy, hov)) SDL_OpenURL(kFirmwarePage);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Opens Sony's PS Vita system software page: download PSVUPDAT.PUP there");
    const ImU32 c = hov ? IM_COL32(255, 213, 107, 255) : kGold;
    text(true, 12.5f, 40, 298, c, label);
    if (hov) g_dl->AddLine(P(40, 313), P(40 + w, 313), c, S(1));
}

void files_rows(bool busy) {
    static const SDL_DialogFileFilter pkg_f[] = {{"PS Vita package", "pkg"}, {"All files", "*"}};
    static const SDL_DialogFileFilter any_f[] = {{"All files", "*"}};
    static const SDL_DialogFileFilter pup_f[] = {{"PS Vita firmware", "PUP"}, {"All files", "*"}};
    struct Row { std::string *value; const SDL_DialogFileFilter *f; int n; };
    Row rows[] = {{&g_settings.pkg, pkg_f, 2}, {&g_settings.rif, any_f, 1}, {&g_settings.pup, pup_f, 2}};
    for (int i = 0; i < 3; ++i) {
        const float dy = 38.0f * i;
        const std::string &v = *rows[i].value;
        check_field(i, v);
        const Field &f = g_fields[i];
        if (v.empty()) text(false, 15, 203, 203 + dy, rgba(150, 160, 185), "not chosen", 201);
        else if (!f.ok) text(false, 15, 203, 203 + dy, kRed, f.reason, 201);
        else {   // file name and size; the full path in the tooltip
            const float sw = font(false)->CalcTextSizeA(S(15), FLT_MAX, 0.0f, f.size.c_str()).x / g_u;
            text(false, 15, 203, 203 + dy, kCream, fit_tail(false, 15, f.name, 201 - sw - 8), 201 - sw - 8);
            text(false, 15, 203 + 201 - sw, 203 + dy, rgba(170, 180, 205), f.size);
        }
        if (!v.empty()) {
            bool hov = false;
            hit((std::string("##field") + std::to_string(i)).c_str(), 193, 198 + dy, 221, 30, true, hov);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s%s%s", v.c_str(), f.ok ? "" : "\n", f.ok ? "" : f.reason.c_str());
        }
        bool hov = false;
        ImGui::PushID(i);
        if (hit("browse", 422, 199 + dy, 68, 28, !busy, hov)) pick_file(rows[i].value, rows[i].f, rows[i].n);
        ImGui::PopID();
        sprite(hov ? "browse_hover" : "browse", 421.5f, 198.6f + dy, busy ? IM_COL32(150, 150, 150, 255) : IM_COL32_WHITE);
        if (!busy) glint("glint_browse", 421.5f, 198.6f + dy);
    }
}

void progress(float frac, bool indeterminate) {
    // the track is part of base.png: inner area x 26..504, y 515..527
    const float x0 = 26, w = 478;
    float a = 0, b = frac;
    if (indeterminate) { const float t = std::fmod((float)ImGui::GetTime() * 0.5f, 1.3f) - 0.3f; a = std::fmax(0.0f, t); b = std::fmin(1.0f, t + 0.3f); }
    if (b <= a) return;
    auto it = g_spr.find("progress_fill");
    if (it != g_spr.end() && it->second) {
        // the fill art laid over the whole track, shown only up to the progress and inside the track
        const float h = w * it->second.h / it->second.w;
        g_dl->PushClipRect(P(x0 + w * a, 515), P(x0 + w * b, 527), true);
        g_dl->AddImage((ImTextureID)(intptr_t)it->second.tex, P(x0, 521 - h * 0.5f), P(x0 + w, 521 + h * 0.5f));
        g_dl->PopClipRect();
    }
    const float hx = x0 + w * b;
    if (anim()) {
        // bolt_loop: crackling bolts inside the fill, a new shape 18 times a second
        const int k = (int)(g_t * 18);
        g_dl->PushClipRect(P(x0 + w * a, 515), P(hx, 527), true);
        for (int line = 0; line < 2; ++line) {
            g_dl->PathClear();
            for (float x = x0 + w * a - 9; x <= hx + 9; x += 9)
                g_dl->PathLineTo(P(x, 521 + (hash01(k * 3 + line, (int)(x / 9)) - 0.5f) * 8));
            g_dl->PathStroke(line ? IM_COL32(255, 255, 255, 190) : IM_COL32(143, 224, 255, 170), 0, S(line ? 0.8f : 1.7f));
        }
        g_dl->PopClipRect();
        // spark_loop: branching arcs around the head, 16 frames a second
        const int f = (int)(g_t * 16);
        for (int br = 0; br < 4; ++br) {
            float ang = hash01(f, br) * 6.2832f, x = hx, y = 521;
            g_dl->PathClear();
            g_dl->PathLineTo(P(x, y));
            for (int seg = 0; seg < 3; ++seg) {
                ang += (hash01(f, br * 7 + seg) - 0.5f) * 1.6f;
                const float len = 4 + 5 * hash01(f + 3, br * 5 + seg);
                x += std::cos(ang) * len; y += std::sin(ang) * len * 0.8f;
                g_dl->PathLineTo(P(x, y));
            }
            g_dl->PathStroke(br & 1 ? IM_COL32(255, 255, 255, 220) : IM_COL32(143, 224, 255, 220), 0, S(1.1f));
        }
        // spark_particles: micro-sparks and embers scattering from the tip
        if (hash01((int)(g_t * 60), 3) < 0.7f) {
            const float ang = -2.2f + 2.6f * SDL_randf(), sp = 60 + 110 * SDL_randf();
            emit(ImVec2(hx, 521), ImVec2(std::cos(ang) * sp, std::sin(ang) * sp), 0.3f + 0.3f * SDL_randf(), 0.7f + 0.6f * SDL_randf(),
                 SDL_randf() < 0.75f ? IM_COL32(170, 230, 255, 255) : IM_COL32(255, 200, 90, 255), 140, 1);
        }
    }
    // spark centred on the head of the fill, half size (pulsing a little while animated)
    auto sp = g_spr.find("spark");
    if (sp != g_spr.end() && sp->second) {
        const float pulse = anim() ? 1.0f + 0.12f * std::sin(g_t * 25) : 1.0f;
        const float sw = sp->second.w * 0.25f * pulse, sh = sp->second.h * 0.25f * pulse;
        g_dl->AddImage((ImTextureID)(intptr_t)sp->second.tex, P(hx - sw * 0.5f, 521 - sh * 0.5f), P(hx + sw * 0.5f, 521 + sh * 0.5f));
    }
}

const float kPanelY = 50, kPanelH = 568;

void panel_frame(const char *title) {
    const float x = 548, y = kPanelY, w = 392, h = kPanelH;
    g_dl->AddRectFilled(P(x + 3, y + 4), P(x + w + 3, y + h + 4), rgba(0, 0, 0, 120), S(10));
    g_dl->AddRectFilled(P(x, y), P(x + w, y + h), rgba(18, 13, 24, 248), S(10));
    g_dl->AddRect(P(x, y), P(x + w, y + h), kGold, S(10), 0, S(2));
    text(true, 18, x + 18, y + 14, kCream, title);
    g_dl->AddLine(P(x + 18, y + 42), P(x + w - 18, y + 42), rgba(232, 176, 58, 90), S(1));
    ImGui::SetCursorScreenPos(P(x + 16, y + 52));
}

// one of the game's own options, saved at once; what went wrong is shown under the options
void put_option(const char *key, const std::string &value) {
    std::string why;
    g_option_error = input::set_option(key, value, why) ? "" : why;
    if (why.empty()) return;
    log_line("settings: " + why);
    g_disk.next = 0;   // if it was a game starting, lock the rows now
}

// a label and its control in a two-column table
void option_row(const char *label) {
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::TableNextColumn();
    ImGui::SetNextItemWidth(-FLT_MIN);
}

std::string auto_language() {
    static const std::string l = match_language(g_languages, system_languages());   // (asked on every frame the panel is open)
    return l;
}

// the language "Automatic" stands for, given to the game that starts next; a chosen one is in its settings.ini already
void set_language_env() {
    const std::string now = input::option("game_language");
    if (now.empty() || now == "auto") SDL_setenv_unsafe("RECOMP_GAME_LANGUAGE", auto_language().c_str(), 1);
}

// frame rate and language: the values of the game's F10 menu, in the same settings.ini; greyed out while the game is open
void game_panel_rows() {
    const bool open = g_task == Task::Play || disk().game, installed = disk().installed;
    ImGui::BeginDisabled(open || !installed);
    if (ImGui::BeginTable("game", 2, ImGuiTableFlags_SizingStretchProp)) {
        option_row("Frame rate");
        auto name = [](int fps) { return fps == 0 ? std::string("Uncapped") : fps == 30 ? std::string("30 (original)") : std::to_string(fps); };
        const std::string rate = input::option("frame_rate");
        const int now = rate.empty() ? 30 : SDL_atoi(rate.c_str());   // as the game reads it
        if (ImGui::BeginCombo("##fps", name(now).c_str())) {
            for (int fps : input::kFrameRates)
                if (ImGui::Selectable(name(fps).c_str(), fps == now)) put_option("frame_rate", std::to_string(fps));
            ImGui::EndCombo();
        }
        if (!g_languages.empty()) {
            option_row("Language");
            const std::string lang = input::option("game_language");
            const std::string automatic = std::string("Automatic (") + language_label(auto_language()) + ")";
            const char *shown = std::find(g_languages.begin(), g_languages.end(), lang) == g_languages.end() ? automatic.c_str() : language_label(lang);
            if (ImGui::BeginCombo("##language", shown)) {
                if (ImGui::Selectable(automatic.c_str(), shown == automatic.c_str())) put_option("game_language", "auto");
                for (const std::string &l : g_languages)
                    if (ImGui::Selectable(language_label(l), l == lang)) put_option("game_language", l);
                ImGui::EndCombo();
            }
        }
        option_row("Button prompts");
        static const struct { const char *value, *label; } styles[] = {{"auto", "Automatic"}, {"pad", "Controller"}, {"keyboard", "Keyboard and mouse"}};
        const std::string style = input::option("prompt_style");
        int at = 0;   // (nothing stored, or an unknown word: automatic, as the game reads it)
        for (int i = 1; i < 3; i++) if (style == styles[i].value) at = i;
        if (ImGui::BeginCombo("##prompts", styles[at].label)) {
            for (int i = 0; i < 3; i++)
                if (ImGui::Selectable(styles[i].label, i == at)) put_option("prompt_style", styles[i].value);
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("The buttons shown in the game's messages. Automatic follows your keyboard or controller while you play.");
        ImGui::EndTable();
    }
    if (ImGui::Checkbox("VSync above 60 FPS", &g_settings.vsync)) g_settings.save();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Stops the picture from tearing on AMD graphics cards. Can lower the frame rate.");
    ImGui::EndDisabled();
    ImGui::PushTextWrapPos(0);
    if (!installed) ImGui::TextDisabled("Build the game first.");
    else if (open) ImGui::TextDisabled("Close the game to change this.");
    else ImGui::TextDisabled("Language is for text, voices and subtitles. Changes apply the next time you press Play.");
    if (!g_option_error.empty()) ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kAmber), "%s", g_option_error.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
}

void settings_panel() {
    panel_frame("Settings");
    ImGui::BeginChild("settings", ImVec2(S(360), S(kPanelH - 66)), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    ImGui::PushFont(font(false), S(15));
    const ImVec4 gold(0.91f, 0.69f, 0.23f, 1);
    bool changed = false;
    ImGui::TextColored(gold, "Game");
    game_panel_rows();
    ImGui::TextColored(gold, "Launcher");
    changed |= ImGui::Checkbox("Animations", &g_settings.animations);
    changed |= ImGui::Checkbox("Minimise the launcher while playing", &g_settings.minimize_on_play);
    ImGui::Spacing();
    ImGui::TextColored(gold, "Controls");
    if (ImGui::Button("Keyboard and controllers...")) g_panel = Panel::Controls;
    ImGui::Spacing();
    ImGui::TextColored(gold, "Saves");
    ImGui::PushTextWrapPos(0);
    ImGui::TextWrapped("Each time you play, a backup of your saves is kept.");
    ImGui::PopTextWrapPos();
    if (ImGui::Button("Open save backups")) {
        const std::string dir = g_project.path(std::string("out") + kSep + "saves");
        if (dir_exists(dir)) SDL_OpenURL(file_url(dir).c_str());
        else g_status = "No backups yet: they appear after your first session.";
    }
    ImGui::Spacing();
    ImGui::TextColored(gold, "Help");
    if (ImGui::Button("How to play")) SDL_OpenURL(kHowToPlay);
    ImGui::SameLine();
    if (ImGui::Button("Get firmware (PlayStation)")) SDL_OpenURL(kFirmwarePage);
    ImGui::SameLine();
    if (ImGui::Button("Setup guide")) SDL_OpenURL(file_url(g_project.path(std::string("docs") + kSep + "BUILDING.md")).c_str());
    ImGui::Spacing();
    ImGui::TextColored(gold, "Updates (beta)");
    changed |= ImGui::Checkbox("Check for new versions", &g_settings.check_updates);
    ImGui::BeginDisabled(g_task != Task::None || update::busy());
    if (ImGui::Button("Update from a zip...")) {
        static const SDL_DialogFileFilter zip_f[] = {{"Release zip", "zip"}, {"All files", "*"}};
        pick_file(&g_update_zip, zip_f, 2);
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("A ChronoVan release zip with its .sha256 file beside it");
    const std::string back = update::rollback_to();
    if (!back.empty()) {
        ImGui::SameLine();
        if (ImGui::Button(("Roll back to " + back).c_str())) { g_ask_update = true; g_update_back = true; }
    }
    ImGui::EndDisabled();
    ImGui::Spacing();
    ImGui::TextColored(gold, "About");
    ImGui::Text("ChronoVan %s", g_info.version.empty() ? "" : g_info.version.c_str());
    if (ImGui::Button("Releases page")) SDL_OpenURL(kReleases);
    ImGui::Spacing();
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("Graphics options are in the game's own F10 menu.");
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    ImGui::EndChild();
    if (changed) g_settings.save();
}

// F10's input options, the same values in the same settings.ini (input::set_option); greyed out while the game is open
void game_options(const input::Device &sel) {
    const bool open = g_task == Task::Play || disk().game;
    const auto put = put_option;
    auto on = [](const char *key, bool def) {   // as the game reads it (atoi)
        const std::string v = input::option(key);
        return v.empty() ? def : SDL_atoi(v.c_str()) != 0;
    };
    const auto row = option_row;

    ImGui::BeginDisabled(open || input::capturing());
    if (ImGui::BeginTable("options", 2, ImGuiTableFlags_SizingStretchProp)) {
        if (sel.kind == input::Kind::Keyboard) {
            row("Play with");
            static const char *const modes[] = {"auto", "pad", "kbm"};
            const std::string now = input::option("input_mode");
            int mode = now == "pad" ? 1 : now == "kbm" ? 2 : 0;
            if (ImGui::Combo("##mode", &mode, "Automatic\0Controller\0Keyboard & mouse\0")) put("input_mode", modes[mode]);

            row("Mouse look");
            bool look = on("mouse_look", true);
            if (ImGui::Checkbox("##look", &look)) put("mouse_look", look ? "1" : "0");

            row("Mouse aim");
            int aim = on("raw_look", true) ? 0 : 1;
            if (ImGui::Combo("##aim", &aim, "Direct\0Stick\0")) put("raw_look", aim == 0 ? "1" : "0");

            row("Mouse sensitivity");
            static float sens = 1.0f;
            static bool held = false;
            if (!held) sens = input::option("mouse_sens").empty() ? 1.0f : (float)SDL_atof(input::option("mouse_sens").c_str());
            ImGui::SliderFloat("##sens", &sens, 0.1f, 5.0f, "%.2fx", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
            held = ImGui::IsItemActive();
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                char v[16];
                SDL_snprintf(v, sizeof v, "%.2f", sens);
                put("mouse_sens", v);
            }

            row("Invert vertical look");
            bool invert = on("mouse_invert", false);
            if (ImGui::Checkbox("##invert", &invert)) put("mouse_invert", invert ? "1" : "0");
        } else {
            // never chosen in F10: the launcher's profiles use the bumpers, so that is what is shown
            row("L and R buttons");
            const bool triggers = input::option("shoulder_buttons") == "triggers";
            if (ImGui::RadioButton("Triggers", triggers)) put("shoulder_buttons", "triggers");
            ImGui::SameLine();
            if (ImGui::RadioButton("Bumpers", !triggers)) put("shoulder_buttons", "bumpers");
        }
        ImGui::EndTable();
    }
    ImGui::EndDisabled();
    ImGui::PushTextWrapPos(0);
    if (open) ImGui::TextDisabled("Close the game to change this.");
    else ImGui::TextDisabled("The same settings as the game's F10 menu.");
    if (input::own_shoulders(sel.id))
        ImGui::TextDisabled("This profile has its own L and R, so this choice does not change it.");
    for (const std::string &bak : input::backups()) ImGui::TextDisabled("Copy from before the launcher's first change: %s", bak.c_str());
    if (!input::backups().empty()) ImGui::TextDisabled("To go back, close the game and copy it over the settings.ini beside it.");
    if (!g_option_error.empty()) ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kAmber), "%s", g_option_error.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Separator();
}

// the keyboard page's mouse buttons: one choice each, as the game would use them (the preset until the player picks)
void mouse_buttons() {
    const input::Action *acts = input::actions(input::Kind::Keyboard);
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.91f, 0.69f, 0.23f, 1), "Mouse buttons");
    ImGui::BeginDisabled(input::capturing());
    if (ImGui::BeginTable("mouse", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
        for (int b = 0; b < input::kMouseButtons; ++b) {
            const std::string now = input::mouse_value(b);
            const char *shown = "None";
            for (int i = 0; i < input::kActions; ++i) if (now == acts[i].id) shown = acts[i].label;
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(input::mouse_label(b));
            ImGui::TableNextColumn();
            ImGui::PushID(b);
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::BeginCombo("##button", shown)) {
                if (ImGui::Selectable("None", now == "none")) input::set_mouse(b, "none");
                for (int i = 0; i < input::kActions; ++i)
                    if (input::mouse_can(acts[i]) && ImGui::Selectable(acts[i].label, now == acts[i].id)) input::set_mouse(b, acts[i].id);
                ImGui::EndCombo();
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndDisabled();
    ImGui::PushTextWrapPos(0);
    const std::string look = input::option("mouse_look");
    if (!look.empty() && SDL_atoi(look.c_str()) == 0)
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kAmber), "Mouse look is off, so these buttons do nothing in the game.");
    ImGui::TextDisabled("These work only while the game holds the mouse: Mouse look on, Alt not held.");
    ImGui::TextDisabled("Whatever is chosen, even None, Alt + click still touches the screen (left) and the rear pad (right), and swipe or turn prompts still use the left button.");
    ImGui::PopTextWrapPos();
}

// Controls: the profile list (keyboard, controllers by family, default) and the selected profile's actions. Clicking a row waits for the
// next key or button; everything else (presets, conflicts, files) is input_profiles.cpp.
void controls_panel() {
    panel_frame("Controls");
    const ImVec2 back = ImGui::GetCursorScreenPos();
    ImGui::PushFont(font(false), S(14));
    ImGui::SetCursorScreenPos(P(548 + 300, kPanelY + 12));
    if (ImGui::SmallButton("Settings")) { input::cancel(); g_panel = Panel::Settings; }
    ImGui::PopFont();
    ImGui::SetCursorScreenPos(back);
    ImGui::BeginChild("controls", ImVec2(S(360), S(kPanelH - 66)), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    ImGui::PushFont(font(false), S(15));
    const ImVec4 gold(0.91f, 0.69f, 0.23f, 1), amber = ImGui::ColorConvertU32ToFloat4(kAmber), red = ImGui::ColorConvertU32ToFloat4(kRed);
    if (!input::available()) ImGui::TextColored(red, "No user data folder was found: nothing here can be saved.");

    const std::vector<input::Device> devs = input::devices();
    input::Device sel;
    bool found = false;
    for (const input::Device &d : devs) if (d.id == g_ctl_sel) { sel = d; found = true; }
    if (!found) { sel = devs.front(); g_ctl_sel = sel.id; }

    std::string heading;
    ImGui::BeginDisabled(input::capturing());
    for (const input::Device &d : devs) {
        const std::string h = d.kind == input::Kind::Keyboard ? "Keyboard" : d.kind == input::Kind::Default ? "Any other controller" : input::family_name(d.family);
        if (h != heading) { heading = h; ImGui::TextColored(gold, "%s", h.c_str()); }
        ImGui::PushID(d.id.c_str());
        if (ImGui::Selectable(d.name.c_str(), d.id == g_ctl_sel, ImGuiSelectableFlags_AllowOverlap, ImVec2(S(250), 0))) g_ctl_sel = d.id;
        if (d.kind == input::Kind::Pad) {
            ImGui::SameLine(S(262));
            ImGui::TextColored(d.connected ? ImVec4(0.45f, 0.85f, 0.50f, 1) : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), "%s",
                               d.connected ? "Connected" : "Not connected");
        }
        ImGui::PopID();
    }
    ImGui::EndDisabled();
    ImGui::Separator();

    const input::Action *acts = input::actions(sel.kind);
    const bool keys = sel.kind == input::Kind::Keyboard;
    ImGui::TextColored(gold, "%s", sel.name.c_str());
    if (sel.kind == input::Kind::Pad && !sel.ready) {
        ImGui::PushTextWrapPos(0);
        ImGui::TextWrapped("Not set up: this controller uses the profile for any other controller until you set it up.");
        ImGui::PopTextWrapPos();
        ImGui::BeginDisabled(!sel.connected || input::capturing());
        if (ImGui::Button("Set up this controller...")) input::begin_wizard(sel.id);
        ImGui::EndDisabled();
        if (!sel.connected) ImGui::TextDisabled("Plug it in to set it up.");
    }
    if (input::wizard_active() && input::capture_id() == sel.id) {
        ImGui::TextColored(amber, "%s", input::wizard_text().c_str());
        if (ImGui::Button("Cancel set up")) input::cancel();
    }
    const bool editable = sel.ready && !input::wizard_active();
    game_options(sel);
    if (ImGui::BeginTable("map", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
        for (int i = 0; i < input::kActions; ++i) {
            const bool guest = acts[i].role == input::Role::Guest;
            const bool waiting = input::capturing() && input::capture_id() == sel.id && input::capture_action() == i;
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::PushID(i);
            ImGui::BeginDisabled(!guest || !editable || (input::capturing() && !waiting));
            if (ImGui::Selectable(acts[i].label, waiting, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap) && guest && editable)
                input::begin_capture(sel.id, i);
            ImGui::EndDisabled();
            ImGui::TableNextColumn();
            if (waiting) ImGui::TextColored(amber, "%s", keys ? "Press a key..." : "Press a button...");
            else if (guest) ImGui::TextUnformatted(input::label(sel.id, i).c_str());
            else ImGui::TextDisabled("%s", input::label(sel.id, i).c_str());
            if (const char *note = input::shoulder_note(sel.id, i); *note) ImGui::TextDisabled("%s", note);
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (!input::notice().empty()) {
        ImGui::PushTextWrapPos(0);
        ImGui::TextColored(amber, "%s", input::notice().c_str());
        ImGui::PopTextWrapPos();
    }
    ImGui::PushTextWrapPos(0);
    if (input::capturing()) ImGui::TextDisabled(keys ? "Esc cancels. Alt cannot be bound: in the game it frees the mouse cursor." : "Esc cancels.");
    else if (keys) ImGui::TextDisabled("Click a row, then press the key. F1 to F5, F7, F8, F10, F12, Alt and Esc belong to the game's own menu and shortcuts.");
    else ImGui::TextDisabled("Click a row, then press the button. The sticks move and aim; L2 and R2 follow L and R.");
    ImGui::PopTextWrapPos();
    if (keys) mouse_buttons();
    ImGui::BeginDisabled(input::capturing());
    if (ImGui::Button("Reset this profile")) { g_ask_reset = true; g_reset_id = sel.id; }
    ImGui::SameLine();
    if (ImGui::Button("Reset all")) { g_ask_reset = true; g_reset_id.clear(); }
    ImGui::EndDisabled();
    ImGui::PopFont();
    ImGui::EndChild();
}

std::string log_text() {
    std::string t;
    for (const std::string &l : g_log) t += l + "\n";
    return t;
}

// errors red, warnings amber (PowerShell writes them in the system language: "WARNING:" or, in Portuguese, "AVISO:")
ImU32 line_colour(const std::string &line) {
    std::string l = line;
    for (char &c : l) c = (char)SDL_tolower((unsigned char)c);
    const size_t ex = l.find("exit");
    const bool bad_exit = ex != std::string::npos && l.find_first_of("123456789", ex) != std::string::npos &&
                          l.find("exit code 0") == std::string::npos && l.find("exit=0") == std::string::npos;
    if (bad_exit || l.find("fail") != std::string::npos || l.find("throw") != std::string::npos ||
        l.find("erro") != std::string::npos || l.find("exception") != std::string::npos)   // "erro": error, and Portuguese
        return kRed;
    if (l.find("warning") != std::string::npos || l.find("aviso") != std::string::npos || l.compare(0, 3, "---") == 0) return kAmber;
    return kCream;
}

void log_panel() {
    panel_frame("Log");
    // actions on the title row
    const ImVec2 back = ImGui::GetCursorScreenPos();
    ImGui::PushFont(font(false), S(14));
    ImGui::SetCursorScreenPos(P(548 + 150, kPanelY + 12));
    if (ImGui::SmallButton("Copy")) ImGui::SetClipboardText(log_text().c_str());
    ImGui::SameLine();
    if (ImGui::SmallButton("Save as")) {
        g_save_text = log_text();
        static const SDL_DialogFileFilter txt[] = {{"Text", "log;txt"}};
        SDL_ShowSaveFileDialog(on_save_picked, nullptr, g_window, txt, 1, "chronovan.log");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Open log folder"))
        SDL_OpenURL(file_url(g_project.path(std::string("logs") + kSep + "launcher")).c_str());
    ImGui::PopFont();
    ImGui::SetCursorScreenPos(back);
    ImGui::BeginChild("log", ImVec2(S(360), S(kPanelH - 66)), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    ImGui::PushFont(font(false), S(13.5f));
    for (const std::string &l : g_log) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(line_colour(l)));
        ImGui::TextUnformatted(l.c_str());
        ImGui::PopStyleColor();
    }
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) ImGui::SetScrollHereY(1.0f);
    ImGui::PopFont();
    ImGui::EndChild();
}

void info_row(float y, const char *label, const std::string &value) {
    text(true, 14, 566, y, kGold, label);
    text(false, 15, 676, y, kCream, value, 250);
}

// the right half when no panel is open: what is installed, from what, and how to play
void info_panel() {
    const float x = 548, y = kPanelY, w = 392, h = kPanelH;
    g_dl->AddRectFilled(P(x + 3, y + 4), P(x + w + 3, y + h + 4), rgba(0, 0, 0, 120), S(10));
    g_dl->AddRectFilled(P(x, y), P(x + w, y + h), rgba(23, 34, 59, 150), S(10));
    g_dl->AddRect(P(x, y), P(x + w, y + h), kGold, S(10), 0, S(2));
    text(true, 21, x + 18, y + 16, kCream, "Sly Cooper: Thieves in Time");
    text(false, 15, x + 18, y + 44, rgba(170, 180, 205), g_project.title_id + "  |  " + g_project.region + " " + g_project.version +
         (g_info.version.empty() ? "" : "  |  ChronoVan " + g_info.version));
    g_dl->AddLine(P(x + 18, y + 72), P(x + w - 18, y + 72), rgba(232, 176, 58, 90), S(1));
    float r = y + 86;
    info_row(r, "Status", !disk().installed ? "Not built yet" : disk().outdated ? "Rebuild needed" : "Ready to play");
    r += 26;
    info_row(r, "Build", play_build()); r += 26;
    info_row(r, "Built", g_info.built); r += 26;
    info_row(r, "Last played", g_info.last_played); r += 26;
    info_row(r, "Saves", g_info.saves); r += 34;
    g_dl->AddLine(P(x + 18, r), P(x + w - 18, r), rgba(232, 176, 58, 90), S(1));
    r += 14;
    text(true, 16, x + 18, r, kCream, "In the game"); r += 30;
    const char *keys[][2] = {{"F10 / Esc", "settings menu"}, {"F3 / L3", "Binocucom"}, {"F1", "FPS on screen"}, {"F2", "render scale"}};
    for (auto &k : keys) { info_row(r, k[0], k[1]); r += 26; }
    text(false, 13, x + 18, y + h - 30, rgba(170, 180, 205), "Built from your own copy. No game files are distributed.");
}

// minimise and close, drawn in the frame's style (the window has no system title bar)
void window_buttons() {
    const struct { const char *id; float x; bool close; } b[] = {{"##min", 880, false}, {"##close", 912, true}};
    for (auto &k : b) {
        bool hov = false;
        const bool pressed = hit(k.id, k.x, 14, 28, 24, true, hov);
        const ImU32 fill = hov ? (k.close ? IM_COL32(200, 51, 51, 255) : IM_COL32(32, 48, 84, 255)) : IM_COL32(23, 34, 59, 255);
        g_dl->AddRectFilled(P(k.x, 14), P(k.x + 28, 38), fill, S(5));
        g_dl->AddRect(P(k.x, 14), P(k.x + 28, 38), hov ? IM_COL32(255, 213, 107, 255) : kGold, S(5), 0, S(1.5f));
        const ImVec2 c = P(k.x + 14, 26);
        const float r = S(5);
        if (k.close) {
            g_dl->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), kCream, S(2));
            g_dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), kCream, S(2));
        } else {
            g_dl->AddLine(ImVec2(c.x - r, c.y + r * 0.6f), ImVec2(c.x + r, c.y + r * 0.6f), kCream, S(2));
        }
        if (pressed) {
            if (k.close) { SDL_Event e = {}; e.type = SDL_EVENT_QUIT; SDL_PushEvent(&e); }
            else SDL_MinimizeWindow(g_window);
        }
    }
}

// a modal in the middle of the window; the window style has no padding, so the popup sets its own
bool begin_modal(const char *name) {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(S(420), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(16), S(14)));
    const bool open = ImGui::BeginPopupModal(name, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
    ImGui::PopStyleVar();
    return open;
}

// setup downloads about 300 MB: say what and why before it starts
void setup_popup() {
    if (g_ask_setup) { ImGui::OpenPopup("Install what the game needs?"); g_ask_setup = false; }
    if (!begin_modal("Install what the game needs?")) return;
    ImGui::PushFont(font(false), S(15));
    ImGui::TextWrapped("Missing: %s. Build installs it once, from GitHub: about 300 MB in all. That is the Project Nativ "
                       "toolchain and Python (about 245 MB), its source, and a portable Git (about 53 MB) if Git is not "
                       "installed. Everything goes into the tools folder of this project, and nothing needs administrator "
                       "rights. The build follows and takes about 30 to 40 minutes, more on a slower PC.", g_setup_missing.c_str());
    ImGui::Spacing();
    const bool install = ImGui::Button("Install and build");
    ImGui::SameLine();
    if (ImGui::Button("Not now")) { ImGui::CloseCurrentPopup(); g_status = "Nothing was downloaded."; }
    if (install && g_task == Task::None) { ImGui::CloseCurrentPopup(); begin_setup(); }
    ImGui::PopFont();
    ImGui::EndPopup();
}

// one stray click must not be enough for the launcher to replace itself and restart
void update_popup() {
    if (g_ask_update) { ImGui::OpenPopup("Replace ChronoVan?"); g_ask_update = false; }
    if (!begin_modal("Replace ChronoVan?")) return;
    ImGui::PushFont(font(false), S(15));
    const std::string to = g_update_back ? update::rollback_to() : update::offer();
    ImGui::TextWrapped("%s %s? ChronoVan restarts. Your saves and game files stay.", g_update_back ? "Roll back to" : "Update to", to.c_str());
    ImGui::Spacing();
    const bool yes = ImGui::Button(g_update_back ? "Roll back" : "Update");
    ImGui::SameLine();
    if (ImGui::Button("Not now")) ImGui::CloseCurrentPopup();
    if (yes && g_task == Task::None && !update::busy()) {
        ImGui::CloseCurrentPopup();
        if (g_update_back) update::rollback(); else update::apply();
    }
    ImGui::PopFont();
    ImGui::EndPopup();
}

// the choice when a build left by an earlier launcher is still running
void running_popup() {
    if (g_ask_running) { ImGui::OpenPopup("A build is already running"); g_ask_running = false; }
    if (!begin_modal("A build is already running")) return;
    ImGui::PushFont(font(false), S(15));
    ImGui::TextWrapped("A build started earlier (process %lu) is still running. Attach shows its progress; Kill and restart "
                       "ends it and builds again (your files in tools\\nativ are put back first).", g_lock.pid);
    ImGui::Spacing();
    const bool attach = ImGui::Button("Attach");
    ImGui::SameLine();
    const bool restart = ImGui::Button("Kill and restart");
    ImGui::SameLine();
    if (ImGui::Button("Close")) ImGui::CloseCurrentPopup();
    if ((attach || restart) && g_task == Task::None) {
        ImGui::CloseCurrentPopup();
        if (!g_job.attach(g_lock.pid)) { g_status = "Could not reach the running build (it may have just ended)."; }
        else if (attach) {
            g_task = Task::Build;
            reset_progress();
            g_stage_log = g_project.path(std::string("logs") + kSep + "20_stage_times.tsv");
            g_stage_offset = g_lock.stages_offset;
            log_line("--- attached to build.ps1 (process " + std::to_string(g_lock.pid) + "): progress only, its output is in logs\\20_*.log");
            g_status = "Following a build started earlier. You can keep using your PC.";
        } else {
            log_line("--- build.ps1 (process " + std::to_string(g_lock.pid) + ") ended by force to build again");
            g_job.kill();   // ends it and everything under it; the next build puts tools\nativ back from its marker
            refresh_info();
            start_build();
        }
    }
    ImGui::PopFont();
    ImGui::EndPopup();
}

// closing the window while a build runs: stopping it puts the tools\nativ files back, so ask first
void quit_popup() {
    if (g_ask_quit) { ImGui::OpenPopup("Stop the build and quit?"); g_ask_quit = false; }
    if (!begin_modal("Stop the build and quit?")) return;
    ImGui::PushFont(font(false), S(15));
    ImGui::TextWrapped("A build is running. Quitting stops it first and puts your files in tools\\nativ back, which can take a minute. "
                       "Build again later.");
    ImGui::Spacing();
    const bool stop = ImGui::Button("Stop and quit");
    ImGui::SameLine();
    if (ImGui::Button("Keep building")) ImGui::CloseCurrentPopup();
    if (stop) {
        ImGui::CloseCurrentPopup();
        g_quit_ok = true;
        SDL_Event e = {};
        e.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&e);
    }
    ImGui::PopFont();
    ImGui::EndPopup();
}

// a setup, check or build failed: the status line and the log say why; this offers the two usual next steps
void failed_popup() {
    if (g_ask_failed) { ImGui::OpenPopup("Something went wrong"); g_ask_failed = false; }
    if (!begin_modal("Something went wrong")) return;
    ImGui::PushFont(font(false), S(15));
    ImGui::TextWrapped("%s", g_status.c_str());
    ImGui::Spacing();
    const bool retry = ImGui::Button("Retry");
    ImGui::SameLine();
    const bool copy = ImGui::Button("Copy diagnostics");
    ImGui::SameLine();
    if (!g_missing_word.empty()) {
        if (ImGui::Button("Copy address")) SDL_SetClipboardText(g_missing_word.c_str());
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Puts %s on the clipboard: send it with the problem report", g_missing_word.c_str());
        ImGui::SameLine();
    }
    if (ImGui::Button("Close")) ImGui::CloseCurrentPopup();
    if (copy && ImGui::IsItemHovered()) ImGui::SetTooltip("Makes the problem report and puts its ZIP path on the clipboard");
    if ((retry || copy) && g_task == Task::None) {
        ImGui::CloseCurrentPopup();
        if (retry) start_build();
        else {
            g_diag_zip.clear();
            g_diag_copy = true;
            run(Task::Diag, "collect-diagnostics.ps1", {}, "Collecting diagnostics...");
        }
    }
    ImGui::PopFont();
    ImGui::EndPopup();
}

// an input that another action has: swap them, replace (the other becomes unbound), or leave it
void conflict_popup() {
    static bool shown = false;
    if (input::conflict().active && !shown) { ImGui::OpenPopup("That input is taken"); shown = true; }
    if (!begin_modal("That input is taken")) { shown = shown && input::conflict().active; return; }
    if (!input::conflict().active) { ImGui::CloseCurrentPopup(); shown = false; ImGui::EndPopup(); return; }
    ImGui::PushFont(font(false), S(15));
    ImGui::TextWrapped("%s", input::conflict().text.c_str());
    ImGui::TextWrapped("Swap gives that action the input this one had. Replace leaves it with no input.");
    ImGui::Spacing();
    int choice = -1;
    if (ImGui::Button("Swap")) choice = 0;
    ImGui::SameLine();
    if (ImGui::Button("Replace")) choice = 1;
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) choice = 2;
    if (choice >= 0) { input::resolve(choice); ImGui::CloseCurrentPopup(); shown = false; }
    ImGui::PopFont();
    ImGui::EndPopup();
}

void reset_popup() {
    if (g_ask_reset) { ImGui::OpenPopup("Reset to the standard layout?"); g_ask_reset = false; }
    if (!begin_modal("Reset to the standard layout?")) return;
    ImGui::PushFont(font(false), S(15));
    if (g_reset_id.empty()) ImGui::TextWrapped("Every profile (the keyboard and every controller) goes back to its standard layout. Your own choices are lost.");
    else ImGui::TextWrapped("This profile goes back to its standard layout. Your own choices for it are lost.");
    const bool pads_only = !g_reset_id.empty() && g_reset_id != "keyboard", keys_only = g_reset_id == "keyboard";
    ImGui::TextWrapped("%s also go back to standard. They are shared by every Project Nativ game on this PC.",
                       pads_only ? "L and R buttons, for every controller," : keys_only ? "The mouse options and Play with" : "The mouse options, Play with, and L and R buttons");
    ImGui::Spacing();
    if (ImGui::Button("Reset")) {
        std::string why;
        const bool ok = g_reset_id.empty() ? input::reset_all(why) : input::reset(g_reset_id, why);
        g_option_error = ok ? "" : why;
        if (!ok) log_line("input: reset: " + why);
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Keep")) ImGui::CloseCurrentPopup();
    ImGui::PopFont();
    ImGui::EndPopup();
}

void apply_style() {
    ImGui::StyleColorsDark();
    ImGuiStyle &st = ImGui::GetStyle();
    st.WindowPadding = ImVec2(0, 0);
    st.FrameRounding = 4.0f;
    st.GrabRounding = 4.0f;
    st.ItemSpacing = ImVec2(8, 7);
    ImVec4 *c = st.Colors;
    const ImVec4 gold(0.91f, 0.69f, 0.23f, 1), navy(0.09f, 0.13f, 0.23f, 1), navy_hi(0.13f, 0.19f, 0.33f, 1);
    c[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = ImVec4(0.07f, 0.05f, 0.09f, 0.98f);
    c[ImGuiCol_Border] = gold;
    c[ImGuiCol_Text] = ImVec4(0.95f, 0.90f, 0.78f, 1);
    c[ImGuiCol_FrameBg] = navy;
    c[ImGuiCol_FrameBgHovered] = navy_hi;
    c[ImGuiCol_FrameBgActive] = navy_hi;
    c[ImGuiCol_CheckMark] = gold;
    c[ImGuiCol_Button] = navy;
    c[ImGuiCol_ButtonHovered] = navy_hi;
    c[ImGuiCol_ButtonActive] = navy_hi;
    c[ImGuiCol_Header] = navy;
    c[ImGuiCol_HeaderHovered] = navy_hi;
    c[ImGuiCol_HeaderActive] = navy_hi;
    c[ImGuiCol_ScrollbarGrab] = navy_hi;
    c[ImGuiCol_NavCursor] = gold;
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = navy;   // popups
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.55f);   // the default is light grey and washes the window out
}

} // namespace

bool app_init(SDL_Window *window, SDL_GPUDevice *gpu) {
    g_window = window;
    g_gpu = gpu;
    apply_style();
    g_ready = g_project.load();
    if (!g_ready) { g_status = g_project.error; return false; }

    ImGuiIO &io = ImGui::GetIO();
    const std::string fonts = g_project.path(std::string("assets") + kSep + "fonts" + kSep);
    if (file_exists(fonts + "Truculenta-SemiBold.ttf")) g_font = io.Fonts->AddFontFromFileTTF((fonts + "Truculenta-SemiBold.ttf").c_str(), 16.0f);
    if (file_exists(fonts + "Truculenta-Bold.ttf")) g_font_bold = io.Fonts->AddFontFromFileTTF((fonts + "Truculenta-Bold.ttf").c_str(), 16.0f);
    if (g_font) io.FontDefault = g_font;

    const std::string ui = g_project.path(std::string("assets") + kSep + "launcher" + kSep + "ui" + kSep);
    for (const char *n : kSprites) g_spr[n] = load_texture(gpu, ui + n + ".png");

    // this session's log file: logs\launcher\<stamp>.log (logs\ is never committed)
    const std::string logdir = g_project.path(std::string("logs") + kSep + "launcher");
    SDL_Time now = 0;
    SDL_DateTime dt;
    if (SDL_CreateDirectory(logdir.c_str()) && SDL_GetCurrentTime(&now) && SDL_TimeToDateTime(now, &dt, true)) {
        char name[40];
        SDL_snprintf(name, sizeof name, "%04d%02d%02d_%02d%02d%02d.log", dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second);
        g_logpath = logdir + kSep + name;
    }

    g_settings.load();
    std::string pack;
    if (read_text(g_project.path(std::string("overrides") + kSep + g_project.title_id + kSep + "pack.toml"), pack)) g_languages = pack_languages(pack);
    input::set_settings_files(g_project.game_settings(), nativ_shared_settings());
    // asked again at the moment of writing: the second-old answer of disk() is for drawing only
    input::set_game_probe([] { return g_task == Task::Play || engine_process_running("game_host.exe"); });
    input::init(log_line);
    refresh_info();
    g_ask_running = running_build(g_lock);
    g_status = g_project.build_installed(play_build()) ? "Ready. Press Play." : "Pick your files, then Build.";
    update::init(g_project.root, g_settings, g_info.version, log_line);
    if (disk().outdated) g_status = "The game's patches changed: press Rebuild first.";
    return true;
}

int app_hit_test(int x, int y, int w, int h) {
    const int e = 6;   // resize border, window points
    const bool l = x < e, r = x >= w - e, t = y < e, b = y >= h - e;
    if (t && l) return SDL_HITTEST_RESIZE_TOPLEFT;
    if (t && r) return SDL_HITTEST_RESIZE_TOPRIGHT;
    if (b && l) return SDL_HITTEST_RESIZE_BOTTOMLEFT;
    if (b && r) return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
    if (t) return SDL_HITTEST_RESIZE_TOP;
    if (b) return SDL_HITTEST_RESIZE_BOTTOM;
    if (l) return SDL_HITTEST_RESIZE_LEFT;
    if (r) return SDL_HITTEST_RESIZE_RIGHT;
    // the same grid as app_frame: drag by the strip above the right panel (left of the window buttons) or the top edge
    const float u = std::fmin(w / kDesignW, h / kDesignH);
    const float dx = (x - (w - kDesignW * u) * 0.5f) / u, dy = (y - (h - kDesignH * u) * 0.5f) / u;
    if (dy < 12 || (dy < kPanelY - 4 && dx > 528 && dx < 876)) return SDL_HITTEST_DRAGGABLE;
    return SDL_HITTEST_NORMAL;
}

// the window was asked to close: false keeps it open (a build is running and the player has not confirmed yet)
bool app_quit_requested() {
    if (update::writing()) { g_status = "Installing the update: close the window when it is done."; return false; }
    if (g_task == Task::Build && !g_cancel_at && !g_quit_ok) { g_ask_quit = true; return false; }
    return true;
}

void app_shutdown() {
    input::shutdown();
    update::shutdown();
    if (g_task == Task::Play) g_job.release();   // closing the launcher does not close the game
    else {
        // a running build gets the same chance as Cancel to put the tools\nativ files back before it is ended
        if (g_task == Task::Build && !g_cancel_at) log_line("--- launcher closed during a build: asking build.ps1 to stop (Ctrl+C)");
        if (g_task == Task::Build && (g_cancel_at || g_job.interrupt())) {
            SDL_HideWindow(g_window);
            const Uint64 t0 = g_cancel_at ? g_cancel_at : SDL_GetTicks();
            while (!g_job.finished() && SDL_GetTicks() - t0 < (g_job.interrupt_result() == 0 ? kForceAfterMs : kForceIfNotSentMs))
                SDL_Delay(50);
        }
        g_job.kill();
    }
    for (auto &kv : g_spr) release_texture(g_gpu, kv.second);
    g_spr.clear();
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
        if (!g_save_path.empty()) {
            if (!SDL_SaveFile(g_save_path.c_str(), g_save_text.data(), g_save_text.size()))
                g_status = std::string("Could not save the log: ") + SDL_GetError();
            g_save_path.clear();
            g_save_text.clear();
        }
    }
    if (!g_update_zip.empty()) { update::apply_zip(g_update_zip); g_update_zip.clear(); }
    bool update_failed = false;
    const std::string update_news = update::take_message(update_failed);
    if (!update_news.empty()) g_status = update_news;
    if (update_failed) g_panel = Panel::Log;
    // job output and state
    std::vector<std::string> lines;
    g_job.take_lines(lines);
    for (const std::string &l : lines) {
        log_line(l);
        const std::string tag = "attach this to the bug report: ";   // collect-diagnostics.ps1's last line
        if (g_task == Task::Diag && l.compare(0, tag.size(), tag) == 0) g_diag_zip = l.substr(tag.size());
        // dry run: "set 'shadow': a -> b (n files)" names the patches, "  ok  <patch>" ends each check
        if (g_task == Task::Check && l.compare(0, 5, "set '") == 0) {
            g_patch_n = 1;
            for (size_t at = l.find(" -> "); at != std::string::npos; at = l.find(" -> ", at + 4)) ++g_patch_n;
        }
        if (g_task == Task::Check && l.compare(0, 6, "  ok  ") == 0) ++g_patch_k;
        if (g_task == Task::Setup && l.compare(0, 7, "[setup ") == 0) {   // "[setup 2/5] Project Nativ"
            const size_t slash = l.find('/'), close = l.find("] ");
            if (slash != std::string::npos && close != std::string::npos && slash < close)
                g_setup_step = l.substr(7, slash - 7) + " of " + l.substr(slash + 1, close - slash - 1) + ": " + l.substr(close + 2);
        }
    }
    if (g_task == Task::Build && g_cancel_at) {   // cancelling: the helper's answer, then the wait for build.ps1
        const int r = g_job.interrupt_result();
        if (r >= 0 && !g_cancel_reported) {
            g_cancel_reported = true;
            log_line(r == 0 ? "--- Ctrl+C sent to build.ps1" : "--- Ctrl+C not sent (helper exit " + std::to_string(r) + "): ending it by force in 10 s");
        }
        if (SDL_GetTicks() - g_cancel_at > (r == 0 ? kForceAfterMs : kForceIfNotSentMs) && !g_job.finished()) cancel_job(true);
    }
    if (g_task == Task::Build && SDL_GetTicks() >= g_next_poll) { poll_stages(); g_next_poll = SDL_GetTicks() + 500; }
    if (g_task != Task::None && g_job.finished()) on_job_finished();

    input::update();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("ChronoVan", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);
    g_dl = ImGui::GetWindowDrawList();
    g_u = std::fmin(vp->WorkSize.x / kDesignW, vp->WorkSize.y / kDesignH);
    g_org = ImVec2(vp->WorkPos.x + (vp->WorkSize.x - kDesignW * g_u) * 0.5f, vp->WorkPos.y + (vp->WorkSize.y - kDesignH * g_u) * 0.5f);

    g_t = (float)ImGui::GetTime();
    g_dt = std::fmin(ImGui::GetIO().DeltaTime, 0.1f);
    g_stamp_age += g_dt;
    g_shine_age += g_dt;
    sprite("base", 0, 0);   // window frame, banner with the title, the Your files card, the progress track
    glint("glint_base", 0, 0);
    twinkles();
    int new_year = 0;
    const Season now = anim() ? season(&new_year) : Season::None;
    if (now == Season::Christmas) { snow(); lights(); }
    else if (now == Season::NewYear) { fireworks(); tinsel(); pennants(); new_year_greeting(new_year); }
    else chrono_motes();

    if (!g_ready) {
        sprite("stamp_red", 53.2f, 80.3f);
        text(true, 15, 30, 470, kAmber, "Setup needed");
        ImGui::SetCursorScreenPos(P(30, 492));
        ImGui::PushTextWrapPos(P(500, 0).x);
        ImGui::TextColored(ImVec4(0.95f, 0.90f, 0.78f, 1), "%s", g_status.c_str());
        ImGui::PopTextWrapPos();
        ImGui::End();
        return;
    }

    const bool busy = g_task != Task::None || update::busy();
    const bool installed = disk().installed;
    const bool nativ_ok = disk().nativ;
    const std::string &missing = disk().missing;

    stamp(installed);
    files_rows(busy);
    firmware_link(busy);

    const bool stale = installed && disk().outdated;   // the build was made from other patches than the ones here
    const bool play_on = installed && !busy && !stale;
    const bool play_pressed = control("play", 22, 356.4f, 26, 360, 477, 45, play_on);
    play_shine(play_on, play_on && ImGui::IsItemHovered());
    if (stale && !busy && ImGui::IsItemHovered()) ImGui::SetTooltip("This build is older than the game's patches: press Rebuild");
    bool play_started = false;
    if (play_pressed) {   // the game reads the profiles from the folder named in its environment (docs/INPUT_MAP.md)
        input::set_game_env();
        set_language_env();
        if (g_settings.vsync) SDL_setenv_unsafe("RECOMP_PRESENT_MODE", "fifo", 1);
        play_started = run(Task::Play, "phase2_play_manual.ps1", play_args(), "Game running...");
        input::clear_game_env();
        SDL_unsetenv_unsafe("RECOMP_GAME_LANGUAGE");
        if (g_settings.vsync) SDL_unsetenv_unsafe("RECOMP_PRESENT_MODE");
    }
    if (play_started && g_settings.minimize_on_play) SDL_MinimizeWindow(g_window);

    if (small_button("install", 22, 416.4f, installed ? "icon_refresh" : "icon_download", installed ? "Rebuild" : "Build",
                     !busy && inputs_ok()))
        start_build();
    if (!busy && !inputs_ok() && ImGui::IsItemHovered()) ImGui::SetTooltip("Pick a valid PKG, RIF and PSVUPDAT.PUP first");
    if (control("saves", 186.6f, 416.4f, 190, 419, 150, 29, true)) {
        std::string dir = g_project.save_dir();
        if (dir_exists(dir)) SDL_OpenURL(file_url(dir).c_str());
        else g_status = "No saves yet: play once first. Backups of each session go to out\\saves.";
    }
    if (control("diag", 351.2f, 416.4f, 354, 419, 150, 29, !busy)) {
        g_diag_zip.clear();
        run(Task::Diag, "collect-diagnostics.ps1", {}, "Collecting diagnostics...");
    }

    const std::string offer = update::offer();
    if (!offer.empty() && !busy) update_offer(offer);

    // progress caption, bar and status line
    std::string caption;
    if (update::busy()) caption = update::caption();
    else if (g_task == Task::Setup) caption = g_setup_step.empty() ? std::string("Installing...") : "Installing " + g_setup_step;
    else if (g_task == Task::Check)
        caption = g_patch_n ? "Checking patch " + std::to_string(std::min(g_patch_k + 1, g_patch_n)) + " of " + std::to_string(g_patch_n)
                            : std::string("Checking your files...");
    else if (g_task == Task::Diag) caption = "Collecting diagnostics...";
    else if (g_task == Task::Build && g_cancel_at) caption = "Stopping...";
    else if (g_task == Task::Build)
        caption = (g_stage_idx ? "Stage " + std::to_string(g_stage_idx) + " of 6: " + g_stage_now : std::string("Starting")) + " (" +
                  std::to_string((int)(g_progress * 100 + 0.5f)) + "%)";
    else if (g_progress >= 1.0f) caption = "Build finished (100%)";
    if (stale && !busy) text_centered(true, 17, 265, 487, kAmber, "The game's patches changed: press Rebuild to play");
    else if (!caption.empty()) text_centered(true, 17, 265, 487, kWhite, caption);
    const bool updating = update::busy();
    const bool indeterminate = updating ? update::progress() < 0
                                        : g_task == Task::Setup || g_task == Task::Check || g_task == Task::Diag;
    const bool bar = indeterminate || updating || g_task == Task::Build || g_progress > 0.0f;
    if (indeterminate) progress(0, true);
    else if (bar) progress(updating ? update::progress() : g_progress, false);
    if (updating ? update::cancellable() : indeterminate || (g_task == Task::Build && !g_cancel_at)) {
        bool hov = false;
        if (hit("cancel", 456, 486, 52, 22, true, hov)) { if (updating) update::cancel(); else cancel_job(false); }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip(g_task == Task::Build ? "Stop the build (your files are put back first)" : "Stop now");
        text(true, 15, 460, 488, hov ? rgba(255, 213, 107) : kGold, "Cancel");
    }
    if (bar) {
        glint("glint_track", 0, 0);
    } else {
        sprite("idle_track", 18, 507);   // idle: cover the empty track that base.png carries with plain background
    }
    const bool warn = !nativ_ok && !busy;
    text(false, 15, 22, 537, warn ? kAmber : kCream, warn ? "Build installs what is missing first: " + missing + "." : g_status, 486);

    // bottom bars: Log and Settings open a panel over the right side
    bool hov = false;
    if (hit("logbar", 26, 595, 228, 25, true, hov)) g_panel = g_panel == Panel::Log ? Panel::None : Panel::Log;
    sprite(g_panel == Panel::Log ? (hov ? "log_open_hover" : "log_open") : (hov ? "log_hover" : "log"), 22, 592);
    glint("glint_log", 22, 592);
    if (hit("settingsbar", 273, 595, 228, 25, true, hov)) g_panel = g_panel == Panel::Settings ? Panel::None : Panel::Settings;
    sprite(hov || g_panel == Panel::Settings || g_panel == Panel::Controls ? "settings_hover" : "settings", 268.9f, 592);
    glint("glint_settings", 268.9f, 592);

    confetti();
    particles_draw();
    if (g_panel == Panel::Log) log_panel();
    else if (g_panel == Panel::Settings) settings_panel();
    else if (g_panel == Panel::Controls) controls_panel();
    else info_panel();
    window_buttons();
    running_popup();
    quit_popup();
    failed_popup();
    setup_popup();
    update_popup();
    conflict_popup();
    reset_popup();
    ImGui::End();
}
