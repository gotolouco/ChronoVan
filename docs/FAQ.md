# ChronoVan — FAQ

### Does ChronoVan contain the game?
No. No executables, assets, audio, screenshots, saves, licences or firmware are here, and `.gitignore` blocks them.
You need your own copy.

### Which files do I need?
1. The PCSA00068 (USA, version 1.00) PKG of your own purchase.
2. Its licence: a 512-byte NoNpDrm RIF with the matching content ID. Nativ accepts it without renaming.
3. `PSVUPDAT.PUP`, the PS Vita firmware update file (3.74 tested).

Other regions or versions are untested. See [BUILDING.md](BUILDING.md).

### Do I need MSVC, CMake or clang installed?
No. On Windows Nativ builds only with its bundled llvm-mingw toolchain (`tools\nativ\toolchain\`).

### Where are my saves?
In Nativ's library, not in this folder:
`%LOCALAPPDATA%\ProjectNativ\Nativ\library\decrypted\PCSA00068\recomp\fs\savedata0`.
Headless test runs use `...\recomp\test_win\fs\savedata0` and start from a fresh copy each time.
`phase2_play_manual.ps1` backs the live folder up to `out\saves\live_backup_<stamp>` at start, and copies every
save the game writes to `out\saves\manual_<stamp>\`. All of `out\` stays local.

### How fast does it run?
At the game's own 30 FPS until you pick another limit in **Settings > Game > Frame rate**: 60, 90, 120, 144, 165, 240 or
Uncapped. On the main test PC (Ryzen 5 5500 + Radeon RX 7600), 120 and 144 hold in light scenes and heavy scenes drop to about
100 to 130. Above 60 the picture can tear on AMD graphics cards. F2 raises render scale at GPU cost.

### The Binocucom does not open when I click its icon.
Use **F3** (keyboard) or **L3** (controller). It taps the icon's centre on the front panel. If your layout differs,
set `RECOMP_TOUCH_HOTKEY=x,y` (1920x1088 panel coordinates).

### Some menus say I am offline / Cross-Save is unavailable.
Expected. PSN (`SceNpTus`, content rating) and AR camera features are stubbed; the game shows its own offline
dialogs and carries on.

### Known visual issues
- A hard-edged translucent or dark rectangle can appear near Sly in some rooms (suspected blob-shadow pass). Under
  investigation; see [RENDER_NOTES.md](RENDER_NOTES.md).
- Light glow around lamps and windows may be slightly off in strength (its F32M input reads zero).
- Two identical runs are not pixel-identical even on the fixed clock, so tiny shimmer between runs is not a bug.

### How do I update ChronoVan?
From v0.3.1 on, the launcher shows **Update to vX (beta)** when there is a newer release. It downloads the release,
checks its SHA-256, replaces its own files and starts again. Your saves, builds, logs and chosen files stay. If the
update changed the game's patches, the launcher says so and **Play** stays off until you press **Rebuild** (from v0.3.3
on, also when you update by hand). Settings has **Roll back to vX**.
From v0.3 or older, download the new zip once by hand. More: [LIMITATIONS.md](LIMITATIONS.md#the-updater-beta).

### Do the mouse options affect other games?
Yes. **Play with**, the mouse options and **L and R buttons** live in Project Nativ's shared `settings.ini`
(`%APPDATA%\ProjectNativ\Nativ\`), so a change made in the launcher or in F10 reaches every Project Nativ game on this PC,
unless a game's own `settings.ini` names that option. Before its first change the launcher copies the file to
`settings.ini.bak` beside it. To go back, close the game and copy that file over `settings.ini`; this takes every Nativ
game back to the copy.

### The game window closed by itself.
Read `...\recomp\session.log` (or `logs\40_play_manual_<stamp>.log`). A "missed function" line means the analysis
needs a reseed: run `tools\phase2_reseed.ps1`.

If the game closes with exit code 2 and the launcher shows an address, it reached code the build does not have: press
**Copy address** and send it with a problem report. How it is fixed:
[LIMITATIONS.md](LIMITATIONS.md#a-function-the-analysis-missed-exit-code-2).

### Can I run the job runner and play at the same time?
No. One `game_host.exe` at a time; stop `tools\runner.ps1` (Ctrl+C or create `jobs\STOP`) first.
