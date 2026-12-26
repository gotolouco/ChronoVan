// project.cpp - see project.h. Reads project.psd1 and builds.json with small string scans: both files are literals only
// (AUDIT rule for project.psd1), so no PowerShell or JSON library is needed.
#include "project.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

bool file_exists(const std::string &path) {
    SDL_PathInfo info;
    return SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_FILE;
}

bool dir_exists(const std::string &path) {
    SDL_PathInfo info;
    return SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_DIRECTORY;
}

double free_gb(const std::string &dir) {
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, nullptr, 0);
    if (n <= 0) return -1;
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, &w[0], n);
    ULARGE_INTEGER avail;
    if (GetDiskFreeSpaceExW(w.c_str(), &avail, nullptr, nullptr)) return avail.QuadPart / 1073741824.0;
#else
    (void)dir;   // shortcut: Windows only, Phase 2 asks the engine
#endif
    return -1;
}

std::string file_url(const std::string &path) {
    std::string url = "file:///";
    for (char c : path) {
        if (c == '\\') url += '/';
        else if (c == ' ') url += "%20";
        else url += c;
    }
    return url;
}

static std::string without_cr(std::string s) {   // a Git checkout may rewrite line endings: not a change
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}

bool build_outdated(const std::string &root, const std::string &build) {
    const std::string kept = root + "out" + kSep + build + ".inputs" + kSep;
    int n = 0, files = 0;
    char **names = SDL_GlobDirectory(kept.c_str(), nullptr, 0, &n);
    bool differs = false;
    for (int i = 0; names && i < n && !differs; ++i) {
        if (!file_exists(kept + names[i])) continue;   // a folder
        std::string was, now;
        ++files;
        differs = !read_text(kept + names[i], was) || !read_text(root + names[i], now) || without_cr(was) != without_cr(now);
    }
    SDL_free(names);
    return differs || files == 0;   // none kept: built before build.ps1 kept them
}

int build_outdated_selftest(std::string &report) {
    const std::string root = "chronovan_selftest_build/", now = root + "patches/p.patch", was = root + "out/b.inputs/patches/p.patch";
    int n = 0, bad = 0;
    auto put = [](const std::string &f, const char *text) { SDL_SaveFile(f.c_str(), text, SDL_strlen(text)); };
    auto check = [&](bool outdated, const char *what) {
        ++n;
        if (build_outdated(root, "b") != outdated) { ++bad; report += std::string("FAIL build: ") + what + "\n"; }
    };
    SDL_RemovePath(was.c_str());
    SDL_CreateDirectory((root + "patches").c_str());
    SDL_CreateDirectory((root + "out/b.inputs/patches").c_str());
    put(now, "a\nb\n");
    check(true, "nothing kept by the build");
    put(was, "a\nb\n");
    check(false, "same files");
    put(was, "a\r\nb\r\n");
    check(false, "line endings only");
    put(now, "a\nc\n");
    check(true, "a patch changed");
    SDL_RemovePath(now.c_str());
    check(true, "a patch is gone");
    for (const char *f : {"out/b.inputs/patches/p.patch", "out/b.inputs/patches", "out/b.inputs", "out", "patches", ""})
        SDL_RemovePath((root + f).c_str());
    report += std::to_string(n) + " build checks, " + std::to_string(bad) + " failed\n";
    return bad;
}

bool read_text(const std::string &path, std::string &out) {
    size_t size = 0;
    void *data = SDL_LoadFile(path.c_str(), &size);
    if (!data) return false;
    out.assign(static_cast<const char *>(data), size);
    SDL_free(data);
    return true;
}

struct Language { const char *name, *code, *label; };
// SDL's ISO 639 codes. A Vita has two Spanish and two Portuguese settings; the game answers to one of each, so the code is enough
static const Language kLanguages[] = {{"english_us", "en", "English"}, {"french", "fr", "Fran\xC3\xA7" "ais"},
                                      {"spanish", "es", "Espa\xC3\xB1ol"}, {"portuguese_br", "pt", "Portugu\xC3\xAAs (Brasil)"}};

std::vector<std::string> pack_languages(const std::string &pack_text) {
    std::vector<std::string> out;
    for (size_t pos = 0; pos < pack_text.size();) {
        size_t end = pack_text.find('\n', pos);
        if (end == std::string::npos) end = pack_text.size();
        const std::string line = pack_text.substr(pos, end - pos);
        pos = end + 1;
        if (line.compare(0, 9, "LANGUAGES") != 0) continue;
        const size_t q1 = line.find('"'), q2 = q1 == std::string::npos ? q1 : line.find('"', q1 + 1);
        if (q2 == std::string::npos) continue;
        std::string word;
        for (char c : line.substr(q1 + 1, q2 - q1 - 1) + " ") {
            if (c != ' ') { word += c; continue; }
            if (language_label(word)) out.push_back(word);
            word.clear();
        }
        break;
    }
    return out;
}

const char *language_label(const std::string &name) {
    for (const Language &l : kLanguages) if (name == l.name) return l.label;
    return nullptr;
}

std::string match_language(const std::vector<std::string> &offered, const std::vector<std::string> &codes) {
    for (const std::string &code : codes)
        for (const Language &l : kLanguages)
            if (code == l.code)
                for (const std::string &o : offered) if (o == l.name) return o;
    return offered.empty() ? "" : offered[0];
}

std::vector<std::string> system_languages() {
    std::vector<std::string> out;
    int n = 0;
    SDL_Locale **list = SDL_GetPreferredLocales(&n);
    for (int i = 0; list && i < n; ++i) if (list[i]->language) out.push_back(list[i]->language);
    SDL_free(list);
    return out;
}

int language_selftest(std::string &report) {
    int n = 0, bad = 0;
    auto check = [&](bool ok, const char *what) { ++n; if (!ok) { ++bad; report += std::string("FAIL language: ") + what + "\n"; } };
    const std::vector<std::string> four = {"english_us", "french", "spanish", "portuguese_br"};
    check(pack_languages("# LANGUAGES = \"french\"\r\nNAME = \"x\"\r\nLANGUAGES = \"english_us french spanish portuguese_br\"\r\n") == four, "the pack's line");
    check(pack_languages("NAME = \"x\"\n").empty() && pack_languages("LANGUAGES = \"\"").empty(), "no languages");
    check(match_language(four, {"pt", "en"}) == "portuguese_br" && match_language(four, {"de", "fr"}) == "french", "the first preferred one the game has");
    check(match_language(four, {"de"}) == "english_us" && match_language(four, {}) == "english_us" && match_language({}, {"en"}).empty(), "none fits");
    report += std::to_string(n) + " language checks, " + std::to_string(bad) + " failed\n";
    return bad;
}

// project.psd1: "    Key = 'value'" on one line
static std::string psd1_value(const std::string &text, const std::string &key) {
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        size_t k = line.find_first_not_of(" \t");
        if (k == std::string::npos || line.compare(k, key.size(), key) != 0) continue;
        size_t after = k + key.size();
        if (after < line.size() && (std::isalnum((unsigned char)line[after]) || line[after] == '_')) continue;
        size_t q1 = line.find('\'', after), q2 = q1 == std::string::npos ? q1 : line.find('\'', q1 + 1);
        if (line.find('=', after) < q1 && q2 != std::string::npos) return line.substr(q1 + 1, q2 - q1 - 1);
    }
    return "";
}

// "key": "value" inside one JSON object's text
std::string json_string(const std::string &obj, const std::string &key) {
    size_t k = obj.find("\"" + key + "\"");
    if (k == std::string::npos) return "";
    size_t colon = obj.find(':', k + key.size() + 2);
    size_t q1 = colon == std::string::npos ? colon : obj.find('"', colon + 1);
    size_t q2 = q1 == std::string::npos ? q1 : obj.find('"', q1 + 1);
    return q2 == std::string::npos ? "" : obj.substr(q1 + 1, q2 - q1 - 1);
}

bool Project::load() {
    error.clear();
    const char *base = SDL_GetBasePath();   // the launcher's folder, trailing separator included
    if (!base) { error = std::string("no base path: ") + SDL_GetError(); return false; }
    std::string dir = base;
    // walk up from the launcher (out\launcher\ when built, or wherever it was copied in the checkout) to .chronovan
    for (int depth = 0; depth < 6 && !dir.empty(); ++depth) {
        if (file_exists(dir + ".chronovan") && file_exists(dir + "project.psd1")) { root = dir; break; }
        size_t cut = dir.find_last_of("\\/", dir.size() - 2);
        if (cut == std::string::npos) break;
        dir = dir.substr(0, cut + 1);
    }
    if (root.empty()) { error = "ChronoVan folder not found: put the launcher inside the ChronoVan folder"; return false; }

    std::string psd1, text;
    if (!read_text(path("project.psd1"), psd1)) { error = "cannot read project.psd1"; return false; }
    title_id = psd1_value(psd1, "TitleId");
    region = psd1_value(psd1, "Region");
    version = psd1_value(psd1, "Version");
    std::string leaf = psd1_value(psd1, "LibraryLeaf");
    std::string builds_file = psd1_value(psd1, "BuildsFile");
    if (title_id.empty() || leaf.empty() || builds_file.empty()) { error = "project.psd1 lacks TitleId, LibraryLeaf or BuildsFile"; return false; }

#ifdef _WIN32
    const char *local = SDL_getenv("LOCALAPPDATA");
    if (!local) { error = "LOCALAPPDATA is not set"; return false; }
    library = std::string(local) + "\\" + leaf;
#else
    // Nativ's per-user library on Linux and macOS (tools/nativ/README.md); Phase 2 reads it from the engine instead
    const char *home = SDL_getenv("HOME");
    if (!home) { error = "HOME is not set"; return false; }
    std::string tail = leaf;
    for (char &c : tail) if (c == '\\') c = '/';
#  ifdef __APPLE__
    library = std::string(home) + "/Library/Application Support/" + tail;
#  else
    const char *xdg = SDL_getenv("XDG_DATA_HOME");
    library = (xdg && *xdg ? std::string(xdg) : std::string(home) + "/.local/share") + "/" + tail;
#  endif
#endif

    if (!read_text(path(builds_file), text)) { error = "cannot read " + builds_file; return false; }
    builds.clear();
    for (size_t open = text.find('{', 1); open != std::string::npos; open = text.find('{', open + 1)) {
        size_t close = text.find('}', open);
        if (close == std::string::npos) break;
        std::string obj = text.substr(open, close - open + 1);
        BuildEntry e{json_string(obj, "name"), json_string(obj, "purpose"), json_string(obj, "status")};
        if (e.name.empty()) continue;
        if (e.status == "play" && play_build.empty()) play_build = e.name;
        builds.push_back(e);
    }
    if (play_build.empty()) { error = builds_file + " has no build with status \"play\""; return false; }
    return true;
}

bool Project::build_installed(const std::string &name) const {
    std::string d = build_dir(name) + kSep;
    if (!file_exists(d + "game_host.exe")) return false;
    int count = 0;   // build.ps1 publishes *.exe, *.img and *.dll; an .img name is not fixed
    char **imgs = SDL_GlobDirectory(d.c_str(), "*.img", 0, &count);
    SDL_free(imgs);
    return count > 0;
}

bool Project::nativ_ready(std::string &missing) const {
    const std::string n = path(std::string("tools") + kSep + "nativ" + kSep);
    const std::string checks[][2] = {
        {n + "pipeline" + kSep + "vitarecomp.py", "Project Nativ (tools\\nativ)"},
        {n + "toolchain" + kSep + "llvm-mingw", "the Nativ toolchain (tools\\nativ\\toolchain)"},
        {path("tools") + kSep + "nativ.lock", "tools\\nativ.lock"},
    };
    for (const auto &c : checks) {
        if (!file_exists(c[0]) && !dir_exists(c[0])) { missing = c[1]; return false; }
    }
#ifdef _WIN32
    // the same two places as Get-Python in tools\lib\common.ps1
    if (!file_exists(n + ".venv\\Scripts\\python.exe") && !file_exists(path(".venv\\Scripts\\python.exe"))) {
        missing = "the Python venv (tools\\nativ\\.venv)";
        return false;
    }
#endif
    missing.clear();
    return true;
}

std::string Project::save_dir() const {
    std::string s(1, kSep);
    return library + s + "decrypted" + s + title_id + s + "recomp" + s + "fs" + s + "savedata0";
}

std::string Project::game_settings() const {
    std::string s(1, kSep);
    return library + s + "decrypted" + s + title_id + s + "recomp" + s + "settings.ini";
}

// where the runtime looks for it (tools/nativ/runtime/core/main.c): SDL_GetPrefPath("ProjectNativ", "Nativ"), Roaming on Windows
std::string nativ_shared_settings() {
#ifdef _WIN32
    const char *roaming = SDL_getenv("APPDATA");
    return roaming && *roaming ? std::string(roaming) + "\\ProjectNativ\\Nativ\\settings.ini" : "";
#else
    char *pref = SDL_GetPrefPath("ProjectNativ", "Nativ");
    if (!pref) return "";
    const std::string f = std::string(pref) + "settings.ini";
    SDL_free(pref);
    return f;
#endif
}

// the launcher's own folder in the user's data: Local, not Roaming (SDL_GetPrefPath's place), because it holds this machine's paths and
// pads. Everything the launcher keeps for the player is under it, and this is the one place that names it.
static std::string data_dir() {
#ifdef _WIN32
    const char *local = SDL_getenv("LOCALAPPDATA");
    if (!local || !*local) return "";
    const std::string dir = std::string(local) + "\\ChronoVan\\Launcher";
    if (!SDL_CreateDirectory(dir.c_str())) return "";
    return dir + kSep;
#else
    char *pref = SDL_GetPrefPath("ChronoVan", "Launcher");
    if (!pref) return "";
    const std::string dir = pref;
    SDL_free(pref);
    return dir;
#endif
}

std::string user_data_dir() { return data_dir(); }

static std::string settings_file() {
    const std::string d = data_dir();
    return d.empty() ? "" : d + "launcher.ini";
}

std::string input_dir() {
    const std::string d = data_dir();
    if (d.empty()) return "";
    const std::string dir = d + "input";
    if (!SDL_CreateDirectory(dir.c_str())) return "";
    return dir + kSep;
}

bool Settings::load() {
    std::string text;
    std::string f = settings_file();
    if (f.empty() || !read_text(f, text)) return false;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        if (key == "pkg") pkg = value;
        else if (key == "rif") rif = value;
        else if (key == "pup") pup = value;
        else if (key == "animations") animations = value != "0";
        else if (key == "minimize_on_play") minimize_on_play = value != "0";
        else if (key == "vsync") vsync = value != "0";
        else if (key == "check_updates") check_updates = value != "0";
        else if (key == "latest_tag") latest_tag = value;
        else if (key == "last_check") last_check = std::strtoll(value.c_str(), nullptr, 10);
    }
    return true;
}

bool Settings::save() const {
    std::string f = settings_file();
    if (f.empty()) return false;
    std::string text = "pkg=" + pkg + "\nrif=" + rif + "\npup=" + pup + "\nanimations=" + (animations ? "1" : "0") +
                       "\nminimize_on_play=" + (minimize_on_play ? "1" : "0") + "\nvsync=" + (vsync ? "1" : "0") + "\ncheck_updates=" + (check_updates ? "1" : "0") +
                       "\nlatest_tag=" + latest_tag + "\nlast_check=" + std::to_string(last_check) + "\n";
    return SDL_SaveFile(f.c_str(), text.data(), text.size());
}
