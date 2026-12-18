// project.h - what the launcher reads from the ChronoVan checkout, and the player's own settings.
#pragma once
#include <string>

#ifdef _WIN32
constexpr char kSep = '\\';
#else
constexpr char kSep = '/';
#endif

bool file_exists(const std::string &path);
bool dir_exists(const std::string &path);
std::string file_url(const std::string &path);   // file:///... for SDL_OpenURL

struct Project {
    std::string root;         // the folder holding .chronovan, with a trailing separator
    std::string title_id;     // project.psd1 TitleId
    std::string library;      // the per-user Nativ library (project.psd1 LibraryLeaf)
    std::string play_build;   // builds.json: the build whose status is "play"
    std::string error;        // why load() failed; empty when it worked

    bool load();
    std::string path(const std::string &rel) const { return root + rel; }
    std::string build_dir() const { return path("out" + std::string(1, kSep) + play_build); }
    bool build_installed() const;                 // out\<play build>\game_host.exe and an .img are there
    bool nativ_ready(std::string &missing) const; // what build.ps1 needs in tools\nativ; missing names the first gap
    std::string save_dir() const;                 // <library>\decrypted\<title>\recomp\fs\savedata0
};

// PKG, RIF and PUP paths, kept in the user's data folder (never in the checkout).
struct Settings {
    std::string pkg, rif, pup;
    bool load();
    bool save() const;
};
