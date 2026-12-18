<p align="center">
  <img src="assets/chronovan-logo.webp" alt="ChronoVan Logo" width="240" />
</p>

<h1 align="center">ChronoVan</h1>

<p align="center">
  <em>Static recompilation PC port of Sly Cooper: Thieves in Time (PS Vita) powered by Project Nativ.</em>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Title%20ID-PCSA00068-blue" alt="Title ID: PCSA00068" />
  <img src="https://img.shields.io/badge/Status-In--Game-brightgreen" alt="Status: In-Game" />
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-0078D6" alt="Platform: Windows x64" />
  <img src="https://img.shields.io/badge/Backend-Project%20Nativ-8A2BE2" alt="Backend: Project Nativ" />
</p>

<p align="center">
  <a href="#gameplay">Gameplay</a> ·
  <a href="#what-it-is">What it is</a> ·
  <a href="#compatibility">Compatibility</a> ·
  <a href="#controls--vita-sensors">Controls</a> ·
  <a href="#roadmap">Roadmap</a> ·
  <a href="#building--running">Building</a> ·
  <a href="#credits">Credits</a> ·
  <a href="#legal">Legal</a>
</p>

---

## Gameplay

<p align="center">
  <img src="assets/media/run-and-jump.gif" alt="Running and double jumps" width="400" />
  <img src="assets/media/tightrope.gif" alt="Tightrope walk" width="400" />
</p>
<p align="center">
  <img src="assets/media/museum-approach.gif" alt="Rooftop approach to the museum" width="400" />
  <img src="assets/media/rooftops.gif" alt="Rooftop traversal" width="400" />
</p>
<p align="center"><sub>Recorded from the native Windows build (<code>out\PCSA00068_hotkey</code>), 960x544 internal resolution, scaled down to 12 fps GIFs.</sub></p>

## What it is

**ChronoVan** brings the PS Vita release of *Sly Cooper: Thieves in Time* to Windows as a **native program**, not an
emulator. [Project Nativ](https://github.com/TheLostPantheon/nativ) translates the game's ARMv7 / Thumb-2 / VFP / NEON
code into C **once, ahead of time**, and compiles it with the Sony system modules the game loads (libgxm, libc, FIOS),
recompiled from your own firmware. A runtime stands in for the Vita's kernel, GPU (GXM, drawn through Vulkan) and
audio. No CPU instruction is interpreted or JIT-compiled while you play.

This repository is the project layer on top of Nativ: build and probe scripts, small runtime patches, measurement logs
and the decision record.

> **No game files are distributed here.** This repository contains no executables, game code, assets, audio,
> screenshots, saves, licences (RIF), keys or Sony firmware, and never will. You supply your own legally obtained copy;
> Nativ decrypts and recompiles it on your machine. `.gitignore` blocks every such file type.

## Compatibility

| Game | Title ID | Region | Version | Status |
|---|---|---|---|---|
| Sly Cooper: Thieves in Time | PCSA00068 | USA | 1.00 | **In-Game / Playable** |

| Area | State |
|---|---|
| Performance | **30 FPS paced** (30 mean, min 29.9) / **~81 FPS unpaced** (stress route, `RECOMP_UNPACED`) |
| Stability | 20,000+ frame runs, boot → menus → cutscenes → free play, 0 crashes |
| Audio | **48 kHz** output, 2 ports, no sustained underruns |
| Save / Load | **Working**: autosave, pause-menu Save Game, Load Game |
| GXM shaders | 116 / 116 seen in play translate; F32M textures decoded |
| GXM lighting / shadows | **Working**: shadow atlas (D52-D55) and instanced effects (D69); lamp glow strength may be slightly off ([docs/RENDER_NOTES.md](docs/RENDER_NOTES.md)) |
| Front touch (Binocucom) | Working via F3 / L3 quick tap |
| Imports resolved | 578 / 597 (96.8 %) |
| Online (PSN, Cross-Save), AR camera | Not supported; the game's offline dialogs handle it |

## Controls & Vita Sensors

Defaults from Nativ; remap in the **F10** menu, *Controls* page. Controllers work out of the box.

| Vita input | Keyboard / mouse | Controller (PlayStation / Xbox) |
|---|---|---|
| D-pad | Arrow keys | D-pad |
| Left / right stick | W A S D / mouse | Sticks |
| Cross / Circle / Square / Triangle | Space / C / F / E | Same buttons / A, B, X, Y |
| L / R | Q / R, or mouse buttons | L2 / R2 (LT / RT) |
| Start / Select | Enter / Tab | Options / Share (Menu / View) |
| Front touch panel (free) | Alt + click or drag | Touchpad, or hold L1 (LB) + stick cursor, Cross touches |
| **Front touch: Binocucom icon** (tap at `124, 1040`) | **F3** | **L3** (stick click) |
| Rear touch panel | Right mouse button, same way | Touchpad with R1 (RB) held |
| Motion sensor (gyro) | — | DualShock 4 / DualSense gyro; R3 recentres |

| Host key | Action |
|---|---|
| **F10** / Esc | Debug / settings menu ([docs/DEBUG_MENU.md](docs/DEBUG_MENU.md)) |
| F1 | On-screen stats (off, FPS, full) |
| F2 | Cycle render scale 1x–6x |
| F5 | Mark the log and keep the last 180 frames (bug report) |
| F12 | Capture one frame's graphics |

## Roadmap

- [x] Core binary & imports (recompile, build, 96.8 % imports resolved, reseed for missed functions)
- [x] 48 kHz audio
- [x] Save / Load
- [x] F32M texture decode (`patches/f32m`)
- [x] Binocucom front-touch hotkey (`patches/touch_hotkey`)
- [ ] **GXM lighting & shadow pass fixes** *(active)*: isolate the hard-edged quad near Sly with `RECOMP_GPU_SKIP_FPROG`

## Building & Running

Full, reproducible steps: **[docs/BUILDING.md](docs/BUILDING.md)**.

Once Nativ is set up in `tools\nativ` and the game is imported:

```powershell
# play the current build windowed, with input recording and periodic screenshots
powershell -ExecutionPolicy Bypass -File tools\phase2_play_manual.ps1 -WithSave
```

`jogar.bat` is a one-click launcher for the same run without the capture helpers.

| Doc | Content |
|---|---|
| [docs/BUILDING.md](docs/BUILDING.md) | Inputs, Nativ setup, patches, build, run |
| [docs/DEBUG_MENU.md](docs/DEBUG_MENU.md) | F10 menu, touch shortcuts, environment flags |
| [docs/FAQ.md](docs/FAQ.md) | Required files, saves, performance, known visual issues |
| [docs/RENDER_NOTES.md](docs/RENDER_NOTES.md) | GXM pipeline, F32M patch, light / shadow diagnosis |
| [patches/README.md](patches/README.md) | What each runtime patch does |
| [docs/STATUS.md](docs/STATUS.md) | Current state at a glance |
| [docs/LIMITATIONS.md](docs/LIMITATIONS.md) | What does not work yet, and why |
| [docs/UPSTREAM_PATCHES.md](docs/UPSTREAM_PATCHES.md) | Which runtime patches could go to Project Nativ |
| [CONTRIBUTING.md](CONTRIBUTING.md) · [SECURITY.md](SECURITY.md) · [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) | How to contribute, report a vulnerability, and behave |
| [DECISIONS.md](DECISIONS.md) · [docs/decisions/INDEX.md](docs/decisions/INDEX.md) · [VITA_PROJECT_STATE.md](VITA_PROJECT_STATE.md) | Decision log, its index with status, and phase state |

Questions that are not bugs go to [Discussions](https://github.com/gotolouco/ChronoVan/discussions). Bugs: open an issue with the *Bug report* template.

## Credits

- **[Project Nativ](https://github.com/TheLostPantheon/nativ)** by **TheLostPantheon** and its contributors: the
  recompiler, runtime and pipeline that do the heavy lifting. ChronoVan only adds scripts and small patches.
- **SafeHouse**: structural inspiration for this repository's layout and documentation.
- Third-party libraries used by the Nativ runtime and toolchain (SDL 3, FFmpeg, Dear ImGui, llvm-mingw, zlib,
  LibAtrac9 and others): see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Legal

- *Sly Cooper: Thieves in Time* and all related names and marks belong to their respective owners. ChronoVan is a
  fan project and is not affiliated with, endorsed by, or sponsored by Sony Interactive Entertainment, Sanzaru Games
  or Sucker Punch Productions.
- This repository contains **no copyrighted game content**. Build outputs, captures, recordings and saves derive from
  the game and are excluded by `.gitignore`.
- Use only a copy of the game you own, dumped from your own hardware or account.
- The patches in `patches/` modify Project Nativ (GPL-2.0-or-later) and are distributed under the same licence.
- `assets/` holds original project artwork. `assets/media/` holds a few short, low-resolution gameplay captures of the
  port running on the maintainer's own copy, for illustration only. No game files can be extracted from them.
