# Changelog

All notable changes to ChronoVan. Dates are in America/Sao_Paulo time. Build hashes are printed by `tools\build.ps1`.

## [v0.4.0] - 26/12/31

**From v0.3.3, the game must be built again:** `patches/frame_rates` is new and the pack changed. The launcher says so and keeps Play off until you press **Rebuild**. It took about 11 minutes on the main desktop PC.

### Added
- **Settings > Game > Frame rate** in the launcher: 30 (the original, and the default), 60, 90, 120, 144, 165, 240 or Uncapped. The same choice is in the game's F10 menu, where it applies at once (D84). Above 60 the picture can tear on AMD graphics cards.
- **Settings > Game > Language** in the launcher: English, French, Spanish (Latin America) and Portuguese (Brazil), the languages of this release, for text, voices and subtitles (D85).
- **Settings > Game > VSync above 60 FPS** in the launcher, off by default: stops that tearing, and can lower the frame rate (D86).
- The buttons in the game's messages are the ones you press: your keys and mouse buttons on the keyboard, A, B, X and Y on an Xbox controller. They change while you play. **Settings > Game > Button prompts** keeps one style (D92).
- New Year: fireworks, falling tinsel, pennants and a greeting in the launcher from midnight on 1 January to 6 January, by the PC's clock. **Settings > Animations** turns them off (D93).

### Changed
- The language is **Automatic** until you pick one: the game starts in Windows' language when it has it, no longer always in English.
- The launcher's Christmas look now ends at midnight on 31 December, when the New Year one takes over.

### Fixed
- Bentley's hacking game with the mouse: the green aim mark goes where the mouse points, and holding the left button fires at it (#22, D88).
- The mouse as the camera answers to slow movements, which the game used to ignore, and to slanted ones without bending them (D88). It can feel faster: **Mouse sensitivity** is on the launcher's Controls page.
- **Reset this profile** and **Reset all** also reset the options on the same page: Play with, the mouse options, and L and R buttons (#15, #16, D89).
- The launcher keeps comments and lines it does not know in the profile files (#20, D89).
- One of the game's threads kept a whole processor core busy all the time on Windows (D87).

## [v0.3.3] - 26/12/25

**From v0.3.2, the game must be built again:** the mouse buttons changed `patches/input_map`. The launcher says so and keeps Play off until you press **Rebuild** (about 7 minutes on a desktop PC), however you updated.

### Added
- Mouse buttons can be set in the launcher: left, right, middle and the two side buttons, one action each, on the keyboard's page. Left R and right L stay the defaults (D80). Rolling back to v0.3.2 loses your choices (#20).
- The launcher asks for a **Rebuild** when your build was made from other files in `patches/` or `overrides/` than the ones in the folder, also after an update by hand. A build made before this version counts as old (D82).

### Changed
- The F10 menu no longer says which mouse button L and R are on: they can be changed now. The player guide has it.

## [v0.3.2] - 26/12/25

**From v0.3.1, no rebuild is needed:** nothing in `patches/` or `overrides/` changed.

Not yet tried on real hardware: a DualShock 3, and the set-up steps for an unrecognised controller.

### Added
- The launcher's Controls page sets the F10 input options: play with, mouse look, mouse aim, mouse sensitivity and invert vertical look on the keyboard's page, **L and R buttons** on a controller's page. They are the same settings as F10's, and can be changed only with the game closed. Before its first change to a `settings.ini`, the launcher keeps a copy of it as `settings.ini.bak` (D79).
- Christmas: falling snow and a string of lights from 20 December to 6 January, by the PC's clock. **Settings > Animations** turns them off.

### Changed
- **L and R may move.** If you picked Triggers or Bumpers under **F10 > Controls > L and R buttons** and nothing changed, that choice takes effect the next time you press Play. It does not if you bound L, R, L2 or R2 in the launcher. If you never used that row, nothing changes.

### Fixed
- The F10 menu's **L and R buttons** choice had no effect on a game started from the launcher. It now applies until you bind L, R, L2 or R2 in the launcher (D78).
- Controller setup: one trigger pull counted as several presses, and a button given to two steps silently left the first one with none. It now counts once, and asks.
- A keyboard or controller profile with one unusable line was set aside as a whole. Only that line is dropped now.
- The DualShock 3 mapping file the launcher writes was ignored by the game (no `platform:` field).
- F4, F8 and Alt can no longer be picked as new keys: the game uses them. A profile that already has one keeps it.
- Docs: the rear touch is Alt + right click (without Alt, the right button is L). Correction to v0.3: not every button can be remapped, Start and Select are fixed, and so are a controller's sticks, L3 and R3.

## [v0.3.1] - 26/12/21

### Fixed
- The game stopped with exit code 2 on a clean install: the analysis misses the function at `0x8165924c`. It is now in the pack (`FUNCTION_SEEDS` in `overrides/PCSA00068/pack.toml`).
- The game did not start (exit code 103, "did not find executable") after the ChronoVan folder was moved or renamed: `tools/lib/common.ps1` now points the Python environment at its new place (#12). A build cut short before the move is also put back from the new place.
- The install time and progress bar came from a PC with earlier builds ("about 7 to 9 minutes", stuck on the last step). The launcher now says 30 to 40 minutes for a first install, weights the steps by clean builds, and moves the bar inside a step (#11).
- The launcher kept a CPU core busy while idle, waiting for the screen. It now draws at most 60 frames a second, 15 without focus, without that wait, and looks at the build folders once a second (#11, D77).

### Added
- **Updater (beta).** The launcher offers **Update to vX** when there is a newer release, and asks before it starts: it checks the SHA-256, swaps its files, and puts the old ones back if the new version does not start. Settings has **Roll back to vX**, **Update from a zip** and a switch for the check. After an update that changed `overrides/` or `patches/`, Play waits for a Rebuild (`tools/update.ps1`, D76). It starts working from this release on: v0.3 and older are updated by hand.
- `launcher/build.ps1 -Package` writes `manifest.json` into the zip and a `.sha256` file beside it.
- When the game stops at a missing function, the launcher shows its address with a **Copy address** button.
- `tools/check-pack.ps1`, `tools/release.ps1` and `tools/seed-check.ps1`: a release without the function seeds is refused (`launcher/build.ps1 -Package` runs the same check), and a player's log becomes the `FUNCTION_SEEDS` line to add. See `docs/LIMITATIONS.md`.

## [v0.3] - 26/12/19

### Added
- Launcher: **Build** installs what the game needs by itself (`tools/setup.ps1`: MinGit, Project Nativ at the locked commit, its toolchain and Python), pinned by SHA-256 in `tools/nativ.lock` (D70).
- Launcher: checks the PKG, RIF and PUP one by one and the 15 GB of free space; Cancel at every step; a log panel with Copy, Save as and colours.
- Launcher: before downloading (about 300 MB, once) Build says what and asks.
- Launcher: asks "Stop the build and quit?" when closed during a build; after a failure, a window with **Retry** and **Copy diagnostics** (D72).
- `build.ps1`: one build at a time (`logs\build_running`) and a build that was cut short is put back by the next one (`logs\build_restore_pending`, D71). The launcher offers Attach or Kill and restart for a build left running.
- `SECURITY.md`: what the launcher downloads and runs.
- Launcher: **Settings > Keyboard and controllers**: profiles for PlayStation 4/5, PlayStation 3, Xbox, Switch Pro and generic pads, every button and key can be remapped (conflicts ask, host keys F1 F2 F3 F5 F7 F10 F12 Esc are refused), saved in `%LOCALAPPDATA%\ChronoVan\Launcher\input\` and read by the game through `RECOMP_INPUT_MAP` (patch `input_map`, D73, `docs/INPUT_MAP.md`).

### Changed
- Cancel sends Ctrl+C through a helper (`ChronoVan.exe --ctrl-c <pid>`); the launcher no longer attaches to the build's console, which used to close it.
- "Check for updates" is now "Releases page".
- The launcher's settings moved to `%LOCALAPPDATA%\ChronoVan\Launcher\launcher.ini` (they were in Roaming).
- The release zip holds only what a player runs: no `.github`, launcher sources, demo GIFs, decision log or development docs.

### Removed
- `jogar.bat` (the launcher's Play and `tools\phase2_play_manual.ps1` do the same).

### Fixed
- Accents in the launcher's log (`operação`, `variável`): the scripts now write UTF-8 (`tools/lib/common.ps1`).
- `tools/setup.ps1` failed at its last step after installing MinGit (a variable named `$p` replaced the project table); found by running setup without Git.

## [v0.2] - 26/12/17

### Fixed
- Instanced draws (`sceGxmDrawInstanced`) honour the index wrap and per-instance streams (`patches/gxm_instancing`,
  D69, in every build set). This removes the yellow shards around Sly, coins and enemies, the dark rectangle around the
  green laser in Paris and the hard-edged light cones.
- Play build `PCSA00068_shadow` rebuilt with the fix: 30 FPS paced mean (min 29.9), 4 frames over 40 ms.

### Added
- `RECOMP_LOG_INSTANCED=1`: logs each instanced draw once (vertex program, index wrap, streams); off by default.
- `tools/phase2_fx_sweep.ps1` and `tools/phase2_fx_replay.ps1`: effect probes for the job runner.

## [26/12/16]

### Added
- `tools/build.ps1`: one command from your PKG, RIF and PUP to a build in `out\`, with `-WhatIf` (AUDIT B-01).
- `patches/set.json`: patch order and rules (replaces / requires / contains); each patch is checked with `git apply --check`.
- `overrides/PCSA00068/pack.toml`: the game pack with `libsmart` in `MODULES`, copied after import (no regex edit).
- `project.psd1`, `.chronovan`, `builds.json`, `tools/nativ.lock`, `tools/lib/common.ps1`: one place for title, paths, builds and the Nativ commit.
- `tools/collect-diagnostics.ps1` and the *Bug report* issue template.
- CI: PowerShell parse check and Markdown link check on every pull request.
- `docs/player-guide.md`, `docs/LIMITATIONS.md`, `docs/decisions/INDEX.md`, `NOTICE.md` (GPL-2.0-or-later scope).

### Changed
- `jogar.bat` is a shortcut to `tools\phase2_play_manual.ps1` and plays the build marked `play` in `builds.json`.
- `phase2_play_manual.ps1`, `phase2_reseed.ps1` and `phase2_syntax_check.ps1` read the title and paths from `project.psd1`.
- Capture conversion errors in `phase2_play_manual.ps1` are printed as warnings instead of being hidden.
- Logo is an 800 px WebP (124 KB instead of 1.5 MB).

## [v0.1-in-game] - 26/12/16

First public state: Sly Cooper: Thieves in Time (PCSA00068, USA 1.00) is **in-game and playable** as a native Windows
program built with Project Nativ `1707e50`.

- Boot, menus, cutscenes and free play; 20,000+ frame runs without a crash.
- 30 FPS paced, about 81 FPS unpaced on the development PC.
- 48 kHz audio; save and load through the game's own menus.
- 578 / 597 imports resolved (96.8 %); 116 / 116 shaders seen in play translate.
- Runtime patches: F32M texture decode, F3 / L3 tap on the Binocucom icon, shadow atlas read fix (`patches/shadow_build`).
- Known limits: [docs/LIMITATIONS.md](docs/LIMITATIONS.md).
