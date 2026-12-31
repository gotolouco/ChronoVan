// project.h - what the launcher reads from the ChronoVan checkout, and the player's own settings.
#pragma once
#include <string>
#include <vector>

#ifdef _WIN32
constexpr char kSep = '\\';
#else
constexpr char kSep = '/';
#endif

bool file_exists(const std::string &path);
bool dir_exists(const std::string &path);
std::string file_url(const std::string &path);   // file:///... for SDL_OpenURL
double free_gb(const std::string &dir);           // free space on the drive holding dir (an existing folder); -1: unknown
std::string user_data_dir();                      // the launcher's folder in the user's data, with a trailing separator; "": none
bool read_text(const std::string &path, std::string &out);
// true when out\<build>.inputs (the patches and pack tools\build.ps1 built from) is missing or differs from the files under root
bool build_outdated(const std::string &root, const std::string &build);
int build_outdated_selftest(std::string &report);   // writes under the current folder; returns the number of failures
std::string json_string(const std::string &obj, const std::string &key);   // the first "key": "value" in obj, "" when none
// the languages the game runs in: the pack's LANGUAGES (overrides\<title>\pack.toml), Nativ's names, in its order
std::vector<std::string> pack_languages(const std::string &pack_text);
const char *language_label(const std::string &name);   // its name in itself, UTF-8; nullptr: not one the launcher knows
// the offered language for a system that prefers these codes ("pt", "en"), best first; the first one offered when none fits
std::string match_language(const std::vector<std::string> &offered, const std::vector<std::string> &codes);
std::vector<std::string> system_languages();           // the codes the player's system prefers
int language_selftest(std::string &report);            // returns the number of failures
std::string input_dir();                          // the keyboard and controller profiles (docs/INPUT_MAP.md), with a trailing separator; "": no user data folder
std::string nativ_shared_settings();              // the settings.ini every Nativ game reads; "": no user data folder

struct BuildEntry {
    std::string name, purpose, status;   // one entry of builds.json
};

struct Project {
    std::string root;               // the folder holding .chronovan, with a trailing separator
    std::string title_id;           // project.psd1 TitleId
    std::string region, version;    // project.psd1 Region, Version
    std::string library;            // the per-user Nativ library (project.psd1 LibraryLeaf)
    std::string play_build;         // builds.json: the build whose status is "play"
    std::vector<BuildEntry> builds; // builds.json, in file order
    std::string error;              // why load() failed; empty when it worked

    bool load();
    std::string path(const std::string &rel) const { return root + rel; }
    std::string build_dir(const std::string &name) const { return path("out" + std::string(1, kSep) + name); }
    bool build_installed(const std::string &name) const;   // out\<name>\game_host.exe and an .img are there
    bool nativ_ready(std::string &missing) const;          // what build.ps1 needs in tools\nativ; missing names the first gap
    std::string save_dir() const;                          // <library>\decrypted\<title>\recomp\fs\savedata0
    std::string game_settings() const;                     // <library>\decrypted\<title>\recomp\settings.ini: wins over the shared one
};

// The player's choices, kept in the user's data folder (never in the checkout).
struct Settings {
    std::string pkg, rif, pup;      // the three input files
    bool animations = true;         // launcher animations (off: everything static)
    bool minimize_on_play = true;   // minimise the launcher while the game runs
    bool vsync = false;             // keep vsync above 60 FPS too, where the game would drop it (patches/frame_rates)
    bool check_updates = true;      // look for a newer release, at most every 6 hours
    std::string latest_tag;         // the last answer to that look
    long long last_check = 0;       // when it was asked, seconds since 1970
    bool load();
    bool save() const;
};
