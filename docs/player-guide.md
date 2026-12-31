# Player guide

## Before you play
- One instance at a time: close `tools\runner.ps1` first (Ctrl+C, or create `jobs\STOP`).
- The game opens in a window, on the current play build (Play in the launcher, or `tools\phase2_play_manual.ps1`).

## How long the install takes
The launcher says "about 30 to 40 minutes" for the first install. It was measured at 28 minutes on a desktop PC and 36 minutes on a laptop, so treat it as a guide, not a promise. A rebuild reuses earlier work and is usually much faster (about 7 minutes on the desktop PC). The install is heavy work for your processor and memory, so a few things change the time:

- **Power mode (laptops).** Plug the laptop in and pick a performance power mode. On battery, or in a battery-saver mode, the processor is slowed down on purpose and the install takes noticeably longer.
- **Memory (RAM).** If your PC is short of free memory, Windows moves data to the disk, which is much slower. Close browsers, games and other big programs while the install runs. The project has not measured a minimum amount of RAM.
- **Other programs.** You can keep using your PC, but anything heavy running at the same time makes the install slower.

The progress bar is based on the same two installs. The longest step is the last one, "compiling the game": about 20 minutes on the desktop PC. On a slower PC the bar slows down near the end of a step. Look at the CPU use in Task Manager before you cancel: if it is busy, the install is still working.

## Updates and antivirus warnings
The launcher is not signed, so Microsoft Defender or SmartScreen may warn about it or quarantine `ChronoVan.exe`. Download it only from the [releases page](https://github.com/gotolouco/ChronoVan/releases), which lists two SHA-256 values: check the zip's after downloading, and `ChronoVan.exe`'s before you restore a quarantined one.

From v0.3.1 on, the launcher can update itself (beta): press **Update to vX** when it appears, then confirm. **Settings** has **Roll back to vX**, **Update from a zip** and a switch for the check. If your build is older than the game's patches, the launcher says so and Play waits until you press **Rebuild**. From v0.3.3 on this also works after you update by hand. v0.3 and older are updated by hand: extract the new zip over your folder.

## Frame rate, language and button prompts
In the launcher, **Settings > Game**, with the game closed:
- **Frame rate**: 30 is the original. 60 to 240 set the most frames a second; **Uncapped** sets no limit. A PC that cannot reach the limit runs as fast as it can, at the right game speed. Above 60 the picture can tear on AMD graphics cards.
- **VSync above 60 FPS**: stops that tearing, and can lower the frame rate. Off by default.
- **Language**: English, French, Spanish (Latin America) or Portuguese (Brazil), for text, voices and subtitles. **Automatic** follows Windows, and is English when Windows uses another language.
- **Button prompts**: the buttons shown in the game's messages. **Automatic** follows the keyboard or the controller while you play; the other two keep one style. A change applies the next time you press Play.

## Keyboard and mouse
| Action | Key |
|---|---|
| D-pad | Arrow keys |
| Left / right stick | W A S D / mouse |
| Cross / Circle / Square / Triangle | Space / C / F / E |
| L / R | Q / R; while the mouse looks, also the right / left mouse button (as it comes; see below) |
| Start / Select | Enter / Tab |
| Front touch | Alt + click or drag |
| Rear touch | Alt + right click or drag |
| **Binocucom** (tap on its icon) | **F3** |
| Debug / settings menu | F10 or Esc |
| On-screen stats | F1 (cycles: off, FPS, full) |
| Render scale 1x-6x | F2 |
| Mark the log and keep the last 180 frames | F5 |
| Bug mark: screenshot of the frame and a save copy | F11 |
| Capture one frame | F12 |
| Smoothing (FSR) off and on | F4 |
| Mouse aim: Direct or Stick | F8 |

**Mouse buttons.** As it comes, the left button is R and the right button is L. In the launcher, **Settings > Keyboard and controllers > Keyboard > Mouse buttons** gives the left, right, middle and two side buttons one action each (Cross, Circle, Square, Triangle, L, R, a D-pad direction, or None). This works only while the game holds the mouse: Mouse look on and Alt not held. Alt + click still touches, and swipe or turn prompts still use the left button, whatever you choose, None included. The wheel cannot be bound. The F10 menu does not show the mouse buttons.

**Bentley's hacking game.** The mouse moves the green aim mark. Hold the left button to fire at it. A wall between the ship and the mark stops the mark.

Alt frees the mouse cursor while the game runs. F1 to F5, F7, F8, F10, F12, Alt and Esc belong to the game, so the launcher does not assign them to anything else.

## Controller
Keys and buttons are changed in the launcher: **Settings > Keyboard and controllers**. Start and Select are fixed, and so are a controller's sticks, L3 and R3. The F10 menu's *Controls* page shows the bindings but does not change them, with one exception: **L and R buttons** (Triggers or Bumpers). A choice made there is used, at the latest from the next time you press Play, until you bind L, R, L2 or R2 in the launcher; from then on the launcher's bindings are used. Resetting to the standard layout hands the choice back to F10. **L and R buttons** (on a controller's page) and the mouse options (play with, mouse look, mouse aim, sensitivity, invert; on the keyboard's page) can also be changed in the launcher, with the game closed. They are the same settings as F10's, not a second copy. Project Nativ shares them between its games, so changing one, here or in F10, changes it in every Nativ game on this PC ([FAQ](FAQ.md#do-the-mouse-options-affect-other-games)).

Gyro on DualShock 4 / DualSense; R3 recentres it. L3 also opens the Binocucom.

## What each control does
The first two columns are the game's own tables (PlayStation Vita and PlayStation 3). The others are the standard layout of this port, the one the launcher starts every profile with. SDL names the face buttons by position, so the bottom button is the jump button on every pad: A on Xbox, Cross on PlayStation, B on a Switch Pro.

| In the game (Sly) | PS Vita | PS3 | Keyboard and mouse | PlayStation 4 / 5 | Xbox | Switch Pro |
|---|---|---|---|---|---|---|
| Move | Left stick or D-pad | Left stick or D-pad | W A S D or arrow keys | Left stick or D-pad | Left stick or D-pad | Left stick or D-pad |
| Camera | Right stick | Right stick | Mouse | Right stick | Right stick | Right stick |
| Jump (press again for the double jump) | Cross | Cross | Space | Cross | A | B |
| Swing the cane | Square | Square | F | Square | X | Y |
| Interact, pickpocket, ninja spire jump | Circle | Circle | C | Circle | B | A |
| Special attack (hold) | Triangle | Triangle | E | Triangle | Y | X |
| Run, paraglide (hold) | R | R1 | R, or the left mouse button* | R1 | RB | R |
| Smoke bomb, costume menu | L | L1 / L2 | Q, or the right mouse button* | L1 | LB | L |
| Binocucom | Touch screen icon | R3 | F3 | L3 | Left stick click | Left stick click |
| Pause | Start | Start | Enter | Options | Menu | + |
| Map and status | Select | Select | Tab | Share | View | - |

\* As it comes; see **Mouse buttons** above.

The Vita's compass and waypoint are on its rear touchpad (L3 on the PS3). With a mouse, the front touch is Alt + click and the rear touch is Alt + right click. L2 and R2 on a pad move the touch cursor.

## Saves
They live in `%LOCALAPPDATA%\ProjectNativ\Nativ\library\decrypted\PCSA00068\recomp\fs\savedata0`.
`phase2_play_manual.ps1` backs that folder up at start and copies every save the game writes to `out\saves\manual_<stamp>\`.

## Known issues
PSN / Cross-Save menus answering as offline. See also the [FAQ](FAQ.md).
