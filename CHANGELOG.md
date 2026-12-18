# Changelog

All notable changes to ChronoVan. Dates are in America/Sao_Paulo time. Build hashes are printed by `tools\build.ps1`.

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
