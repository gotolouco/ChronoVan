# Button prompt glyphs

The button pictures in the game's prompts, and how another set can take their place. The sheets were measured on 2026-12-26 in the player's own files; this page has numbers and names only, and no picture of the game.

Part of v0.4.0, in the play build: `patches/prompt_glyphs`, the art in `assets/launcher/ui/prompts`, the option in the launcher. Decisions D91 and D92.

## How the game draws a prompt

1. A text names a button: `$BUTTON_X $STR_HOVER`. Every language uses the same names.
2. `GUI/Strings_*.str` turns the name into one character in the private range used by the button fonts: `BUTTON_X` is `1008`. Some names stand for another one: `BUTTON_INTERACT` is `BUTTON_CIRCLE`.
3. The character belongs to one of five font pages (`Scripts/UI/Common.xmb`), each with a picture and a map. The picture the GPU reads is the copy in `GUI/GUI_Common.san`: UBC3 (`0x87000000`), swizzled, one level, no palette. The `.tga` next to it is the source of the same picture.
4. The map is a `.bmp` the game reads when the page loads (`0x8131e2d6`): green is a cell's outline, red the outline of its further frames, blue the baseline. Cells are numbered from the page's first character, baseline by baseline, left to right.
5. Drawing a character (`0x81320c9e`) hands the shader the cell's x, y, width and height in texels, the number of frames and the current frame.

## The contract

- **The sheet keeps its shape.** The game asks for texels of a 256 x 256 or 1024 x 256 sheet and gets its cells from its own map, so a replacement is the same sheet with the same cells. A sheet of two or four times the size should also work, as long as every cell scales with it: the shader's coordinates are expected to be fractions of the sheet.
- **A cell is its outline's outside.** The numbers below include the outline's own texel. The game's pictures leave two clear texels on nearly every side of a cell (one in a few animated ones). New ones keep two, so that filtering never reads the next cell.
- **Frame n is n widths to the right** of the first one, the same size and on the same row. All frames of a cell must be drawn, or the prompt flickers between two styles.
- The label's own settings choose the current frame (loop, hold or ping-pong). A replacement cannot change the number of frames.
- The width of a cell is also the space the character takes in the line, so a picture cannot be wider than its cell.

## The five sheets

| Sheet | Size | Cells | Frames | First character |
|---|---|---|---|---|
| `FontButtons_PS3_01` | 256 x 256 | 19 | 19 | `1000` |
| `FontButtons_PS3_02` | 1024 x 256 | 2 | 7 | `1100` |
| `FontButtonsAnimation_PS3_01` | 256 x 256 | 7 | 14 | `1200` |
| `FontButtonsAnimation_PS3_02` | 256 x 256 | 13 | 53 | `1300` |
| `FontButtonsAnimation_PS3_03` | 256 x 256 | 9 | 20 | `1400` |

50 cells and 113 frames in all. Cross is two cells: `1008`, one frame, and `1202`, two frames (up, pressed).

x, y: the top left corner. Rise: rows from the top of the cell to the baseline.

| Character | Name | x, y | Size | Rise | Frames |
|---|---|---|---|---|---|
| `1000` | D-pad, none lit (no name found) | 5, 4 | 50 x 50 | 34 | 1 |
| `1001` | BUTTON_UP | 56, 4 | 49 x 50 | 34 | 1 |
| `1002` | BUTTON_DOWN | 106, 4 | 49 x 50 | 34 | 1 |
| `1003` | BUTTON_LEFT (see below) | 156, 4 | 49 x 50 | 34 | 1 |
| `1004` | BUTTON_RIGHT (see below) | 206, 4 | 49 x 50 | 34 | 1 |
| `1005` | BUTTON_TRIANGLE | 20, 55 | 49 x 48 | 33 | 1 |
| `1006` | BUTTON_SQUARE | 76, 55 | 49 x 48 | 33 | 1 |
| `1007` | BUTTON_CIRCLE | 132, 55 | 49 x 48 | 33 | 1 |
| `1008` | BUTTON_X | 189, 55 | 49 x 48 | 33 | 1 |
| `1009` | BUTTON_LTRIG1 | 3, 105 | 88 x 47 | 33 | 1 |
| `100A` | BUTTON_LTRIG2 | 94, 104 | 67 x 51 | 34 | 1 |
| `100B` | BUTTON_RTRIG1 | 164, 105 | 88 x 47 | 33 | 1 |
| `100C` | BUTTON_RTRIG2 | 5, 158 | 67 x 50 | 30 | 1 |
| `100D` | BUTTON_LSTICK, BUTTON_LTRIG3 | 74, 157 | 48 x 46 | 31 | 1 |
| `100E` | BUTTON_RSTICK, BUTTON_RTRIG3 | 124, 157 | 48 x 46 | 31 | 1 |
| `100F` | BUTTON_START | 3, 213 | 60 x 39 | 36 | 1 |
| `1010` | BUTTON_SELECT | 71, 211 | 62 x 41 | 38 | 1 |
| `1011` | BUTTON_PS | 141, 210 | 44 x 43 | 39 | 1 |
| `1012` | alarm clock, not a button | 194, 210 | 51 x 45 | 39 | 1 |
| `1100` | BUTTON_TILT | 17, 20 | 92 x 59 | 43 | 5 |
| `1101` | pad shaken (no name found) | 521, 20 | 92 x 59 | 43 | 2 |
| `1200` | BUTTON_CIRCLE_ANIM | 10, 12 | 58 x 42 | 37 | 2 |
| `1201` | BUTTON_SQUARE_ANIM | 133, 12 | 58 x 42 | 37 | 2 |
| `1202` | BUTTON_X_ANIM | 9, 61 | 58 x 42 | 38 | 2 |
| `1203` | BUTTON_TRIANGLE_ANIM | 132, 61 | 58 x 42 | 38 | 2 |
| `1204` | BUTTON_L1_ANIM | 4, 108 | 96 x 45 | 41 | 2 |
| `1205` | BUTTON_R1_ANIM | 3, 158 | 96 x 45 | 41 | 2 |
| `1206` | BUTTON_L2_ANIM | 3, 207 | 76 x 45 | 42 | 2 |
| `1300` | LSTICK_UD_ANIM | 2, 6 | 31 x 32 | 25 | 4 |
| `1301` | RSTICK_UD_ANIM | 129, 6 | 31 x 32 | 25 | 4 |
| `1302` | LSTICK_LR_ANIM | 2, 39 | 31 x 30 | 24 | 4 |
| `1303` | RSTICK_LR_ANIM | 129, 39 | 31 x 30 | 24 | 4 |
| `1304` | LSTICK_CIRCLE_ANIM | 2, 71 | 31 x 32 | 24 | 7 |
| `1305` | RSTICK_CIRCLE_ANIM | 2, 104 | 31 x 32 | 23 | 7 |
| `1306` | GENERICSTICK_CIRCLE_ANIM | 2, 137 | 31 x 32 | 22 | 7 |
| `1307` | empty | 11, 180 | 8 x 12 | 11 | 4 |
| `1308` | BUTTON_R3_ANIM | 128, 170 | 31 x 28 | 21 | 2 |
| `1309` | BUTTON_L3_ANIM | 191, 170 | 31 x 28 | 21 | 2 |
| `130A` | empty | 11, 212 | 8 x 12 | 11 | 4 |
| `130B` | left stick up (no name found) | 128, 199 | 30 x 36 | 24 | 2 |
| `130C` | left stick down (no name found) | 190, 199 | 30 x 36 | 24 | 2 |
| `1400` | ICON_CURSOR, not a button | 3, 2 | 21 x 35 | 29 | 2 |
| `1401` | left stick up (no name found) | 46, 5 | 29 x 34 | 26 | 2 |
| `1402` | left stick down (no name found) | 128, 6 | 29 x 34 | 25 | 2 |
| `1403` | BUTTON_R2_ANIM | 3, 41 | 76 x 45 | 40 | 2 |
| `1404` | BUTTON_UP_ANIM | 157, 41 | 49 x 49 | 40 | 2 |
| `1405` | BUTTON_DOWN_ANIM | 4, 91 | 48 x 49 | 40 | 2 |
| `1406` | BUTTON_RIGHT_ANIM | 125, 91 | 48 x 49 | 40 | 2 |
| `1407` | BUTTON_LEFT_ANIM | 5, 141 | 48 x 49 | 40 | 2 |
| `1408` | D-pad left and right (no name found) | 5, 191 | 48 x 48 | 40 | 4 |

Found while measuring:

- `BUTTON_LEFT` shows a D-pad with its right arm lit and `BUTTON_RIGHT` one with its left arm lit. The animated ones are right. It is the game's own mix-up. New glyphs go by the name, not by the picture.
- `100D` is both the left stick and L3, `100E` both the right stick and R3. A picture cannot tell "move the stick" from "press it", so those texts ("Press ... to display the compass") are a known limit: see the end.
- The buttons to press fast ("Mash", as under the rats in the Paris prologue) and those of the dance game are models, not text: `ButtonCircle`, `ButtonSquare`, `ButtonTriangle`, `ButtonX`, `ButtonCircleSquare` and `ButtonR1`, with their own Intro, Idle, Mash and Outro animations. The four round ones share the picture of their faces, `DanceMenuFace_C_VITA`: 256 x 256, UBC1, nine levels, four cells of 128 x 128 (Cross and Circle above, Square and Triangle below). The shoulder plates are `ButtonL1_C_VITA` and `ButtonR1_C_VITA`, 128 x 64.
- The `PSP2*_C` pictures of the gadget buttons (`export/Levels/UI/Buttons/Maps`) are not in the fonts either. They keep the game's art.

## Glyphs, not words

The usual cell is 48 x 48, so a glyph is one sign. A letter is used only for a key that is a letter.

The signs are PNG files, 128 x 128, in `assets/launcher/ui/prompts/`: white on nothing, or a whole picture for the mouse. All of them were drawn for this project (letters from the launcher's own font, Truculenta, OFL). The key cap under a sign, up or pressed, is drawn by the runtime to fit the cell. To change a sign, change its file: no build is needed.

| Kind | Files |
|---|---|
| Letters, digits | `a` to `z`, `0` to `9`; keypad `kp_0` to `kp_9`, with a dot in the corner |
| Punctuation, letters of other layouts | `u` and the character's code: `u002c` is the comma, `u00e7` the cedilla |
| Other keypad keys | `kp_plus`, `kp_minus`, `kp_multiply`, `kp_divide`, `kp_period`, `kp_enter` |
| Named keys | `space`, `enter`, `tab`, `backspace`, `shift`, `ctrl`, `capslock`, `insert`, `delete`, `home`, `end`, `pageup`, `pagedown`. Left and right Shift and Ctrl look the same |
| Arrow keys | `up`, `down`, `left`, `right` (the D-pad's default keys) |
| Function keys | `f3`, `f4`, `f6`, `f8`, `f9`, `f11`; the others belong to the runtime |
| Mouse buttons | `mouse_left`, `mouse_right`, `mouse_middle`, `mouse_x1`, `mouse_x2`: the button lit |
| Mouse movement | `mouse_move`, and `mouse_move_up`, `_down`, `_left`, `_right` with that arrow lit |
| Nothing bound | `none`, a dash |
| Xbox controllers | `pad_a`, `pad_b`, `pad_x`, `pad_y`, `pad_lb`, `pad_rb`, `pad_lt`, `pad_rt`, `pad_view`, `pad_menu` |

What each prompt shows on the keyboard:

- **A button.** The mouse button bound to it, read from `mousebind_*`, when Mouse look is on. Nothing assumes that the left button is R; with two buttons on one action, the first of left, right, middle, side 1, side 2. Without one, its key. With neither, the dash: the game's picture would name a button that does nothing.
- **The left stick.** Four small key caps in the shape of W A S D, with an arrow on each. In the animated cells the one for that frame's direction is lit. Arrows and not the letters bound, so that the sign reads at any size. The D-pad shows one arrow key a direction, at full size.
- **The right stick.** The mouse with four arrows.
- **R3, animated.** F3, which opens the Binocucom on the keyboard.
- **L2, R2, L3, the tilting controller, PS.** The game's own picture: they have no key of their own.

On an Xbox controller, a button shows the label of the input it is bound to in the launcher. The D-pad, the sticks, L2 and R2 keep the game's picture. Every other controller keeps all of them.

A sign with no file keeps the game's picture, and the log names it once.

## Which style, and when

**Settings > Game > Button prompts** in the launcher, `prompt_style` in the game's `settings.ini`:

- `auto` (the default) follows the device last used. It changes during play, in the same moment as the runtime's own switch between controller and keyboard.
- `pad` and `keyboard` stay on that style. `pad` means the controller in use: Xbox labels on an Xbox one, the game's pictures on others.
- `settings.ini` is read when the game starts, so a change applies the next time the player presses Play. The launcher says so under the options.
- The bindings follow the rule in [INPUT_MAP.md](INPUT_MAP.md): read at the start, when the F10 menu closes and when a pad opens. The prompts change with them.

`RECOMP_PROMPT_STYLE` (the same three words) wins over the file. `RECOMP_PROMPT_ART` is the folder of the signs; `tools\phase2_play_manual.ps1` sets it. Without it nothing here runs and every prompt is the game's own.

## How the sheet is replaced

`patches/prompt_glyphs` changes the copy of a sheet that goes to the GPU, never the game's memory or files.

- A sheet is known by a hash of its blocks without their two colours, not by its address: the alpha half of UBC3, the indices of UBC1. The colour half is not what the file has: as it loads a UBC1, UBC2 or UBC3 texture, the game raises its colours to 1 / 1.5 (`0x8135d68a`, with the gain at `0x8183a654`). A first build hashed all the bytes and recognised no sheet (2026-12-26). New glyphs get the same brightening.
- The sheet goes up four times as large (1024 x 1024), because a sign in a cell of 31 texels does not read at the sheet's own size. The cells that keep the game's picture are enlarged as the sampler would.
- When the device or a binding changes, a sheet is drawn again at the next draw that needs it: about 25 ms each, once.
- The faces of the models go up at their own size, with the sign on a clean face. Every replaced texture gets its smaller levels, so that it does not shimmer when drawn small.
- With the game's own pictures in use, a sheet goes up untouched.
- `FontButtons_PS3_02`, the tilting controller, is never replaced.

Checked away from the game: the four sheets and the three model textures are recognised in the game's data with the colours changed as the game does (the game's own code for that, run in an emulator, leaves the alpha and the indices alone); no texel changes outside the listed cells; no two cells overlap; no ink touches a cell's edge; the bindings tried got their sign, the dash or the game's own.

Played on Windows on 2026-12-26, with the prototype that had only the space bar: the still glyph shows, and it follows the keyboard and the controller. On 2026-12-27 the full set ran in the play build; the button of the Paris prologue's rats was still the game's, which is how the models above were found. The build made after that draws them: its log has the line for `DanceMenuFace_C_VITA`, with the keyboard. **The full set has not been played with a controller yet.**

The log has a line `prompts: <sheet> drawn for the keyboard, <n> frames, <ms>` each time a sheet is drawn.

## Known limits

- `100D` and `100E` cannot tell a stick from L3 and R3, so "Press ... to display the compass" shows the movement keys on the keyboard.
- On a PlayStation or other controller, a button bound elsewhere in the launcher still shows its standard picture.
- The pictures that are not in these fonts (see "Found while measuring") keep the game's art.
