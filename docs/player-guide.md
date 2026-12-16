# Player guide

## Before you play
- One instance at a time: close `tools\runner.ps1` first (Ctrl+C, or create `jobs\STOP`).
- The game opens in a window, on the current play build (`jogar.bat`, or `tools\phase2_play_manual.ps1`).

## Keyboard and mouse
| Action | Key |
|---|---|
| D-pad | Arrow keys |
| Left / right stick | W A S D / mouse |
| Cross / Circle / Square / Triangle | Space / C / F / E |
| L / R | Q / R, or mouse buttons |
| Start / Select | Enter / Tab |
| Front touch | Alt + click or drag |
| Rear touch | Right mouse button, same way |
| **Binocucom** (tap on its icon) | **F3** |
| Debug / settings menu | F10 or Esc |
| On-screen stats | F1 (cycles: off, FPS, full) |
| Render scale 1x-6x | F2 |
| Mark the log and keep the last 180 frames | F5 |
| Bug mark: screenshot of the frame and a save copy | F11 |
| Capture one frame | F12 |

## Controller
PlayStation / Xbox mapping on the *Controls* page of the F10 menu. Gyro on DualShock 4 / DualSense; R3 recentres it. L3 also opens the Binocucom.

## Saves
They live in `%LOCALAPPDATA%\ProjectNativ\Nativ\library\decrypted\PCSA00068\recomp\fs\savedata0`.
`phase2_play_manual.ps1` backs that folder up at start and copies every save the game writes to `out\saves\manual_<stamp>\`.

## Known issues
A hard-edged rectangle near Sly in some rooms (see [RENDER_NOTES.md](RENDER_NOTES.md)), lamp glow slightly off, PSN / Cross-Save menus answering as offline. See also the [FAQ](FAQ.md).
