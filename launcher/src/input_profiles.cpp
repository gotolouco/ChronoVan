// input_profiles.cpp - see input_profiles.h and docs/INPUT_MAP.md.
// One Profile per file in the input folder: keyboard.ini, default.ini and <guid>.ini. Files are written 300 ms after the last change,
// by writing <file>.tmp and renaming it over <file>, so the game never reads half a file. A file that cannot be read is moved to
// <file>.bad, the preset takes its place and one line says so in the log.
#include "input_profiles.h"

#include "engine.h"
#include "project.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>

namespace input {
namespace {

// ---------------------------------------------------------------------------------------------------------------------
// the guest surface: what the game sees, in the order the file keeps it (the game's own table is padbind.h / kb_binds in window.c).
// Labels follow the game's own control tables (Sly: Jump = Cross, Interact = Circle, Swing = Square, Special attack = Triangle (hold),
// Run / paraglide = R (hold), Smoke bomb and costume = L; Start pauses, Select shows the map).
const Action kPadActions[kActions] = {
    {"cross", "Cross: jump, confirm", Role::Guest},        {"circle", "Circle: interact, cancel", Role::Guest},
    {"square", "Square: swing the cane", Role::Guest},     {"triangle", "Triangle: special attack (hold)", Role::Guest},
    {"l", "L: smoke bomb, costume", Role::Guest},          {"r", "R: run, paraglide (hold)", Role::Guest},
    {"start", "Start: pause (fixed)", Role::Host},         {"select", "Select: map and status (fixed)", Role::Host},
    {"up", "D-pad up", Role::Guest},                       {"down", "D-pad down", Role::Guest},
    {"left", "D-pad left", Role::Guest},                   {"right", "D-pad right", Role::Guest},
    {"l2", "Front touch cursor (follows L)", Role::Touch}, {"r2", "Rear touch cursor (follows R)", Role::Touch},
    {"l3", "Binocucom tap (fixed)", Role::Host},           {"r3", "Recentre the gyro (fixed)", Role::Host}};
const Action kKeyActions[kActions] = {
    {"move_up", "Move forward (left stick)", Role::Guest}, {"move_down", "Move back", Role::Guest},
    {"move_left", "Move left", Role::Guest},               {"move_right", "Move right", Role::Guest},
    {"cross", "Cross: jump, confirm", Role::Guest},        {"circle", "Circle: interact, cancel", Role::Guest},
    {"square", "Square: swing the cane", Role::Guest},     {"triangle", "Triangle: special attack (hold)", Role::Guest},
    {"l", "L: smoke bomb, costume", Role::Guest},          {"r", "R: run, paraglide (hold)", Role::Guest},
    {"start", "Start: pause (fixed)", Role::Host},         {"select", "Select: map and status (fixed)", Role::Host},
    {"up", "D-pad up", Role::Guest},                       {"down", "D-pad down", Role::Guest},
    {"left", "D-pad left", Role::Guest},                   {"right", "D-pad right", Role::Guest}};

// SDL's gamepad buttons are positional (south is the bottom face button on every brand), so every family shares one layout: the
// bottom button is Cross, the right one Circle. Only the printed label differs (A, B on Xbox; B, A on a Switch Pro). L and R are
// the bumpers, as on the PS3 (L1, R1) and the Vita (L, R); the triggers are the touch cursor's pair.
const char *const kPadPreset[kActions] = {"south", "east", "west", "north", "leftshoulder", "rightshoulder", "start", "back",
                                          "dpup", "dpdown", "dpleft", "dpright", "lefttrigger", "righttrigger", "leftstick", "rightstick"};
const char *const kKeyPreset[kActions] = {"W", "S", "A", "D", "Space", "C", "F", "E", "Q", "R", "Return", "Tab", "Up", "Down", "Left", "Right"};

// mousebind_<button> = <action id> (window.c mouse_button). The preset is what the game does without the lines: left R, right L.
const char *const kMouseKey[kMouseButtons] = {"mousebind_left", "mousebind_right", "mousebind_middle", "mousebind_x1", "mousebind_x2"};
const char *const kMouseLabel[kMouseButtons] = {"Left button", "Right button", "Middle button", "Side button 1", "Side button 2"};
const char *const kMousePreset[kMouseButtons] = {"r", "l", "none", "none", "none"};

// The F10 menu's "L and R buttons" (shoulder_buttons) and these four actions are one choice. Until the player binds one of the
// four here, F10 decides: the lines are left out of the profile and the game takes its own default for them (padbind.h). From the
// first binding on the launcher owns all four ("shoulders = custom"). With F10 never touched, the launcher's preset is written.
const int kShoulder[4] = {4, 5, 12, 13};   // l, r, l2, r2
const char *const kShoulderTriggers[4] = {"lefttrigger", "righttrigger", "leftshoulder", "rightshoulder"};   // padbind.h, not swapped
enum { F10_UNSET = -1, F10_TRIGGERS = 0, F10_BUMPERS = 1 };
int shoulder_slot(int action) { for (int i = 0; i < 4; ++i) if (kShoulder[i] == action) return i; return -1; }

struct ButtonName { SDL_GamepadButton button; const char *name; };
const ButtonName kButtons[] = {
    {SDL_GAMEPAD_BUTTON_SOUTH, "south"},          {SDL_GAMEPAD_BUTTON_EAST, "east"},           {SDL_GAMEPAD_BUTTON_WEST, "west"},
    {SDL_GAMEPAD_BUTTON_NORTH, "north"},          {SDL_GAMEPAD_BUTTON_BACK, "back"},           {SDL_GAMEPAD_BUTTON_START, "start"},
    {SDL_GAMEPAD_BUTTON_LEFT_STICK, "leftstick"}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, "rightstick"},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, "leftshoulder"}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, "rightshoulder"},
    {SDL_GAMEPAD_BUTTON_DPAD_UP, "dpup"},         {SDL_GAMEPAD_BUTTON_DPAD_DOWN, "dpdown"},    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, "dpleft"},
    {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, "dpright"},   {SDL_GAMEPAD_BUTTON_MISC1, "misc1"},         {SDL_GAMEPAD_BUTTON_TOUCHPAD, "touchpad"}};

// the host's own keys (window.c im_host_key): no action may take them. Esc closes the game's menu and cancels a capture here.
struct Reserved { SDL_Scancode sc; const char *why; };
const Reserved kReserved[] = {
    {SDL_SCANCODE_F1, "F1 shows the game's on-screen stats."},     {SDL_SCANCODE_F2, "F2 changes the game's resolution."},
    {SDL_SCANCODE_F3, "F3 is the game's quick tap on the Binocucom."}, {SDL_SCANCODE_F5, "F5 marks the log for a bug report."},
    {SDL_SCANCODE_F7, "F7 turns the rear camera's lamp on and off."}, {SDL_SCANCODE_F10, "F10 opens the game's menu."},
    {SDL_SCANCODE_F12, "F12 saves a picture of the frame."}};

// Keys the game also acts on by itself (window.c): refused for a new binding only. A file that already names one still reads, so this
// is not part of kReserved.
const Reserved kRefused[] = {
    {SDL_SCANCODE_F4, "F4 turns the game's anti-aliasing (FSR) on and off."},
    {SDL_SCANCODE_F8, "F8 switches how the mouse aims in the game."},
    {SDL_SCANCODE_LALT, "Alt frees the mouse cursor while the game runs."},
    {SDL_SCANCODE_RALT, "Alt frees the mouse cursor while the game runs."}};

// DualShock 3 on Windows: SDL's own database line for the DirectInput PS3 pad, written out so the game gets it too
// (SDL_GAMECONTROLLERCONFIG_FILE). Taken from the SDL3.dll that Project Nativ ships. platform: is required: SDL skips a line of a
// mapping file without it (SDL_AddGamepadMapping takes one, so the launcher itself did not notice).
const char *const kPs3Mapping =
    "030000004c0500006802000000000000,PS3 Controller,a:b2,b:b1,back:b9,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,"
    "leftshoulder:b6,leftstick:b10,lefttrigger:a3~,leftx:a0,lefty:a1,rightshoulder:b7,rightstick:b11,righttrigger:a4~,rightx:a2,"
    "righty:a5,start:b8,x:b3,y:b0,platform:Windows,";

const char *const kFamilyKey[] = {"xbox", "ps4", "ps3", "switch", "generic"};
const Sint16 kStickThreshold = 20000;

struct Profile {
    Kind kind = Kind::Pad;
    std::string id, name;
    Family family = Family::Generic;
    std::string v[kActions];
    std::string mouse[kMouseButtons];   // the keyboard's only
    std::string kept;        // the lines the launcher does not know, comments too: written back as they were, at the end
    bool exists = false;     // a file is on disk
    bool dirty = false;
    bool failed = false;     // the last write failed (said once)
    bool custom = false;     // the player bound L, R, L2 or R2 here: the F10 setting no longer decides them
    Uint64 dirty_at = 0;
};

struct Pad { SDL_JoystickID id; SDL_Gamepad *gp; std::string guid; };

struct Capture { bool active = false; std::string id; int action = -1; };
struct Wizard { bool active = false; std::string id; int step = 0; Profile backup; bool had_file = false; std::string text; std::vector<std::string> given; };
struct Pending { std::string id; int action = -1, other = -1; std::string val; };

void (*g_log)(const std::string &) = nullptr;
std::string g_dir;
std::map<std::string, Profile> g_profiles;
std::vector<Pad> g_pads;
Capture g_cap;
Wizard g_wiz;
Conflict g_conflict;
Pending g_pending;
std::string g_notice;
std::string g_prev_map, g_prev_cfg;
// triggers being pulled (pad, axis): one pull is one press, however many axis events it sends
std::set<std::pair<SDL_JoystickID, int>> g_pulled;
std::string g_game_ini, g_shared_ini;
const char *const kOptions[] = {"input_mode", "mouse_look", "raw_look", "mouse_sens", "mouse_invert", "shoulder_buttons",
                                "frame_rate", "game_language", "prompt_style"};
std::map<std::string, std::string> g_options;   // what the two files said at the last read
bool (*g_game_open)() = nullptr;
std::vector<std::string> g_backups;
int g_f10 = F10_UNSET;
Uint64 g_f10_next = 0;
bool g_prev_saved = false;

void say(const std::string &line) { if (g_log) g_log(line); }

const Action *acts(Kind k) { return k == Kind::Keyboard ? kKeyActions : kPadActions; }
const char *const *preset_of(Kind k) { return k == Kind::Keyboard ? kKeyPreset : kPadPreset; }
std::string file_of(const std::string &id) { return (id == "keyboard" ? "keyboard" : id) + ".ini"; }
std::string key_prefix(Kind k) { return k == Kind::Keyboard ? "kbscan_" : "padbind_"; }

Family family_of(SDL_GamepadType t) {
    switch (t) {
    case SDL_GAMEPAD_TYPE_XBOX360: case SDL_GAMEPAD_TYPE_XBOXONE: return Family::Xbox;
    case SDL_GAMEPAD_TYPE_PS3: return Family::PlayStation3;
    case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return Family::PlayStation4;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: return Family::SwitchPro;
    default: return Family::Generic;
    }
}
SDL_GamepadType type_of(Family f) {
    switch (f) {
    case Family::Xbox: return SDL_GAMEPAD_TYPE_XBOXONE;
    case Family::PlayStation3: return SDL_GAMEPAD_TYPE_PS3;
    case Family::PlayStation4: return SDL_GAMEPAD_TYPE_PS4;
    case Family::SwitchPro: return SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO;
    default: return SDL_GAMEPAD_TYPE_STANDARD;
    }
}

bool valid_pad_value(const std::string &s) {
    if (s == "none" || s == "lefttrigger" || s == "righttrigger") return true;
    for (const ButtonName &b : kButtons) if (s == b.name) return true;
    return false;
}
const Reserved *reserved_key(SDL_Scancode sc) {
    for (const Reserved &r : kReserved) if (r.sc == sc) return &r;
    return nullptr;
}
// why a new binding on this key is refused; nullptr: it is not
const Reserved *refused_key(SDL_Scancode sc) {
    if (const Reserved *r = reserved_key(sc)) return r;
    for (const Reserved &r : kRefused) if (r.sc == sc) return &r;
    return nullptr;
}
// a key name the game can read back: the name of a scancode, not a host key
bool valid_key_value(const std::string &s) {
    if (s == "none") return true;
    const SDL_Scancode sc = SDL_GetScancodeFromName(s.c_str());
    return sc != SDL_SCANCODE_UNKNOWN && !reserved_key(sc) && sc != SDL_SCANCODE_ESCAPE;
}

std::string trim(const std::string &s) {
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

bool valid_mouse_value(const std::string &s) {
    if (s == "none") return true;
    for (const Action &a : kKeyActions) if (mouse_can(a) && s == a.id) return true;
    return false;
}

// the value of key in a settings.ini text, the way the runtime reads it (settings.c): the last line wins
bool ini_value(const std::string &text, const char *key, std::string &out) {
    bool found = false;
    for (size_t pos = 0; pos < text.size();) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = trim(text.substr(pos, end - pos));
        pos = end + 1;
        const size_t eq = line.find('=');
        if (line.empty() || line[0] == '#' || line[0] == ';' || eq == std::string::npos) continue;
        if (trim(line.substr(0, eq)) == key) { out = trim(line.substr(eq + 1)); found = true; }
    }
    return found;
}
// the game's own file wins over the shared one; neither names it: F10 was never touched
int f10_of(const std::string &game, const std::string &shared) {
    std::string v;
    if (!ini_value(game, "shoulder_buttons", v) && !ini_value(shared, "shoulder_buttons", v)) return F10_UNSET;
    return v == "bumpers" ? F10_BUMPERS : F10_TRIGGERS;
}
int read_f10() {
    std::string game, shared;   // a file that is not there leaves its text empty
    read_text(g_game_ini, game);
    read_text(g_shared_ini, shared);
    return f10_of(game, shared);
}

// text with key set to value: only the value of the last line that names the key changes (the one the game reads); a key
// that is not there is added at the end, with the file's own line ending
std::string ini_set(const std::string &text, const char *key, const std::string &value) {
    size_t at = std::string::npos, len = 0;
    for (size_t pos = 0; pos < text.size();) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(pos, end - pos), bare = trim(line);
        const size_t eq = line.find('=');
        if (eq != std::string::npos && !bare.empty() && bare[0] != '#' && bare[0] != ';' && trim(line.substr(0, eq)) == key) {
            size_t from = eq + 1, to = line.size();
            while (from < to && (line[from] == ' ' || line[from] == '\t')) ++from;
            while (to > from && (line[to - 1] == '\r' || line[to - 1] == ' ' || line[to - 1] == '\t')) --to;
            at = pos + from;
            len = to - from;
        }
        pos = end + 1;
    }
    if (at != std::string::npos) return std::string(text).replace(at, len, value);
    const std::string eol = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::string out = text;
    if (!out.empty() && out.back() != '\n') out += eol;
    return out + key + " = " + value + eol;
}

// text without the lines that name key
std::string ini_drop(const std::string &text, const char *key) {
    std::string out;
    for (size_t pos = 0; pos < text.size();) {
        size_t end = text.find('\n', pos);
        end = end == std::string::npos ? text.size() : end + 1;
        const std::string line = text.substr(pos, end - pos), bare = trim(line);
        const size_t eq = bare.find('=');
        if (eq == std::string::npos || bare[0] == '#' || bare[0] == ';' || trim(bare.substr(0, eq)) != key) out += line;
        pos = end;
    }
    return out;
}

// this game's own choices: written to its own file, where the game's F10 menu keeps them, never to the one every game reads
bool own_option(const std::string &key) { return key == "frame_rate" || key == "game_language" || key == "prompt_style"; }

bool valid_option(const std::string &key, const std::string &v) {
    if (key == "frame_rate") {
        for (int fps : kFrameRates) if (v == std::to_string(fps)) return true;
        return false;
    }
    if (key == "game_language") return !v.empty() && v.size() < 32 && v.find_first_not_of("abcdefghijklmnopqrstuvwxyz_") == std::string::npos;
    if (key == "input_mode") return v == "auto" || v == "pad" || v == "kbm";
    if (key == "prompt_style") return v == "auto" || v == "pad" || v == "keyboard";
    if (key == "mouse_look" || key == "raw_look" || key == "mouse_invert") return v == "0" || v == "1";
    if (key == "shoulder_buttons") return v == "triggers" || v == "bumpers";
    if (key != "mouse_sens" || v.empty()) return false;
    char *end = nullptr;
    const double d = std::strtod(v.c_str(), &end);
    return !*end && d >= 0.1 && d <= 5.0;
}

// 1: read; 0: there is no such file; -1: it is there but cannot be read (writing over it would lose what is in it)
int load_file(const std::string &path, std::string &out) {
    out.clear();
    size_t n = 0;
    if (void *data = SDL_LoadFile(path.c_str(), &n)) {
        out.assign(static_cast<const char *>(data), n);
        SDL_free(data);
        return 1;
    }
    return SDL_GetPathInfo(path.c_str(), nullptr) ? -1 : 0;
}

bool replace_file(const std::string &path, const std::string &text) {
    const std::string tmp = path + ".launcher.tmp";
    if (SDL_SaveFile(tmp.c_str(), text.data(), text.size()) && SDL_RenamePath(tmp.c_str(), path.c_str())) return true;
    const std::string error = SDL_GetError();
    SDL_RemovePath(tmp.c_str());
    SDL_SetError("%s", error.c_str());
    return false;
}

bool is_file(const std::string &path) {
    SDL_PathInfo info;
    return SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_FILE;
}

void load_options() {
    std::string game, shared;
    read_text(g_game_ini, game);
    read_text(g_shared_ini, shared);
    g_options.clear();
    for (const char *key : kOptions) {
        std::string v;
        if (ini_value(game, key, v) || ini_value(shared, key, v)) g_options[key] = v;
    }
    g_backups.clear();
    for (const std::string &file : {g_shared_ini, g_game_ini})
        if (is_file(file + ".bak")) g_backups.push_back(file + ".bak");
}

// a profile the player has not taken over shows what the game will use
void follow(Profile &p) {
    if (p.kind == Kind::Keyboard || p.custom) return;
    for (int i = 0; i < 4; ++i) p.v[kShoulder[i]] = g_f10 == F10_TRIGGERS ? kShoulderTriggers[i] : kPadPreset[kShoulder[i]];
}

void to_preset(Profile &p) {
    for (int i = 0; i < kActions; ++i) p.v[i] = preset_of(p.kind)[i];
    for (int i = 0; i < kMouseButtons; ++i) p.mouse[i] = kMousePreset[i];
    p.custom = false;
}

// ---------------------------------------------------------------------------------------------------------------------
// the file format (docs/INPUT_MAP.md)

const char *const kOwnComments[] = {"# ChronoVan input profile, version 1", "# Written by the ChronoVan launcher; the game reads it through RECOMP_INPUT_MAP (docs/INPUT_MAP.md).",
                                    "# kbscan_<action> = <key>: the action is on the left of '=', the key on the right.",
                                    "# mousebind_<button> = <action or none>: the other way round, the mouse button is on the left."};

std::string serialize(const Profile &p) {
    std::string t = std::string(kOwnComments[0]) + "\n" + kOwnComments[1] + "\n";
    if (p.kind == Kind::Pad) t += "name = " + p.name + "\nfamily = " + kFamilyKey[(int)p.family] + "\n";
    if (p.custom) t += "shoulders = custom\n";
    if (p.kind == Kind::Keyboard) t += std::string(kOwnComments[2]) + "\n";
    for (int i = 0; i < kActions; ++i) {
        if (p.kind != Kind::Keyboard && !p.custom && g_f10 != F10_UNSET && shoulder_slot(i) >= 0) continue;   // F10 decides
        t += key_prefix(p.kind) + acts(p.kind)[i].id + " = " + p.v[i] + "\n";
    }
    if (p.kind == Kind::Keyboard) {
        t += std::string(kOwnComments[3]) + "\n";
        for (int i = 0; i < kMouseButtons; ++i) t += std::string(kMouseKey[i]) + " = " + p.mouse[i] + "\n";
    }
    return t + p.kept;
}

// false: damaged, why says where. Actions the file does not name keep the preset. Unknown keys and comments go to p.kept. A line with a key or
// button that cannot be used costs only its own action, which takes the preset; why then says which.
bool parse(const std::string &text, Profile &p, std::string &why) {
    to_preset(p);
    p.kept.clear();
    why.clear();
    std::vector<int> dropped;
    int line_no = 0;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = trim(text.substr(pos, end - pos));
        pos = end + 1;
        ++line_no;
        if (line.empty()) continue;
        if (line[0] == '#' || line[0] == ';') {
            bool own = false;
            for (const char *c : kOwnComments) own = own || line == c;
            if (!own) p.kept += line + "\n";
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) { why = "line " + std::to_string(line_no) + " is not key = value"; return false; }
        const std::string key = trim(line.substr(0, eq)), val = trim(line.substr(eq + 1));
        if (key == "name") { if (p.kind == Kind::Pad) p.name = val; continue; }
        if (key == "shoulders") { p.custom = p.kind != Kind::Keyboard && val == "custom"; continue; }
        if (key == "family") {
            for (int f = 0; f < 5; ++f) if (val == kFamilyKey[f]) p.family = (Family)f;
            continue;
        }
        bool known = false;
        if (p.kind == Kind::Keyboard && key.compare(0, 10, "mousebind_") == 0) {
            for (int i = 0; i < kMouseButtons; ++i) {
                if (key != kMouseKey[i]) continue;
                std::string v = val;
                for (char &ch : v) ch = (char)SDL_tolower((unsigned char)ch);   // the game reads either case
                if (valid_mouse_value(v)) p.mouse[i] = v;
                else why += (why.empty() ? "" : "; ") + ("line " + std::to_string(line_no) + ": " + key + " = " + val + " is not a button action");
                known = true;
            }
            if (!known) p.kept += line + "\n";
            continue;
        }
        const std::string pre = key_prefix(p.kind);
        if (key.compare(0, pre.size(), pre) != 0) { p.kept += line + "\n"; continue; }
        for (int i = 0; i < kActions; ++i) {
            if (key.substr(pre.size()) != acts(p.kind)[i].id) continue;
            known = true;
            if (!(p.kind == Kind::Keyboard ? valid_key_value(val) : valid_pad_value(val))) {
                why += (why.empty() ? "" : "; ") + ("line " + std::to_string(line_no) + ": " + key + " = " + val + " is not a usable " +
                                                    (p.kind == Kind::Keyboard ? "key" : "button"));
                dropped.push_back(i);
                continue;
            }
            p.v[i] = val;
        }
        if (!known) p.kept += line + "\n";
    }
    // no mark, but L, R, L2 or R2 differ from the preset: a profile changed before the mark existed
    if (p.kind != Kind::Keyboard)
        for (int i : kShoulder) if (p.v[i] != kPadPreset[i]) p.custom = true;
    follow(p);
    for (int a : dropped)   // the preset may be on another action by now: then this one is left unbound
        for (int b = 0; b < kActions; ++b)
            if (b != a && p.v[a] != "none" && p.v[a] == p.v[b]) p.v[a] = "none";
    // an input given to two actions is damage too: the game would unbind one of them
    for (int a = 0; a < kActions; ++a)
        for (int b = 0; b < a; ++b)
            if (p.v[a] != "none" && p.v[a] == p.v[b]) { why = std::string(acts(p.kind)[a].id) + " and " + acts(p.kind)[b].id + " share " + p.v[a]; return false; }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// files

bool save_now(Profile &p) {
    if (g_dir.empty()) return false;
    const std::string path = g_dir + file_of(p.id), tmp = path + ".tmp", text = serialize(p);
    if (!SDL_SaveFile(tmp.c_str(), text.data(), text.size()) || !SDL_RenamePath(tmp.c_str(), path.c_str())) {
        if (!p.failed) say("input: could not write " + path + ": " + SDL_GetError());
        p.failed = true;
        p.dirty_at = SDL_GetTicks() + 2000;   // try again in a while, without repeating the log line
        return false;
    }
    p.failed = false;
    p.dirty = false;
    p.exists = true;
    return true;
}

void touch(Profile &p) {
    // a Generic pad has no file until the wizard has been through it (until then it uses the default profile), and the wizard
    // writes nothing before its last step
    if (g_wiz.active || (p.kind == Kind::Pad && p.family == Family::Generic && !p.exists)) return;
    p.dirty = true;
    p.dirty_at = SDL_GetTicks();
}

// load the file of a profile, or make it from the preset. Damaged: kept as <file>.bad, said once.
void load_or_create(Profile &p) {
    to_preset(p);
    follow(p);
    p.exists = false;
    if (g_dir.empty()) return;
    const std::string path = g_dir + file_of(p.id);
    size_t n = 0;
    void *data = SDL_LoadFile(path.c_str(), &n);
    if (!data) {
        if (p.kind != Kind::Pad || p.family != Family::Generic) { p.dirty = true; p.dirty_at = 0; }   // a new file, written at the next update
        return;
    }
    const std::string text(static_cast<const char *>(data), n);
    SDL_free(data);
    std::string why;
    const std::string name = p.name;
    if (parse(text, p, why)) {
        p.exists = true;
        if (p.name.empty()) p.name = name;
        if (!why.empty()) say("input: " + file_of(p.id) + ": " + why + ": the standard one is used for it");
        if (serialize(p) != text) { p.dirty = true; p.dirty_at = 0; }   // e.g. an older file that still names L and R under F10
        return;
    }
    to_preset(p);
    follow(p);
    p.kept.clear();
    p.name = name;
    SDL_RenamePath(path.c_str(), (path + ".bad").c_str());
    say("input: " + file_of(p.id) + " is damaged (" + why + "): the standard layout is used, the old file is kept as " + file_of(p.id) + ".bad");
    p.dirty = true;
    p.dirty_at = 0;
}

Profile &profile(const std::string &id, Kind kind) {
    auto it = g_profiles.find(id);
    if (it != g_profiles.end()) return it->second;
    Profile &p = g_profiles[id];
    p.kind = kind;
    p.id = id;
    p.name = id == "keyboard" ? "Keyboard" : id == "default" ? "Default (any other controller)" : "";
    load_or_create(p);
    return p;
}

Profile *by_id(const std::string &id) {
    auto it = g_profiles.find(id);
    return it == g_profiles.end() ? nullptr : &it->second;
}

bool pad_connected(const std::string &guid) {
    for (const Pad &p : g_pads) if (p.guid == guid) return true;
    return false;
}

bool is_guid_file(const std::string &f) {   // 32 hex digits and ".ini"
    if (f.size() != 36 || f.compare(32, 4, ".ini") != 0) return false;
    for (int i = 0; i < 32; ++i) if (!SDL_isxdigit((unsigned char)f[i])) return false;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// pads

void pad_added(SDL_JoystickID id) {
    for (const Pad &p : g_pads) if (p.id == id) return;
    SDL_Gamepad *gp = SDL_OpenGamepad(id);
    if (!gp) { say(std::string("input: could not open a controller: ") + SDL_GetError()); return; }
    char buf[40] = "";
    SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), buf, sizeof buf);
    Pad pad{id, gp, buf};
    g_pads.push_back(pad);
    const char *nm = SDL_GetGamepadName(gp);
    const std::string name = nm && *nm ? nm : "Controller";
    const Family fam = family_of(SDL_GetGamepadType(gp));
    Profile *pp = by_id(pad.guid);
    if (!pp) {
        pp = &g_profiles[pad.guid];
        pp->kind = Kind::Pad;
        pp->id = pad.guid;
        pp->name = name;
        pp->family = fam;
        load_or_create(*pp);
    } else {   // known from an earlier session: what SDL says now is what is shown
        pp->name = name;
        pp->family = fam;
        if (!pp->exists && fam != Family::Generic) { pp->dirty = true; pp->dirty_at = 0; }
    }
    say("input: controller connected: " + pp->name + " (" + family_name(pp->family) + ", " + pad.guid + ")" +
        (pp->family == Family::Generic && !pp->exists ? ": not set up, it uses the default profile" : ""));
}

void pad_removed(SDL_JoystickID id) {
    for (size_t i = 0; i < g_pads.size(); ++i) {
        if (g_pads[i].id != id) continue;
        const std::string guid = g_pads[i].guid;
        SDL_CloseGamepad(g_pads[i].gp);
        g_pads.erase(g_pads.begin() + i);
        g_pulled.erase({id, SDL_GAMEPAD_AXIS_LEFT_TRIGGER});
        g_pulled.erase({id, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER});
        const Profile *p = by_id(guid);
        say("input: controller removed: " + (p ? p->name : guid));
        if ((g_cap.active && g_cap.id == guid && !pad_connected(guid)) || (g_wiz.active && g_wiz.id == guid && !pad_connected(guid))) {
            cancel();
            g_notice = "The controller was unplugged.";
        }
        return;
    }
}

// the pad of an event belongs to the profile being edited? ("default" takes any pad)
bool from_target(SDL_JoystickID which, const std::string &id) {
    if (id == "default") return true;
    for (const Pad &p : g_pads) if (p.id == which) return p.guid == id;
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// binding


void finish_capture() { g_cap = Capture(); }

// put val on the action; a taken input asks first (swap or replace), a fixed one refuses
void bind(Profile &p, int a, const std::string &val) {
    const Action *as = acts(p.kind);
    if (p.v[a] == val) { g_notice.clear(); finish_capture(); return; }
    int other = -1;
    for (int b = 0; b < kActions; ++b) if (b != a && p.v[b] == val && val != "none") { other = b; break; }
    if (other >= 0) {
        if (as[other].role == Role::Host) {
            g_notice = std::string("That input is ") + as[other].label + "; choose another.";
            return;   // the capture stays open
        }
        // the wizard takes an input off the standard layout and says so; one the player already gave it is asked about
        if (g_wiz.active && std::find(g_wiz.given.begin(), g_wiz.given.end(), val) == g_wiz.given.end()) {
            p.v[other] = "none";
            g_notice = std::string(as[other].label) + " was on that input and is now unbound.";
        } else {
            g_pending = {p.id, a, other, val};
            g_conflict.active = true;
            g_conflict.other_label = as[other].label;
            g_conflict.text = std::string("That input is already ") + as[other].label + ".";
            return;
        }
    } else {
        g_notice.clear();
    }
    if (p.kind != Kind::Keyboard && (shoulder_slot(a) >= 0 || (other >= 0 && shoulder_slot(other) >= 0))) p.custom = true;
    p.v[a] = val;
    touch(p);
    if (!g_wiz.active) finish_capture();
}

const char *const kWizardSteps[] = {"Press the button for Cross: jump and confirm.", "Press the button for Circle: interact and cancel.",
                                    "Press the button for L.", "Press the button for R.", "Move the left stick all the way round.",
                                    "Move the right stick all the way round."};
const int kWizardAction[] = {0, 1, 4, 5};   // cross, circle, l, r

void wizard_say() { g_wiz.text = kWizardSteps[g_wiz.step]; }

void wizard_next() {
    ++g_wiz.step;
    if (g_wiz.step < 6) { wizard_say(); return; }
    Profile *p = by_id(g_wiz.id);
    if (p) { p->custom = true; p->exists = true; p->dirty = true; p->dirty_at = SDL_GetTicks(); }   // L and R were asked for
    say("input: " + (p ? p->name : g_wiz.id) + " is set up");
    g_wiz = Wizard();
    g_cap = Capture();
    g_notice = "Done. This controller has its own profile now.";
}

bool pad_value_of_event(const SDL_Event &e, std::string &val) {
    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        if (e.gbutton.button == SDL_GAMEPAD_BUTTON_GUIDE) { g_notice = "Guide opens the game's menu and cannot be bound."; return false; }
        for (const ButtonName &b : kButtons) if (b.button == e.gbutton.button) { val = b.name; return true; }
        g_notice = "The game cannot use that button.";
        return false;
    }
    if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e.gaxis.value > kStickThreshold) {
        if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) { val = "lefttrigger"; return true; }
        if (e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) { val = "righttrigger"; return true; }
    }
    return false;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------

const char *family_name(Family f) {
    switch (f) {
    case Family::Xbox: return "Xbox";
    case Family::PlayStation4: return "PlayStation 4 / 5";
    case Family::PlayStation3: return "PlayStation 3";
    case Family::SwitchPro: return "Switch Pro";
    default: return "Generic";
    }
}
const Action *actions(Kind kind) { return acts(kind); }
bool available() { return !g_dir.empty(); }
std::string folder() { return g_dir; }

void set_settings_files(const std::string &game, const std::string &shared) { g_game_ini = game; g_shared_ini = shared; }

static void refresh_f10() {
    load_options();
    const int now = read_f10();
    if (now == g_f10) return;
    g_f10 = now;
    for (auto &kv : g_profiles) {
        Profile &p = kv.second;
        if (p.kind == Kind::Keyboard || p.custom) continue;
        follow(p);
        if (p.exists) touch(p);
    }
}

void set_game_probe(bool (*open)()) { g_game_open = open; }

const std::vector<std::string> &backups() { return g_backups; }
void reload_settings() { g_f10_next = 0; }

std::string option(const char *key) {
    const auto it = g_options.find(key);
    return it == g_options.end() ? std::string() : it->second;
}

// sets one option, or with no value takes these options out of both files: the game's standard one applies again
static bool write_options(const std::vector<const char *> &keys, const std::string *value, std::string &why) {
    why.clear();
    if (g_game_open && g_game_open()) {
        g_f10_next = 0;   // and show what the files hold now
        why = "The game just started, so nothing was changed.";
        return false;
    }
    if (g_shared_ini.empty()) { why = "No settings folder was found."; return false; }
    std::string game, shared, old;
    const int has_game = load_file(g_game_ini, game), has_shared = load_file(g_shared_ini, shared);
    if (has_game < 0 || has_shared < 0) {
        why = (has_game < 0 ? g_game_ini : g_shared_ini) + " cannot be read, so nothing was changed.";
        return false;
    }
    const bool wide_game = game.find('\0') != std::string::npos;
    if (wide_game || shared.find('\0') != std::string::npos) {   // the game cannot read it, and ASCII added to it would break it
        why = (wide_game ? g_game_ini : g_shared_ini) + " is UTF-16: convert it to UTF-8 or ANSI. Nothing was changed.";
        return false;
    }
    // A key is changed in every file that already names it (the game's own wins) and is never added to a second file; one that
    // neither names goes to the shared file, or to the game's when it is an own_option. Nothing is copied from one file to the other.
    std::vector<std::pair<std::string, std::string>> writes;
    if (value) {
        const char *key = keys[0];
        const bool in_game = ini_value(game, key, old), in_shared = ini_value(shared, key, old), own_key = own_option(key);
        if (in_shared || (!in_game && !own_key)) writes.push_back({g_shared_ini, ini_set(shared, key, *value)});
        if (in_game || own_key) writes.push_back({g_game_ini, ini_set(game, key, *value)});
    } else {
        std::string s = shared, g = game;
        for (const char *key : keys) { s = ini_drop(s, key); g = ini_drop(g, key); }
        if (s != shared) writes.push_back({g_shared_ini, s});
        if (g != game) writes.push_back({g_game_ini, g});
    }
    if (value && !has_shared) SDL_CreateDirectory(g_shared_ini.substr(0, g_shared_ini.find_last_of("/\\")).c_str());
    // before the first change to a file that was there, a copy of it: never written over, and without it no change
    for (const auto &w : writes) {
        const bool own = w.first == g_game_ini;
        if (!(own ? has_game : has_shared) || is_file(w.first + ".bak")) continue;
        if (!replace_file(w.first + ".bak", own ? game : shared)) {
            why = "Could not back up " + w.first + " (" + SDL_GetError() + "), so nothing was changed.";
            return false;
        }
    }
    bool ok = true;
    for (const auto &w : writes)
        if (ok && !replace_file(w.first, w.second)) { why = "Could not write " + w.first + ": " + SDL_GetError(); ok = false; }
    refresh_f10();
    return ok;
}

bool set_option(const char *key, const std::string &value, std::string &why) {
    if (!valid_option(key, value)) { why = std::string(key) + " = " + value + " is not one of the launcher's settings"; return false; }
    return write_options({key}, &value, why);
}

void init(void (*log)(const std::string &line)) {
    g_log = log;
    load_options();
    g_f10 = read_f10();
    g_dir = input_dir();
    if (g_dir.empty()) say("input: no user data folder: controller and keyboard settings cannot be saved");
    else {
        const std::string map = g_dir + "ps3_mapping.txt", text = std::string("# SDL gamepad mapping for the DualShock 3 (written by the ChronoVan launcher)\n") + kPs3Mapping + "\n";
        size_t n = 0;
        void *old = SDL_LoadFile(map.c_str(), &n);
        const bool same = old && std::string(static_cast<const char *>(old), n) == text;
        SDL_free(old);
        if (!same && !SDL_SaveFile(map.c_str(), text.data(), text.size())) say("input: could not write " + map + ": " + SDL_GetError());
    }
    if (SDL_AddGamepadMapping(kPs3Mapping) < 0) say(std::string("input: the DualShock 3 mapping was refused: ") + SDL_GetError());
    profile("keyboard", Kind::Keyboard);
    profile("default", Kind::Default);
    if (!g_dir.empty()) {   // pads known from earlier sessions
        int n = 0;
        char **names = SDL_GlobDirectory(g_dir.c_str(), "*.ini", 0, &n);
        for (int i = 0; names && i < n; ++i) {
            const std::string f = names[i];
            if (!is_guid_file(f)) continue;
            Profile &p = profile(f.substr(0, 32), Kind::Pad);
            if (p.name.empty()) p.name = "Controller " + p.id.substr(0, 8);
        }
        SDL_free(names);
    }
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; ++i) pad_added(ids[i]);
    SDL_free(ids);
}

void shutdown() {
    for (auto &kv : g_profiles) if (kv.second.dirty) save_now(kv.second);
    for (Pad &p : g_pads) SDL_CloseGamepad(p.gp);
    g_pads.clear();
}

void update() {
    const Uint64 now = SDL_GetTicks();
    if (now >= g_f10_next && !capturing()) { g_f10_next = now + 1000; refresh_f10(); }
    for (auto &kv : g_profiles) {
        Profile &p = kv.second;
        if (p.dirty && now >= p.dirty_at + 300) save_now(p);
    }
}

bool event(const SDL_Event &e) {
    if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED) g_f10_next = 0;   // F10 may have changed the files meanwhile
    if (e.type == SDL_EVENT_GAMEPAD_ADDED) { pad_added(e.gdevice.which); return false; }
    if (e.type == SDL_EVENT_GAMEPAD_REMOVED) { pad_removed(e.gdevice.which); return false; }
    // followed even while nothing is being captured: a trigger already held when a capture starts does not count
    bool held = false;
    if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION &&
        (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) {
        const std::pair<SDL_JoystickID, int> key{e.gaxis.which, e.gaxis.axis};
        if (e.gaxis.value > kStickThreshold) held = !g_pulled.insert(key).second;
        else if (e.gaxis.value < kStickThreshold / 2) g_pulled.erase(key);
    }
    if (!g_cap.active && !g_wiz.active) return false;
    const bool pad_event = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION;
    const bool key_event = e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat;
    if (e.type == SDL_EVENT_KEY_UP) return false;
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat) return true;
    if (key_event && e.key.scancode == SDL_SCANCODE_ESCAPE) { if (g_conflict.active) resolve(2); else cancel(); return true; }
    if (g_conflict.active) return key_event || pad_event;   // the prompt's buttons are clicked with the mouse
    const std::string id = g_wiz.active ? g_wiz.id : g_cap.id;
    Profile *p = by_id(id);
    if (!p) return false;

    if (g_wiz.active && g_wiz.step >= 4) {   // the sticks: seen, not bound
        if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && from_target(e.gaxis.which, id)) {
            const bool left = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX || e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY;
            const bool right = e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHTX || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHTY;
            const int abs_v = e.gaxis.value < 0 ? -e.gaxis.value : e.gaxis.value;
            if (abs_v > kStickThreshold && ((g_wiz.step == 4 && left) || (g_wiz.step == 5 && right))) wizard_next();
        }
        return key_event || pad_event;
    }
    if (p->kind == Kind::Keyboard) {
        if (!key_event) return pad_event;
        const SDL_Scancode sc = e.key.scancode;
        if (const Reserved *r = refused_key(sc)) { g_notice = std::string(r->why) + " It cannot be bound."; return true; }
        const char *nm = SDL_GetScancodeName(sc);
        if (!nm || !*nm || SDL_GetScancodeFromName(nm) != sc) { g_notice = "That key has no name the game can read."; return true; }
        bind(*p, g_cap.action, nm);
        return true;
    }
    if (key_event) return true;
    if (!pad_event) return false;
    const SDL_JoystickID which = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? e.gbutton.which : e.gaxis.which;
    if (!from_target(which, id)) return true;
    std::string val;
    if (held || !pad_value_of_event(e, val)) return true;
    const int action = g_wiz.active ? kWizardAction[g_wiz.step] : g_cap.action;
    bind(*p, action, val);
    if (g_wiz.active && !g_conflict.active && p->v[action] == val) { g_wiz.given.push_back(val); wizard_next(); }
    return true;
}

std::vector<Device> devices() {
    std::vector<Device> out;
    auto add = [&](const Profile &p) {
        Device d;
        d.kind = p.kind;
        d.id = p.id;
        d.name = p.name;
        d.family = p.kind == Kind::Pad ? p.family : Family::Generic;
        d.connected = p.kind != Kind::Pad || pad_connected(p.id);
        d.ready = p.kind != Kind::Pad || p.family != Family::Generic || p.exists;
        out.push_back(d);
    };
    add(g_profiles["keyboard"]);
    for (int f = 0; f < 5; ++f) {
        std::vector<const Profile *> here;
        for (const auto &kv : g_profiles) if (kv.second.kind == Kind::Pad && (int)kv.second.family == f) here.push_back(&kv.second);
        std::stable_sort(here.begin(), here.end(), [](const Profile *a, const Profile *b) { return pad_connected(a->id) > pad_connected(b->id); });
        for (const Profile *p : here) add(*p);
    }
    add(g_profiles["default"]);
    return out;
}

bool find(const std::string &id, Device &out) {
    for (const Device &d : devices()) if (d.id == id) { out = d; return true; }
    return false;
}

std::string value(const std::string &id, int action) {
    const Profile *p = by_id(id);
    return p && action >= 0 && action < kActions ? p->v[action] : "none";
}

std::string label(const std::string &id, int action) {
    const Profile *p = by_id(id);
    if (!p || action < 0 || action >= kActions) return "";
    const std::string &v = p->v[action];
    if (v == "none") return "unbound";
    if (p->kind == Kind::Keyboard) return v;
    static const struct { const char *name, *text; } plain[] = {
        {"back", "Back / Select"}, {"start", "Start / Menu"}, {"leftstick", "Left stick click"}, {"rightstick", "Right stick click"},
        {"leftshoulder", "Left bumper"}, {"rightshoulder", "Right bumper"}, {"dpup", "D-pad up"}, {"dpdown", "D-pad down"},
        {"dpleft", "D-pad left"}, {"dpright", "D-pad right"}, {"lefttrigger", "Left trigger"}, {"righttrigger", "Right trigger"},
        {"misc1", "Extra button"}, {"touchpad", "Touchpad"}};
    for (const auto &pl : plain) if (v == pl.name) return pl.text;
    for (const ButtonName &b : kButtons) {   // the face buttons, as printed on this family's pad, and where they are
        if (v != b.name) continue;
        static const char *const pos[] = {"bottom", "right", "left", "top"};
        const char *printed = "";
        switch (SDL_GetGamepadButtonLabelForType(type_of(p->kind == Kind::Pad ? p->family : Family::Generic), b.button)) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: printed = "A"; break;
        case SDL_GAMEPAD_BUTTON_LABEL_B: printed = "B"; break;
        case SDL_GAMEPAD_BUTTON_LABEL_X: printed = "X"; break;
        case SDL_GAMEPAD_BUTTON_LABEL_Y: printed = "Y"; break;
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: printed = "Cross"; break;
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: printed = "Circle"; break;
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: printed = "Square"; break;
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: printed = "Triangle"; break;
        default: break;
        }
        return std::string(printed) + (*printed ? " (" : "") + pos[(int)b.button] + (*printed ? ")" : " button");
    }
    return v;
}

bool begin_capture(const std::string &id, int action) {
    Profile *p = by_id(id);
    if (!p || action < 0 || action >= kActions || acts(p->kind)[action].role != Role::Guest || g_wiz.active) return false;
    if (p->kind == Kind::Pad && p->family == Family::Generic && !p->exists) return false;   // set it up first
    g_cap = {true, id, action};
    g_conflict = Conflict();
    g_notice.clear();
    return true;
}

const char *shoulder_note(const std::string &id, int action) {
    const Profile *p = by_id(id);
    if (!p || p->kind == Kind::Keyboard || shoulder_slot(action) < 0) return "";
    return p->custom ? "overriding the F10 setting" : g_f10 != F10_UNSET ? "from the F10 setting" : "";
}

bool own_shoulders(const std::string &id) { const Profile *p = by_id(id); return p && p->custom; }

const char *mouse_label(int button) { return button >= 0 && button < kMouseButtons ? kMouseLabel[button] : ""; }
bool mouse_can(const Action &a) { return a.role == Role::Guest && SDL_strncmp(a.id, "move_", 5) != 0; }
std::string mouse_value(int button) {
    const Profile *p = by_id("keyboard");
    return p && button >= 0 && button < kMouseButtons ? p->mouse[button] : "none";
}
void set_mouse(int button, const std::string &value) {
    Profile *p = by_id("keyboard");
    if (!p || button < 0 || button >= kMouseButtons || !valid_mouse_value(value) || p->mouse[button] == value) return;
    p->mouse[button] = value;
    touch(*p);
}

void cancel() {
    if (g_wiz.active) {
        if (Profile *p = by_id(g_wiz.id)) { *p = g_wiz.backup; p->dirty = false; }
        g_wiz = Wizard();
    }
    g_cap = Capture();
    g_conflict = Conflict();
    g_pending = Pending();
    g_notice.clear();
}

bool capturing() { return g_cap.active || g_wiz.active || g_conflict.active; }
int capture_action() { return g_wiz.active ? (g_wiz.step < 4 ? kWizardAction[g_wiz.step] : -1) : g_cap.active ? g_cap.action : -1; }
const std::string &capture_id() { return g_wiz.active ? g_wiz.id : g_cap.id; }
const std::string &notice() { return g_notice; }
const Conflict &conflict() { return g_conflict; }

void resolve(int choice) {
    Profile *p = by_id(g_pending.id);
    if (p && choice != 2 && g_pending.action >= 0) {
        if (choice == 0 && g_wiz.active) g_wiz.given.push_back(p->v[g_pending.action]);   // a swap is the player's choice for both
        if (choice == 0) p->v[g_pending.other] = p->v[g_pending.action];   // swap: the other action gets what this one had
        else p->v[g_pending.other] = "none";
        p->v[g_pending.action] = g_pending.val;
        if (p->kind != Kind::Keyboard && (shoulder_slot(g_pending.action) >= 0 || shoulder_slot(g_pending.other) >= 0)) p->custom = true;
        touch(*p);
        g_notice.clear();
    }
    const bool wizard = g_wiz.active;
    const std::string val = g_pending.val;
    g_conflict = Conflict();
    g_pending = Pending();
    if (!wizard) finish_capture();
    else if (choice != 2) { g_wiz.given.push_back(val); wizard_next(); }   // cancel: the same step is asked again
}

bool begin_wizard(const std::string &id) {
    Profile *p = by_id(id);
    if (!p || p->kind != Kind::Pad || p->family != Family::Generic || !pad_connected(id) || g_cap.active || g_wiz.active) return false;
    g_wiz = Wizard();
    g_wiz.active = true;
    g_wiz.id = id;
    g_wiz.backup = *p;
    g_wiz.had_file = p->exists;
    to_preset(*p);   // starts from the standard layout; what the player presses replaces it and is said
    wizard_say();
    g_notice.clear();
    return true;
}
bool wizard_active() { return g_wiz.active; }
const std::string &wizard_text() { return g_wiz.text; }

static void reset_bindings(Profile &p) {
    cancel();
    to_preset(p);
    follow(p);
    if (p.kind == Kind::Pad && p.family == Family::Generic) {   // back to not set up: the file goes, the default profile takes over
        if (p.exists && !g_dir.empty()) SDL_RemovePath((g_dir + file_of(p.id)).c_str());
        p.exists = false;
        p.dirty = false;
    } else {
        p.dirty = true;
        p.dirty_at = SDL_GetTicks();
    }
    say("input: " + p.name + " is back to the standard layout");
}

bool reset(const std::string &id, std::string &why) {
    Profile *p = by_id(id);
    if (!p) return true;
    // F10's options of this page first: they can be refused (the game is open), and then nothing is reset
    const bool ok = p->kind == Kind::Keyboard ? write_options({"input_mode", "mouse_look", "raw_look", "mouse_sens", "mouse_invert"}, nullptr, why)
                                              : write_options({"shoulder_buttons"}, nullptr, why);
    if (ok) reset_bindings(*p);
    return ok;
}

bool reset_all(std::string &why) {
    if (!write_options({"input_mode", "mouse_look", "raw_look", "mouse_sens", "mouse_invert", "shoulder_buttons"}, nullptr, why)) return false;
    for (auto &kv : g_profiles) reset_bindings(kv.second);
    return true;
}

void set_game_env() {
    if (g_dir.empty()) return;
    refresh_f10();
    for (auto &kv : g_profiles) if (kv.second.dirty) save_now(kv.second);   // the game reads what is on screen now
    const char *m = SDL_getenv("RECOMP_INPUT_MAP"), *c = SDL_getenv("SDL_GAMECONTROLLERCONFIG_FILE");
    if (!g_prev_saved) { g_prev_map = m ? m : ""; g_prev_cfg = c ? c : ""; g_prev_saved = true; }
    SDL_setenv_unsafe("RECOMP_INPUT_MAP", g_dir.c_str(), 1);
    SDL_setenv_unsafe("SDL_GAMECONTROLLERCONFIG_FILE", (g_dir + "ps3_mapping.txt").c_str(), 1);
}

void clear_game_env() {
    if (!g_prev_saved) return;
    if (g_prev_map.empty()) SDL_unsetenv_unsafe("RECOMP_INPUT_MAP"); else SDL_setenv_unsafe("RECOMP_INPUT_MAP", g_prev_map.c_str(), 1);
    if (g_prev_cfg.empty()) SDL_unsetenv_unsafe("SDL_GAMECONTROLLERCONFIG_FILE");
    else SDL_setenv_unsafe("SDL_GAMECONTROLLERCONFIG_FILE", g_prev_cfg.c_str(), 1);
    g_prev_saved = false;
}

// ---------------------------------------------------------------------------------------------------------------------
// ChronoVan.exe --input-selftest <file>: the file-free parts, checked in one go (no window, no SDL_Init needed)

int selftest(std::string &report) {
    int bad = 0, n = 0;
    auto check = [&](bool ok, const char *what) { ++n; if (!ok) { ++bad; report += std::string("FAIL ") + what + "\n"; } };
    for (Kind k : {Kind::Keyboard, Kind::Pad}) {   // presets: complete, readable, no input twice
        Profile p; p.kind = k; p.id = k == Kind::Keyboard ? "keyboard" : "default"; to_preset(p);
        std::string why;
        check(parse(serialize(p), p, why), "a preset reads back");
        for (int i = 0; i < kActions; ++i) check(k == Kind::Keyboard ? valid_key_value(p.v[i]) : valid_pad_value(p.v[i]), "preset values are names the game reads");
    }
    {   // a damaged file is refused, an unknown key is not
        Profile p; p.kind = Kind::Pad; std::string why;
        check(parse("padbind_cross = banana\npadbind_square = north\npadbind_triangle = west\n", p, why) && !why.empty() &&
              p.v[0] == "south" && p.v[2] == "north" && p.v[3] == "west", "an unknown button name costs only its own action");
        check(parse("padbind_cross = banana\npadbind_circle = south\n", p, why) && p.v[0] == "none" && p.v[1] == "south",
              "its preset taken by another action: left unbound");
        check(!parse("padbind_cross = south\npadbind_circle = south\n", p, why), "one input on two actions is damage");
        check(!parse("garbage\n", p, why), "a line without = is damage");
        check(parse("# c\nfoo = bar\npadbind_cross = north\npadbind_triangle = south\n", p, why) && p.v[0] == "north" && p.v[1] == "east", "unknown keys are ignored, missing actions keep the preset");
        check(p.kept == "# c\nfoo = bar\n" && serialize(p).find("\n# c\nfoo = bar\n") != std::string::npos, "comments and unknown keys are written back");
        const std::string once = serialize(p);
        check(parse(once, p, why) && serialize(p) == once, "and are not added again at the next reading");
        Profile k; k.kind = Kind::Keyboard;
        check(parse("kbscan_cross = F10\nkbscan_circle = V\n", k, why) && !why.empty() && k.v[4] == "Space" && k.v[5] == "V",
              "a host key in keyboard.ini costs only its own action");
        check(parse("kbscan_cross = F4\nkbscan_circle = F8\n", k, why) && why.empty() && k.v[4] == "F4" && k.v[5] == "F8",
              "F4 and F8 already in a file are kept");
        check(parse("kbscan_cross = Left Shift\n", k, why) && k.v[4] == "Left Shift", "a named key reads");
    }
    {   // the mouse buttons: the preset is what the game does without the lines
        auto same = [](const Profile &p, const char *a, const char *b, const char *c, const char *d, const char *e) {
            return p.mouse[0] == a && p.mouse[1] == b && p.mouse[2] == c && p.mouse[3] == d && p.mouse[4] == e;
        };
        Profile k; k.kind = Kind::Keyboard; to_preset(k);
        std::string why;
        check(same(k, "r", "l", "none", "none", "none"), "left is R, right is L, the others nothing");
        check(serialize(k).find("\nmousebind_left = r\nmousebind_right = l\nmousebind_middle = none\n") != std::string::npos, "keyboard.ini names all buttons");
        Profile pad; pad.kind = Kind::Pad; to_preset(pad);
        check(serialize(pad).find("mousebind_") == std::string::npos, "a pad's file has none of them");
        check(parse("kbscan_cross = Space\n", k, why) && why.empty() && same(k, "r", "l", "none", "none", "none"), "a file from before has the preset");
        check(parse("mousebind_left = triangle\nmousebind_right = none\nmousebind_middle = Cross\nmousebind_x1 = cross\nmousebind_x2 = up\n", k, why) &&
              why.empty() && same(k, "triangle", "none", "cross", "cross", "up"), "buttons read; two may share an action");
        Profile again; again.kind = Kind::Keyboard;
        check(parse(serialize(k), again, why) && same(again, "triangle", "none", "cross", "cross", "up"), "buttons survive a reload");
        check(parse("mousebind_left = move_up\nmousebind_right = start\nmousebind_middle = square\n", k, why) &&
              why.find("mousebind_left") != std::string::npos && why.find("mousebind_right") != std::string::npos && same(k, "r", "l", "square", "none", "none"),
              "an unusable action costs only its own button");
        std::map<std::string, Profile> kept;
        kept.swap(g_profiles);
        k.id = "keyboard"; to_preset(k);
        g_profiles["keyboard"] = k;
        set_mouse(2, "circle");
        set_mouse(0, "select");
        check(mouse_value(2) == "circle" && mouse_value(0) == "r" && g_profiles["keyboard"].dirty, "choosing changes that button; a fixed action is ignored");
        g_profiles["keyboard"].kept = "# mine\nkbscan_new = K\n";
        reset_bindings(g_profiles["keyboard"]);
        check(mouse_value(2) == "none" && mouse_value(0) == "r", "reset goes back to the preset, not to none");
        check(serialize(g_profiles["keyboard"]).find("# mine\nkbscan_new = K\n") != std::string::npos, "reset keeps the lines the launcher does not know");
        g_profiles.swap(kept);
    }
    {   // conflict: swap and replace
        Profile p; p.kind = Kind::Pad; p.id = "selftest"; to_preset(p);
        g_profiles["selftest"] = p;
        Profile &q = g_profiles["selftest"];
        bind(q, 0, "east");   // Cross onto Circle's button
        check(g_conflict.active && q.v[0] == "south", "a taken input asks first");
        g_cap = {true, "selftest", 0};
        resolve(0);
        check(q.v[0] == "east" && q.v[1] == "south", "swap exchanges the two inputs");
        g_cap = {true, "selftest", 0};
        bind(q, 0, "south");
        resolve(1);
        check(q.v[0] == "south" && q.v[1] == "none", "replace unbinds the other action");
        bind(q, 0, "start");
        check(!g_conflict.active && q.v[0] == "south" && !g_notice.empty(), "a fixed action's input is refused");
        g_profiles.erase("selftest");
        cancel();
    }
    {   // 1.1: the F10 "L and R buttons" setting against the profile
        const int was = g_f10;
        check(f10_of("", "") == F10_UNSET, "no shoulder_buttons line: F10 untouched");
        check(f10_of("", "# c\nshoulder_buttons = bumpers\r\n") == F10_BUMPERS, "the shared file is read");
        check(f10_of("shoulder_buttons=triggers\n", "shoulder_buttons = bumpers\n") == F10_TRIGGERS, "the game's own file wins");
        Profile p; p.kind = Kind::Pad; p.id = "selftest"; std::string why;
        g_f10 = F10_UNSET; to_preset(p); follow(p);
        check(p.v[4] == "leftshoulder" && serialize(p).find("padbind_l = leftshoulder") != std::string::npos, "F10 untouched: the preset is written");
        g_f10 = F10_TRIGGERS; follow(p);
        const std::string left_out = serialize(p);
        check(p.v[4] == "lefttrigger" && p.v[12] == "leftshoulder", "F10 decides what is shown");
        auto four = [](const std::string &t) { int n = 0; for (const char *k : {"padbind_l = ", "padbind_r = ", "padbind_l2 = ", "padbind_r2 = "}) n += t.find(k) != std::string::npos; return n; };
        check(four(left_out) == 0 && left_out.find("padbind_cross") != std::string::npos, "F10 decides: the four lines are left out");
        check(parse("padbind_l = leftshoulder\npadbind_r = rightshoulder\npadbind_l2 = lefttrigger\npadbind_r2 = righttrigger\n", p, why) &&
              !p.custom && p.v[4] == "lefttrigger", "an older file with the preset lines follows F10");
        check(parse(left_out, p, why) && !p.custom && p.v[5] == "righttrigger", "a file without the four lines reads back");
        g_profiles["selftest"] = p;
        Profile &q = g_profiles["selftest"];
        g_cap = {true, "selftest", 4};
        bind(q, 4, "touchpad");   // an input no action has: no prompt
        check(q.custom && q.v[4] == "touchpad" && q.v[12] == "leftshoulder", "a plain bind takes the four over too");
        q = p;
        g_cap = {true, "selftest", 4};
        bind(q, 4, "leftshoulder");
        resolve(0);
        check(q.custom && q.v[4] == "leftshoulder" && q.v[12] == "lefttrigger", "binding one of the four takes them over");
        const std::string mine = serialize(q);
        check(mine.find("shoulders = custom") != std::string::npos && four(mine) == 4, "then all four are written");
        check(parse(mine, p, why) && p.custom && p.v[4] == "leftshoulder", "the player's choice survives a reload");
        {   // what the game reads is the file: pressing Play after an F10 change rewrites it, with nothing else edited
            const std::string dir = "chronovan_selftest_input/", ini = dir + "settings.ini", pad = "030000000000000000000000000000ff";
            const std::string was_dir = g_dir, was_game = g_game_ini, was_shared = g_shared_ini;
            std::map<std::string, Profile> kept;
            kept.swap(g_profiles);
            SDL_CreateDirectory(dir.c_str());
            g_dir = dir; g_game_ini = dir + "game.ini"; g_shared_ini = ini; g_f10 = F10_UNSET;
            auto lines = [&](const std::string &file) { std::string t; read_text(dir + file, t); return t.find("padbind_l = leftshoulder") != std::string::npos; };
            auto none = [&](const std::string &file) { std::string t; read_text(dir + file, t); return !t.empty() && t.find("padbind_l =") == std::string::npos; };
            profile("default", Kind::Default); profile(pad, Kind::Pad);
            g_profiles[pad].family = Family::PlayStation4;
            for (auto &kv : g_profiles) save_now(kv.second);
            g_profiles.clear();
            profile("default", Kind::Default); profile(pad, Kind::Pad);   // loaded back, as at the next start
            check(lines("default.ini") && lines(pad + ".ini") && !g_profiles["default"].dirty && !g_profiles[pad].dirty, "untouched profiles with the four lines");
            const std::string f10 = "shoulder_buttons = triggers\n";
            SDL_SaveFile(ini.c_str(), f10.data(), f10.size());
            set_game_env();
            check(none("default.ini") && none(pad + ".ini"), "F10 set, then Play: the lines are gone from the files");
            SDL_RemovePath(ini.c_str());
            set_game_env();
            check(lines("default.ini") && lines(pad + ".ini"), "F10 unset again: the lines are back");
            clear_game_env();
            for (const std::string &f : {std::string("default.ini"), pad + ".ini"}) SDL_RemovePath((dir + f).c_str());
            SDL_RemovePath(dir.c_str());
            g_dir = was_dir; g_game_ini = was_game; g_shared_ini = was_shared;
            g_profiles.swap(kept);
        }
        g_profiles.erase("selftest");
        cancel();
        g_f10 = was;
    }
    // synthetic pad events through event(), as SDL would send them; 999 is a pad that exists only for these checks
    auto press = [](SDL_GamepadButton b) { SDL_Event e{}; e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN; e.gbutton.which = 999; e.gbutton.button = (Uint8)b; event(e); };
    auto pull = [](SDL_GamepadAxis a, int v) { SDL_Event e{}; e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION; e.gaxis.which = 999; e.gaxis.axis = (Uint8)a; e.gaxis.value = (Sint16)v; event(e); };
    auto test_pad = []() -> Profile & {
        g_pads.push_back({999, nullptr, "selftest"});
        Profile &p = g_profiles["selftest"];
        p = Profile(); p.kind = Kind::Pad; p.id = "selftest"; p.family = Family::Generic; to_preset(p);
        return p;
    };
    auto drop_pad = []() { cancel(); g_pads.pop_back(); g_profiles.erase("selftest"); g_pulled.clear(); };
    {   // 1.2: one trigger pull is one press
        Profile &p = test_pad();
        begin_wizard("selftest");
        press(SDL_GAMEPAD_BUTTON_SOUTH); press(SDL_GAMEPAD_BUTTON_EAST);
        pull(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 22000); pull(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 32767); pull(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 25000);
        check(g_wiz.step == 3 && p.v[4] == "lefttrigger" && p.v[5] == "rightshoulder", "one pull answers one wizard step");
        pull(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0); pull(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 30000);
        check(g_wiz.step == 4 && p.v[4] == "lefttrigger" && p.v[5] == "righttrigger", "the next pull answers the next step");
        cancel();
        check(p.v[4] == "leftshoulder" && p.v[5] == "rightshoulder", "cancel restores the profile");
        p.family = Family::Xbox;
        pull(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0); pull(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 30000);   // pulled before the capture
        begin_capture("selftest", 0);
        pull(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
        check(g_cap.active && !g_conflict.active && p.v[0] == "south", "a trigger already held does not answer a capture");
        pull(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0); pull(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 30000);
        check(g_conflict.active, "after a release it does, on an input L2 or R2 holds too");
        drop_pad();
    }
    {   // 1.3: F4 and F8 cannot be bound from here
        auto key = [](SDL_Scancode s) { SDL_Event e{}; e.type = SDL_EVENT_KEY_DOWN; e.key.scancode = s; event(e); };
        Profile &k = g_profiles["selftest"];
        k = Profile(); k.kind = Kind::Keyboard; k.id = "selftest"; to_preset(k);
        begin_capture("selftest", 4);
        key(SDL_SCANCODE_F4);
        check(g_cap.active && k.v[4] == "Space" && !g_notice.empty(), "F4 is refused and says why");
        g_notice.clear();
        key(SDL_SCANCODE_F8);
        check(g_cap.active && k.v[4] == "Space" && !g_notice.empty(), "F8 is refused and says why");
        cancel();
        g_profiles.erase("selftest");
    }
    {   // 1.4: the DualShock 3 line, loaded the way the game loads it (a mapping file), has every button the game needs
        const std::string text = std::string(kPs3Mapping) + "\n";
        SDL_AddGamepadMappingsFromIO(SDL_IOFromConstMem(text.data(), text.size()), true);
        char *got = SDL_GetGamepadMappingForGUID(SDL_StringToGUID("030000004c0500006802000000000000"));
        const std::string m = got ? got : "";
        SDL_free(got);
        bool all = !m.empty();
        for (const char *need : {",a:", ",b:", ",x:", ",y:", ",leftshoulder:", ",rightshoulder:", ",lefttrigger:", ",righttrigger:",
                                 ",start:", ",back:", ",leftstick:", ",rightstick:", ",dpup:", ",dpdown:", ",dpleft:", ",dpright:", ",leftx:", ",lefty:", ",rightx:", ",righty:"})
            all = all && m.find(need) != std::string::npos;
        check(all, "the PS3 mapping file loads with every button");
    }
    {   // 1.5: the same button for two wizard steps asks, it does not silently unbind the first
        Profile &p = test_pad();
        begin_wizard("selftest");
        press(SDL_GAMEPAD_BUTTON_SOUTH); press(SDL_GAMEPAD_BUTTON_SOUTH);
        check(g_conflict.active && g_wiz.step == 1 && p.v[0] == "south", "a button already given asks first");
        resolve(2);
        check(!g_conflict.active && g_wiz.step == 1 && p.v[0] == "south", "cancel asks the same step again");
        press(SDL_GAMEPAD_BUTTON_SOUTH); resolve(0);
        check(g_wiz.step == 2 && p.v[0] == "east" && p.v[1] == "south", "swap goes on to the next step");
        press(SDL_GAMEPAD_BUTTON_EAST);
        check(g_conflict.active && p.v[0] == "east", "the input a swap handed over asks too");
        cancel();
        check(!g_conflict.active && !g_wiz.active && g_pending.action < 0 && p.v[0] == "south", "cancelling with the prompt open restores the profile");
        begin_wizard("selftest");
        check(g_wiz.active && g_wiz.given.empty(), "a new run starts with nothing given");
        press(SDL_GAMEPAD_BUTTON_SOUTH); press(SDL_GAMEPAD_BUTTON_SOUTH);
        pad_removed(999);
        check(!g_conflict.active && !g_wiz.active, "unplugging with the prompt open ends the setup");
        g_profiles.erase("selftest");   // the fake pad is gone already
    }
    {   // 1.6: Alt cannot be bound from here, a file that already has it keeps it
        auto key = [](SDL_Scancode s) { SDL_Event e{}; e.type = SDL_EVENT_KEY_DOWN; e.key.scancode = s; event(e); };
        Profile &k = g_profiles["selftest"];
        k = Profile(); k.kind = Kind::Keyboard; k.id = "selftest"; to_preset(k);
        for (SDL_Scancode alt : {SDL_SCANCODE_LALT, SDL_SCANCODE_RALT}) {
            begin_capture("selftest", 4);
            key(alt);
            check(g_cap.active && k.v[4] == "Space" && g_notice.find("Alt") == 0, "Alt is refused and says why");
            cancel();
        }
        std::string why;
        check(parse("kbscan_cross = Left Alt\n", k, why) && why.empty() && k.v[4] == "Left Alt", "Alt already in a file is kept");
        g_profiles.erase("selftest");
    }
    {   // B: the F10 options, written to the files F10 writes, one value at a time
        check(ini_set("# mouse_sens = 7\r\nmouse_sensitivity = 9\r\nmouse_sens = 1\r\nfov = 60\r\n", "mouse_sens", "2.50") ==
              "# mouse_sens = 7\r\nmouse_sensitivity = 9\r\nmouse_sens = 2.50\r\nfov = 60\r\n", "only the value changes, byte for byte");
        check(ini_set("mouse_look = 1\nmouse_look=1  \n", "mouse_look", "0") == "mouse_look = 1\nmouse_look=0  \n", "of two lines, the one the game reads");
        check(ini_set("a = 1", "mouse_look", "0") == "a = 1\nmouse_look = 0\n", "added after a last line with no newline");
        check(ini_set("a = 1\r\n", "mouse_look", "0") == "a = 1\r\nmouse_look = 0\r\n", "added with the file's line ending");

        const std::string dir = "chronovan_selftest_ini/", game = dir + "game.ini", shared = dir + "new/settings.ini";
        const std::string was_game = g_game_ini, was_shared = g_shared_ini;
        bool (*const was_probe)() = g_game_open;
        const int was_f10 = g_f10;
        SDL_CreateDirectory(dir.c_str());
        g_game_ini = game; g_shared_ini = shared; g_game_open = nullptr;
        auto text = [](const std::string &path) { std::string t; load_file(path, t); return t; };
        auto put = [](const std::string &path, const std::string &t) { SDL_SaveFile(path.c_str(), t.data(), t.size()); };
        std::string why;
        check(!set_option("fov", "1", why) && !set_option("mouse_sens", "9", why) && !set_option("input_mode", "x", why) &&
              !SDL_GetPathInfo(shared.c_str(), nullptr), "other keys and bad values write nothing");
        check(set_option("mouse_look", "0", why) && text(shared) == "mouse_look = 0\n" && !SDL_GetPathInfo(game.c_str(), nullptr),
              "no file yet: the shared one is made");
        const std::string own = "# game\r\nmenu_hint_shown = 1\r\n";
        put(game, own);
        check(set_option("mouse_invert", "1", why) && text(game) == own && text(shared) == "mouse_look = 0\nmouse_invert = 1\n",
              "a game file without the key is left alone");
        put(game, own + "raw_look = 1\r\n");
        check(set_option("raw_look", "0", why) && text(game) == own + "raw_look = 0\r\n" && text(shared).find("raw_look") == std::string::npos,
              "a key only the game file has is changed there");
        put(shared, "raw_look = 1\n");
        check(set_option("raw_look", "1", why) && text(game) == own + "raw_look = 1\r\n" && text(shared) == "raw_look = 1\n" &&
              set_option("raw_look", "0", why) && text(game) == own + "raw_look = 0\r\n" && text(shared) == "raw_look = 0\n",
              "a key both have is changed in both");
        put(shared, "mouse_look = 0\n");
        check(set_option("frame_rate", "144", why) && set_option("frame_rate", "0", why) && set_option("game_language", "portuguese_br", why) &&
              text(game) == own + "raw_look = 0\r\nframe_rate = 0\r\ngame_language = portuguese_br\r\n" && text(shared) == "mouse_look = 0\n",
              "the frame rate and the language go to the game's own file");
        check(option("frame_rate") == "0" && option("game_language") == "portuguese_br" &&
              !set_option("frame_rate", "61", why) && !set_option("frame_rate", "", why) && !set_option("game_language", "../x", why) && !set_option("game_language", "", why),
              "only the frame rates on the list, and only a language's name");
        check(set_option("prompt_style", "keyboard", why) && option("prompt_style") == "keyboard" && text(shared) == "mouse_look = 0\n" && !set_option("prompt_style", "kbm", why),
              "the button prompts go to the game's own file, and only the three styles");
        put(game, own + "raw_look = 0\r\n");
        put(shared, "raw_look = 1\n");
        check((load_options(), option("raw_look") == "0") && option("mouse_sens").empty(), "the game's own value is shown");
        g_f10 = F10_UNSET;
        check(set_option("shoulder_buttons", "triggers", why) && g_f10 == F10_TRIGGERS && option("shoulder_buttons") == "triggers",
              "L and R follow at once");
        {   // Reset: the options' lines go from both files, the others stay; refused with the game open
            std::map<std::string, Profile> kept;
            kept.swap(g_profiles);
            Profile k, d;
            k.kind = Kind::Keyboard; k.id = "keyboard"; to_preset(k);
            d.kind = Kind::Default; d.id = "default"; to_preset(d); follow(d);
            g_profiles["keyboard"] = k; g_profiles["default"] = d;
            put(shared, "fov = 1\nmouse_sens = 2.0\nshoulder_buttons = triggers\n");
            put(game, own + "mouse_sens = 3.0\r\n");
            load_options(); g_f10 = read_f10(); follow(g_profiles["default"]);
            g_game_open = [] { return true; };
            check(!reset("default", why) && !why.empty() && text(shared).find("shoulder_buttons") != std::string::npos, "no reset while the game is open");
            g_game_open = nullptr;
            check(g_profiles["default"].v[4] == "lefttrigger" && reset("default", why) && g_f10 == F10_UNSET && g_profiles["default"].v[4] == "leftshoulder" &&
                  text(shared) == "fov = 1\nmouse_sens = 2.0\n", "a controller's reset clears L and R, and they are the bumpers again");
            check(reset("keyboard", why) && text(shared) == "fov = 1\n" && text(game) == own && option("mouse_sens").empty(), "the keyboard's clears the mouse options in both files");
            check(reset_all(why) && text(shared) == "fov = 1\n", "nothing to clear: the files stay as they are");
            g_profiles.swap(kept);
            put(game, own + "raw_look = 0\r\n");
            put(shared, "raw_look = 1\nshoulder_buttons = triggers\n");
            load_options(); g_f10 = read_f10();
        }
        const std::string before = text(shared), before_game = text(game);
        g_game_open = [] { return true; };
        check(!set_option("mouse_look", "1", why) && why.find("The game just started") == 0 && text(shared) == before && text(game) == before_game,
              "nothing is written while the game is open");
        g_game_open = nullptr;
        SDL_RemovePath(game.c_str());
        SDL_CreateDirectory(game.c_str());   // there, but not readable as a file
        check(!set_option("mouse_look", "1", why) && why.find("cannot be read") != std::string::npos && text(shared) == before,
              "an unreadable file is not written over, nor is the other one");
        // what a write keeps, and the copy from before the first one
        const std::string g2 = dir + "kept_game.ini", s2 = dir + "kept.ini";
        g_game_ini = g2; g_shared_ini = s2;
        // a BOM, CRLF, a comment, a blank line, a key the launcher does not know, a byte that is not ASCII, no final newline
        const std::string odd = "\xEF\xBB\xBF# caf\xC3\xA9\r\n\r\nunknown_key = \xE9\r\n; note\r\nmouse_look = 1";
        const std::string changed = odd.substr(0, odd.size() - 1) + "0";
        put(s2, odd);
        check(set_option("mouse_look", "0", why) && text(s2) == changed, "a write keeps every other byte");
        check(text(s2 + ".bak") == odd && backups().size() == 1, "the file from before the first change is kept");
        check(set_option("mouse_invert", "1", why) && text(s2 + ".bak") == odd && text(s2) == changed + "\r\nmouse_invert = 1\r\n",
              "the copy is not written over");
        SDL_RemovePath((s2 + ".bak").c_str());
        const std::string one = "raw_look = 1\n", zero = "raw_look = 0\n";
        put(g2, one); put(s2, one);
        check(set_option("raw_look", "0", why) && text(g2 + ".bak") == one && text(s2 + ".bak") == one, "two files changed, two copies");
        SDL_RemovePath((s2 + ".bak").c_str());
        SDL_CreateDirectory((s2 + ".bak").c_str());   // the copy cannot be made
        check(!set_option("raw_look", "1", why) && why.find("Could not back up") == 0 && text(s2) == zero && text(g2) == zero,
              "no copy, no change in either file");
        SDL_RemovePath((s2 + ".bak").c_str());
        SDL_RemovePath(g2.c_str());
        SDL_RemovePath((g2 + ".bak").c_str());
        const std::string wide("\xFF\xFEm\0o\0", 6);
        put(s2, wide);
        check(!set_option("mouse_look", "1", why) && why.find("is UTF-16: convert it to UTF-8 or ANSI") != std::string::npos && text(s2) == wide && !is_file(s2 + ".bak"),
              "a UTF-16 file is left alone");

        Profile keys, pad;
        keys.kind = Kind::Keyboard; to_preset(keys);
        pad.kind = Kind::Pad; to_preset(pad);
        std::string all = serialize(keys) + serialize(pad);
        pad.custom = true;
        all += serialize(pad);
        bool none = true;
        for (const char *key : kOptions) none = none && all.find(key) == std::string::npos;
        check(none, "no profile file names an F10 option");

        for (const std::string &p : {game, game + ".bak", shared, shared + ".bak", g2, s2, dir + "new", dir}) SDL_RemovePath(p.c_str());
        g_game_ini = was_game; g_shared_ini = was_shared; g_game_open = was_probe; g_f10 = was_f10;
        load_options();
    }
#ifdef _WIN32
    check(engine_process_running("chronovan.EXE") && !engine_process_running("no_such_game.exe"), "a running process is found by name");
#endif
    check(reserved_key(SDL_SCANCODE_F12) != nullptr && reserved_key(SDL_SCANCODE_W) == nullptr, "the host key list");
    report += std::to_string(n) + " checks, " + std::to_string(bad) + " failed\n";
    return bad;
}

}  // namespace input
