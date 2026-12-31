// input_profiles.h - the player's keyboard and controller bindings: presets, capture, conflicts and the files the game reads
// (docs/INPUT_MAP.md). Nothing is drawn here and nothing is game content: ui.cpp only shows this state and forwards clicks.
// Guest function = key, physical input = value. Keys are SDL scancodes, pad inputs are SDL gamepad button names.
#pragma once
#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace input {

enum class Kind { Keyboard, Pad, Default };
enum class Family { Xbox, PlayStation4, PlayStation3, SwitchPro, Generic };
enum class Role { Guest, Touch, Host };   // Guest: the player binds it. Touch (L2, R2): follows its neighbour, may be swapped. Host: fixed

struct Action {
    const char *id;      // the file's key suffix: padbind_<id>, kbscan_<id>
    const char *label;
    Role role;
};

struct Device {
    Kind kind = Kind::Pad;
    std::string id;          // "keyboard", "default", or SDL_GUIDToString of the pad
    std::string name;
    Family family = Family::Generic;
    bool connected = true;   // keyboard and default: always
    bool ready = true;       // false: a Generic pad that has not been through the wizard yet; it uses the default profile
};

constexpr int kActions = 16;
const char *family_name(Family f);
const Action *actions(Kind kind);          // kActions entries, in the file's order

// the game's settings.ini and the shared one, the files F10 writes. Call before init.
void set_settings_files(const std::string &game, const std::string &shared);
// F10's input options (input_mode, mouse_look, raw_look, mouse_sens, mouse_invert, shoulder_buttons), its frame rate
// (frame_rate, one of kFrameRates) and its language (game_language, "auto" or a name of the pack's LANGUAGES), and prompt_style
// (auto, pad or keyboard: docs/PROMPT_GLYPHS.md), read from and written to those files: the launcher keeps no copy of its own. option() is the value the game would use, "" when neither file
// names it. set_option() changes that one value and nothing else, and refuses while the probe says the game is open. Before the
// first change to a settings.ini it copies it to settings.ini.bak; backups() names the copies that exist.
constexpr int kFrameRates[] = {30, 60, 90, 120, 144, 165, 240, 0};   // 0: no limit. The game's F10 menu has the same (patches/frame_rates)
std::string option(const char *key);
bool set_option(const char *key, const std::string &value, std::string &why);
void set_game_probe(bool (*open)());
const std::vector<std::string> &backups();
void reload_settings();                     // reads the two files again at the next update
void init(void (*log)(const std::string &line));
void shutdown();                           // writes what is waiting, closes the pads
bool event(const SDL_Event &e);            // every SDL event; true: used by a capture, do not pass it on
void update();                             // once per frame: writes changes 300 ms after the last one
bool available();                          // false: no user data folder, so nothing can be saved
std::string folder();                      // where the files are, with a trailing separator

std::vector<Device> devices();             // keyboard, pads by family (connected first), then the default profile
bool find(const std::string &id, Device &out);
std::string value(const std::string &id, int action);   // as stored: "south", "W", "none"
std::string label(const std::string &id, int action);   // as read: "B (bottom)" on a Switch Pro, "Space"
// L, R, L2 and R2 of a pad profile: "from the F10 setting", "overriding the F10 setting", or "" (nothing to say)
const char *shoulder_note(const std::string &id, int action);
bool own_shoulders(const std::string &id);                // the profile has its own L and R: F10's choice does not reach it

// the keyboard profile's mouse buttons (left, right, middle, side 1, side 2), the game's while it holds the mouse. The other way
// round from the keys: a button has one action, or "none"; two buttons may share one.
constexpr int kMouseButtons = 5;
const char *mouse_label(int button);
std::string mouse_value(int button);                     // an action's id (actions(Kind::Keyboard)), or "none"
bool mouse_can(const Action &a);                         // a button may give it: not the stick, not Start or Select
void set_mouse(int button, const std::string &value);    // ignored unless it is "none" or an id mouse_can allows

bool begin_capture(const std::string &id, int action);  // false: not a Guest action, or no such device
void cancel();                                           // ends a capture, a conflict prompt or the wizard
bool capturing();                                        // the UI must not take keys or pad input meanwhile
int capture_action();                                    // -1: none
const std::string &capture_id();
const std::string &notice();                             // why the last input was refused, or a result; "" none

struct Conflict { bool active = false; std::string text, other_label; };
const Conflict &conflict();
void resolve(int choice);                                // 0 swap, 1 replace (the other becomes unbound), 2 cancel

bool begin_wizard(const std::string &id);                // a connected Generic pad: Confirm, Cancel, L, R, both sticks
bool wizard_active();
const std::string &wizard_text();

// one profile back to its preset, and the F10 options its page shows back to the game's standard ones (their lines leave both
// settings.ini files). false: refused, why says so and nothing was reset
bool reset(const std::string &id, std::string &why);
bool reset_all(std::string &why);

void set_game_env();                                     // RECOMP_INPUT_MAP and SDL_GAMECONTROLLERCONFIG_FILE, for the process started next
void clear_game_env();

int selftest(std::string &report);                       // ChronoVan.exe --input-selftest <file>: number of failed checks
}
