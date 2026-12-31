# Input map: keyboard and controller profiles

The launcher keeps the player's keyboard and controller bindings in one folder, and the game reads them from there. This page is the contract between the two. The game side is the patch [`patches/input_map`](../patches/README.md); the launcher side is `launcher/src/input_profiles.cpp`.

## How the game finds the folder

The launcher sets the environment variable `RECOMP_INPUT_MAP=<folder>` before it starts the game. With the variable set, the files below are the only source of the bindings: `bind_*` and `padbind_*` in `settings.ini` are ignored, and the F10 menu's Controls page shows the bindings without letting the player change them. The variable is ignored when it is empty, and in a scripted run (`RECOMP_HEADLESS`), so the test gate and `RECOMP_INPUT_RECORD` / `RECOMP_INPUT` / `RECOMP_INPUT_STICKS` behave as before.

The folder is `%LOCALAPPDATA%\ChronoVan\Launcher\input\`, next to `launcher.ini`. One helper in `launcher/src/project.cpp` builds the path; nothing else does.

## Files

Every file is `key = value` lines, one per line. `#` and `;` start a comment line. Text is ASCII. The first line of a file written by the launcher is a comment with the format version (`# ChronoVan input profile, version 1`).

| File | Holds | Chosen when |
|---|---|---|
| `keyboard.ini` | `kbscan_<action> = <SDL scancode name>` and `mousebind_<button> = <action>` | always |
| `<guid>.ini` | `padbind_<action> = <SDL gamepad button name>`, and two lines the launcher keeps for itself (`name`, `family`), which the game ignores | `<guid>` is `SDL_GUIDToString` of the pad in use |
| `default.ini` | the same keys as `<guid>.ini` | the pad in use has no file of its own |
| `ps3_mapping.txt` | one SDL gamepad mapping line for a DualShock 3 | read by SDL through `SDL_GAMECONTROLLERCONFIG_FILE`, which the launcher sets next to `RECOMP_INPUT_MAP` |

Actions on the keyboard: `move_up`, `move_down`, `move_left`, `move_right` (the left stick), `cross`, `circle`, `square`, `triangle`, `l`, `r`, `start`, `select`, `up`, `down`, `left`, `right` (the D-pad).

Actions on a controller: `cross`, `circle`, `square`, `triangle`, `l`, `r`, `start`, `select`, `up`, `down`, `left`, `right`, `l2`, `r2`, `l3`, `r3`. The launcher lets the player change `cross`, `circle`, `square`, `triangle`, `l`, `r` and the four D-pad actions. It writes the other six at their defaults so a file is always complete. The sticks are not remappable.

Values are SDL names, never numbers:

- A key is an `SDL_Scancode` name such as `W`, `Space`, `Left Shift` or `Keypad 7`. Scancodes are physical positions, so a layout change (AZERTY, for example) does not move the binding. `none` means unbound. A name the game cannot read means the action's default key.
- A pad input is an `SDL_GamepadButton` name from `runtime/ui/padbind.h` (`south`, `east`, `west`, `north`, `back`, `start`, `leftstick`, `rightstick`, `leftshoulder`, `rightshoulder`, `dpup`, `dpdown`, `dpleft`, `dpright`, `misc1`, `touchpad`), or `lefttrigger`, `righttrigger`, or `none`. A name the game cannot read means the action's default input.

The mouse buttons are written the other way round from the keys and pads: the button is the name on the left, the action is the value. There are five buttons and many actions, and a button has exactly one, so there is nothing to resolve. The launcher says so in a comment above each block of `keyboard.ini`.

- A button is `left`, `right`, `middle`, `x1` or `x2` (the two side buttons), as in `mousebind_middle = cross`.
- A value is `cross`, `circle`, `square`, `triangle`, `l`, `r`, `up`, `down`, `left`, `right` or `none`. Movement, `start` and `select` cannot be given to a button. Two buttons may have the same action.
- A missing line takes its default: `left` is `r`, `right` is `l`, the other three are `none`.

An action that is missing from a file takes its default. When two actions claim the same input, the first in the order above keeps it and the later one is unbound.

The launcher treats a line with an unusable key or button the same way: only that action takes the standard one (or is left unbound when another action has it), one log line says which, and the file is written again. Comments and keys the launcher does not know are written back at the end of the file. A file with a line that is not `key = value`, or with one input on two actions, is still set aside as `.bad`.

## What the game does with them

- Keyboard: `kbscan_<action>` is resolved with `SDL_GetScancodeFromName` and matched against the event's `scancode`.
- Mouse buttons: `mousebind_<button>` applies only while the game holds the mouse (Mouse look on, the F10 menu closed, Alt not held). Without it, a left click touches the front panel and a right click the rear one, whatever the lines say. While a swipe or a two-finger turn is asked for, the left button does that and not its action. `none` takes away the action only, not these touches. The wheel cannot be bound.
- Host keys: F1, F2, F3, F5, F7, F10, F12 and Esc belong to the game's own menu and shortcuts. If `keyboard.ini` names one, that action is left unbound. The same keys are refused by the F10 page when no map is in use. F4 (FSR) and F8 (mouse aim) are shortcuts of the game too: the launcher refuses them for a new binding, and keeps a file that already names one (both things then happen on that key). The same goes for Alt, which frees the mouse cursor while the game runs.
- Pads: when a pad opens (`SDL_EVENT_GAMEPAD_ADDED`) the game loads `<guid>.ini`, or `default.ini`. When the pad in use is unplugged, another pad that is still connected takes over, with its own profile.
- Anything unusable (an unreadable line, an unknown name, a host key, a duplicate) is written once to the game's log as `input map: <file>: <what>`, and that action takes its default.
- The files are read again when the F10 menu closes and when a pad opens; they are not watched.

## Defaults (no file, or a file without the key)

SDL's gamepad buttons are positional: `south` is the bottom face button on every brand. That is why Xbox (A, B), PlayStation (Cross, Circle) and Switch Pro (B, A) need the same file: the bottom button is Cross and the right button is Circle on all of them. Only the label printed on the button differs, so the launcher shows each pad's own label and writes the same SDL names. A Generic pad (one SDL cannot name a family for) gets its own file only after the launcher's set-up steps (Confirm, Cancel, L, R and both sticks); until then it uses `default.ini`.

| Action | Default | Action | Default |
|---|---|---|---|
| `cross` | `south` | `up` | `dpup` |
| `circle` | `east` | `down` | `dpdown` |
| `square` | `west` | `left` | `dpleft` |
| `triangle` | `north` | `right` | `dpright` |
| `l` | `leftshoulder` | `start` | `start` |
| `r` | `rightshoulder` | `select` | `back` |
| `l2` | `lefttrigger` | `l3` | `leftstick` |
| `r2` | `righttrigger` | `r3` | `rightstick` |

### L, R and the F10 setting

The F10 menu's *L and R buttons* (`shoulder_buttons`) and the launcher share one choice for `l`, `r`, `l2` and `r2`:

- F10 never touched: the launcher writes its preset for the four (L and R on the bumpers).
- F10 set (in the game's own `settings.ini`, else the shared one) and none of the four bound in the launcher: the profile leaves the four lines out, so the F10 setting decides. The launcher shows *from the F10 setting*.
- Any of the four bound in the launcher (or a generic controller set up): all four are written, with `shoulders = custom` (a line the game ignores). The launcher shows *overriding the F10 setting*. **Reset this profile** also takes `shoulder_buttons` out of `settings.ini`, so the four are the launcher's preset again.

A change made in F10 reaches a profile that still names the four lines at the next Play.

### F10's input options in the launcher

The launcher's Controls page edits the same `settings.ini` lines as F10. It stores no copy of its own.

| Page | Row | Key | Values |
|---|---|---|---|
| Keyboard | Play with | `input_mode` | `auto`, `pad`, `kbm` |
| Keyboard | Mouse look | `mouse_look` | `1`, `0` |
| Keyboard | Mouse aim | `raw_look` | `1` direct, `0` stick |
| Keyboard | Mouse sensitivity | `mouse_sens` | `0.1` to `5.0` |
| Keyboard | Invert vertical look | `mouse_invert` | `1`, `0` |
| Controller | L and R buttons | `shoulder_buttons` | `triggers`, `bumpers` |

- The game's own `settings.ini` wins over the shared one, so a key it names is written there, and in the shared file too if that one names it. Any other key goes to the shared file.
- Only the value of the line that counts is changed, or one line is added. The rest of the file is left as it is.
- Nothing is written while a `game_host.exe` is running: the game saves the same files. When one starts with the page open, the rows are read again and lock.
- Before the first change to a `settings.ini` that exists, the launcher copies it to `settings.ini.bak` beside it, and never writes over that copy. To go back, close the game and copy it over `settings.ini`.
- Line endings, a BOM and bytes that are not ASCII stay as they were. A file saved as UTF-16 is refused, and the page says so.
- The six keys are shared by every Project Nativ game, unless a game's own file names one.
- **Reset this profile** and **Reset all** take the page's keys out of both files, and the dialog says so. Nothing is reset while the game is open.
- The game's own save rewrites the whole file, so comments and blank lines do not survive a change made in F10.

L and R are the bumpers, as the game's own tables have them (L1, R1 on the PS3; L, R on the Vita). The triggers are the touch cursor's pair (`l2`, `r2`). The launcher writes these defaults into every profile it creates. Without any file the game uses its own default, which puts L and R on the triggers instead (`runtime/ui/padbind.h`).

Keyboard defaults: `W` `S` `A` `D` move, `Space` Cross, `C` Circle, `F` Square, `E` Triangle, `Q` L, `R` R, `Return` Start, `Tab` Select, arrow keys the D-pad. Mouse defaults: left button R, right button L.

## Changing the format

The format above is version 1. A change to a key name, a value or the folder needs a new version number in the first comment line and a note in `DECISIONS.md`, because both the launcher and the patched game read it. Added lines keep version 1: the `mousebind_` lines (D80) are one such case, as a game without them ignores them and a file without them has the defaults.
