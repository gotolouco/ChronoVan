// update.cpp - see update.h.
#include "update.h"

#include "engine.h"
#include "project.h"
#include "version.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <vector>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace update {
namespace {

const long long kCheckEvery = 6 * 3600;   // seconds between two looks for a release
const Uint64 kCheckTimeoutMs = 30000;     // the script gives GitHub 5 s; this is for a PowerShell that hangs
const Uint64 kGoodStartMs = 5000;         // alive this long with the window up: the new version works

enum class Run { None, Check, Install };

std::string g_root;                       // with trailing separator
Settings *g_settings = nullptr;
void (*g_log)(const std::string &) = nullptr;
Job g_job;
Run g_run = Run::None;
std::string g_installed, g_tag, g_error, g_message, g_rollback_to;
bool g_writing = false, g_relaunch = false, g_failed = false, g_stale = false, g_cleaned = false;
float g_pct = -1;
Uint64 g_started = 0, g_init_at = 0, g_next_read = 0;

std::string slurp(const std::string &path) {
    std::string text;
    read_text(path, text);
    return text;
}

std::string trimmed(std::string dir) {   // a trailing backslash would escape the closing quote of the argument
    while (!dir.empty() && (dir.back() == '\\' || dir.back() == '/')) dir.pop_back();
    return dir;
}

std::string in_logs(const std::string &root, const char *name) { return root + "logs" + kSep + name; }

std::string data() {
    const std::string d = user_data_dir();
    return d.empty() ? "" : d + "update" + kSep;
}

std::string marker_state(const std::string &root) { return json_string(slurp(in_logs(root, "update_pending.json")), "state"); }

// the value of "key=value" on its own line
std::string line_value(const std::string &text, const std::string &key) {
    const std::string all = "\n" + text;
    size_t p = all.find("\n" + key + "=");
    if (p == std::string::npos) return "";
    p += key.size() + 2;
    size_t end = all.find('\n', p);
    std::string v = all.substr(p, end == std::string::npos ? std::string::npos : end - p);
    if (!v.empty() && v.back() == '\r') v.pop_back();
    return v;
}

void remove_tree(const std::string &dir) {
    int n = 0;
    char **names = SDL_GlobDirectory(dir.c_str(), nullptr, 0, &n);
    std::vector<std::string> all;
    for (int i = 0; names && i < n; ++i) all.push_back(dir + kSep + names[i]);
    SDL_free(names);
    // children before their folder: a child's path is always longer
    std::sort(all.begin(), all.end(), [](const std::string &a, const std::string &b) { return a.size() > b.size(); });
    for (const std::string &p : all) SDL_RemovePath(p.c_str());
    SDL_RemovePath(dir.c_str());
}

void say(const std::string &message, bool failed = false) {
    g_message = message;
    g_failed = failed;
}

void read_state() {
    g_stale = file_exists(in_logs(g_root, "build_stale"));
    g_rollback_to.clear();
    const std::string info = slurp(data() + "previous" + kSep + "info.txt");
    // only the folder that was updated, and only while the version that update installed is still the one here
    if (SDL_strcasecmp(line_value(info, "root").c_str(), trimmed(g_root).c_str()) == 0 && line_value(info, "version") == g_installed)
        g_rollback_to = line_value(info, "from");
}

bool start(Run run, std::vector<std::string> args) {
    args.insert(args.end(), {"-Root", trimmed(g_root), "-DataDir", trimmed(user_data_dir())});
    const std::vector<std::string> cmd = engine_command(g_root, "update.ps1", args);
    if (cmd.empty() || !g_job.start(cmd, g_root)) return false;
    g_run = run;
    g_started = SDL_GetTicks();
    return true;
}

void install(const std::string &tag, std::vector<std::string> args, const char *log) {
    if (!g_settings || busy()) return;
    if (g_run == Run::Check) { g_job.kill(); g_run = Run::None; }
    g_tag = tag;
    g_writing = false;
    g_pct = -1;
    g_error.clear();
#ifdef _WIN32
    args.insert(args.end(), {"-LauncherPid", std::to_string(GetCurrentProcessId())});
#endif
    g_log(log);
    if (!start(Run::Install, args)) say("Could not start the updater.", true);
}

void on_line(const std::string &line) {
    if (line.compare(0, 7, "latest=") == 0) {
        g_settings->latest_tag = line.substr(7);
        g_settings->save();
        return;
    }
    const std::string msg = line.compare(0, 8, "update: ") == 0 ? line.substr(8) : line;
    if (msg.compare(0, 9, "download ") == 0) { g_pct = std::atoi(msg.c_str() + 9) / 100.0f; return; }
    g_log(line);
    if (msg == "writing") g_writing = true;
    else if (msg == "relaunch") g_relaunch = true;
    else if (msg.compare(0, 7, "error: ") == 0) g_error = msg.substr(7);
}

void drain() {
    std::vector<std::string> lines;
    g_job.take_lines(lines);
    for (const std::string &l : lines) on_line(l);
}

// the new version has been up for a while: the renamed exe and DLL and the marker can go
void clean_up() {
    const std::string state = marker_state(g_root);
    if (state == "writing") return;   // another launcher is replacing files now
    for (const char *pattern : {"ChronoVan.exe*.old", "SDL3.dll*.old"}) {
        int n = 0;
        char **names = SDL_GlobDirectory(g_root.c_str(), pattern, 0, &n);
        for (int i = 0; names && i < n; ++i) SDL_RemovePath((g_root + names[i]).c_str());
        SDL_free(names);
    }
    if (state == "swapped") SDL_RemovePath(in_logs(g_root, "update_pending.json").c_str());
}

}  // namespace

bool repair_before_start() {
    const char *base = SDL_GetBasePath();
    if (!base) return false;
    const std::string root = base;   // an installed copy has the launcher at its root
    if (marker_state(root) != "writing") return false;
    // the copy the update left in the data folder: tools\update.ps1 itself may be half replaced
    std::string script = data() + "update.ps1";
    if (!file_exists(script)) script = root + "tools" + kSep + "update.ps1";
    const std::vector<std::string> cmd = engine_script(script, {"-Repair", "-Root", trimmed(root), "-DataDir", trimmed(user_data_dir())});
    Job job;
    if (cmd.empty() || !job.start(cmd, root)) return false;
    while (!job.finished()) SDL_Delay(50);
    if (job.exit_code() == 0 && marker_state(root) != "writing" && engine_start(root + "ChronoVan.exe", root)) return true;
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "ChronoVan",
                             "An update is still being installed, or was cut short and could not be undone. Wait a "
                             "minute and start ChronoVan again. If this stays, see logs\\update.log, or download "
                             "ChronoVan again and extract it over this folder.", nullptr);
    return false;
}

void init(const std::string &root, Settings &settings, const std::string &changelog_version, void (*log)(const std::string &)) {
    g_root = root;
    g_settings = &settings;
    g_log = log;
    g_init_at = SDL_GetTicks();
    g_installed = json_string(slurp(root + "manifest.json"), "version");
    if (g_installed.empty()) g_installed = changelog_version;
    read_state();

    const std::string failed = in_logs(root, "update_failed");
    if (file_exists(failed)) {   // written by the script when the new launcher died right after an update
        g_log("--- " + slurp(failed));
        SDL_RemovePath(failed.c_str());
        say("The new version did not start: the previous one is back.", true);
    }

    SDL_Time now = 0;
    if (!settings.check_updates || !SDL_GetCurrentTime(&now)) return;
    const long long seconds = now / 1000000000;
    if (seconds >= settings.last_check && seconds - settings.last_check < kCheckEvery) return;
    settings.last_check = seconds;
    settings.save();
    start(Run::Check, {"-Check"});
}

void frame() {
    if (!g_settings) return;
    if (g_run != Run::None) {
        const bool done = g_job.finished();   // read first: then drain() has every line
        drain();
        if (g_relaunch) { g_job.release(); g_run = Run::None; return; }
        if (done) {
            if (g_run == Run::Install) {
                const std::string why = g_error.empty() ? "see the log" : g_error;
                if (g_job.exit_code() != 0) say("Update failed: " + why + ".", true);
                g_writing = false;
                read_state();
            }
            g_run = Run::None;
        } else if (g_run == Run::Check && SDL_GetTicks() - g_started > kCheckTimeoutMs) {
            g_job.kill();
            g_run = Run::None;
        }
    }
    if (!g_cleaned && SDL_GetTicks() - g_init_at > kGoodStartMs) { g_cleaned = true; clean_up(); }
    if (SDL_GetTicks() >= g_next_read) { g_next_read = SDL_GetTicks() + 1000; read_state(); }   // a build clears the stamp
}

void shutdown() {
    if (!busy()) return;
    if (cancellable()) cancel();
    else g_job.release();
}

bool busy() { return g_run == Run::Install; }
bool writing() { return busy() && g_writing; }
bool cancellable() { return busy() && !g_writing; }
bool relaunching() { return g_relaunch; }
bool stale() { return g_stale; }
float progress() { return g_writing ? -1 : g_pct; }
std::string rollback_to() { return g_rollback_to; }

std::string offer() {
    return g_settings && g_settings->check_updates && version_newer(g_settings->latest_tag, g_installed) ? g_settings->latest_tag : "";
}

std::string caption() {
    if (g_writing) return "Installing the update...";
    if (g_pct >= 0 && g_pct < 1) return "Downloading " + g_tag + " (" + std::to_string((int)(g_pct * 100 + 0.5f)) + "%)";
    return "Preparing the update...";
}

void apply() {
    const std::string tag = offer();
    if (!tag.empty()) install(tag, {"-Apply", "-Version", tag}, "> update.ps1 -Apply");
}

void apply_zip(const std::string &path) { install("local", {"-Apply", "-FromLocalZip", path}, "> update.ps1 -Apply -FromLocalZip"); }

void rollback() {
    if (!g_rollback_to.empty()) install("local", {"-Rollback"}, "> update.ps1 -Rollback");
}

void cancel() {
    if (!cancellable()) return;
    drain();                  // the script may have started writing since the last frame
    if (g_writing) return;    // (a kill in the short gap left is what -Repair is for)
    g_job.kill();
    g_run = Run::None;
    if (!data().empty()) remove_tree(data() + g_tag);
    g_log("--- update cancelled by the player");
    say("Update cancelled: nothing changed.");
}

std::string take_message(bool &failed) {
    failed = g_failed;
    const std::string m = g_message;
    g_message.clear();
    g_failed = false;
    return m;
}

}  // namespace update
