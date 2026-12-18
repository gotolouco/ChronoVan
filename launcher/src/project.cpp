// project.cpp - see project.h. Reads project.psd1 and builds.json with small string scans: both files are literals only
// (AUDIT rule for project.psd1), so no PowerShell or JSON library is needed.
#include "project.h"

#include <SDL3/SDL.h>

#include <cctype>

bool file_exists(const std::string &path) {
    SDL_PathInfo info;
    return SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_FILE;
}

bool dir_exists(const std::string &path) {
    SDL_PathInfo info;
    return SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_DIRECTORY;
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

static bool read_text(const std::string &path, std::string &out) {
    size_t size = 0;
    void *data = SDL_LoadFile(path.c_str(), &size);
    if (!data) return false;
    out.assign(static_cast<const char *>(data), size);
    SDL_free(data);
    return true;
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
static std::string json_string(const std::string &obj, const std::string &key) {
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

    std::string psd1, builds;
    if (!read_text(path("project.psd1"), psd1)) { error = "cannot read project.psd1"; return false; }
    title_id = psd1_value(psd1, "TitleId");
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

    if (!read_text(path(builds_file), builds)) { error = "cannot read " + builds_file; return false; }
    for (size_t open = builds.find('{', 1); open != std::string::npos; open = builds.find('{', open + 1)) {
        size_t close = builds.find('}', open);
        if (close == std::string::npos) break;
        std::string obj = builds.substr(open, close - open + 1);
        if (json_string(obj, "status") == "play") { play_build = json_string(obj, "name"); break; }
    }
    if (play_build.empty()) { error = builds_file + " has no build with status \"play\""; return false; }
    return true;
}

bool Project::build_installed() const {
    std::string d = build_dir() + kSep;
    if (!file_exists(d + "game_host.exe")) return false;
    int count = 0;   // build.ps1 publishes *.exe, *.img and *.dll; an .img name is not fixed
    char **imgs = SDL_GlobDirectory(d.c_str(), "*.img", 0, &count);
    SDL_free(imgs);
    return count > 0;
}

bool Project::nativ_ready(std::string &missing) const {
    const std::string n = path(std::string("tools") + kSep + "nativ" + kSep);
    const std::string checks[][2] = {
        {n + "pipeline" + kSep + "vitarecomp.py", "Project Nativ in tools\\nativ (docs/BUILDING.md section 3)"},
        {n + "toolchain" + kSep + "llvm-mingw", "the Nativ toolchain in tools\\nativ\\toolchain"},
        {path("tools") + kSep + "nativ.lock", "tools\\nativ.lock"},
    };
    for (const auto &c : checks) {
        if (!file_exists(c[0]) && !dir_exists(c[0])) { missing = c[1]; return false; }
    }
#ifdef _WIN32
    // the same two places as Get-Python in tools\lib\common.ps1
    if (!file_exists(n + ".venv\\Scripts\\python.exe") && !file_exists(path(".venv\\Scripts\\python.exe"))) {
        missing = "Python 3.12 venv in tools\\nativ\\.venv (docs/BUILDING.md section 3)";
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

static std::string settings_file() {
    char *pref = SDL_GetPrefPath("ChronoVan", "Launcher");
    if (!pref) return "";
    std::string f = std::string(pref) + "launcher.ini";
    SDL_free(pref);
    return f;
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
    }
    return true;
}

bool Settings::save() const {
    std::string f = settings_file();
    if (f.empty()) return false;
    std::string text = "pkg=" + pkg + "\nrif=" + rif + "\npup=" + pup + "\n";
    return SDL_SaveFile(f.c_str(), text.data(), text.size());
}
