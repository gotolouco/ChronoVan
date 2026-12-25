<p align="center">
  <img src="assets/chronovan-logo.webp" alt="ChronoVan Logo" width="240" />
</p>

<h1 align="center">ChronoVan</h1>

<p align="center">
  <em>Sly Cooper: Thieves in Time (PS Vita) as a native Windows game, built from your own copy with Project Nativ.</em>
</p>

<p align="center">
  <a href="https://github.com/gotolouco/ChronoVan/releases/latest"><img src="https://img.shields.io/github/v/release/gotolouco/ChronoVan?label=Release" alt="Latest release" /></a>
  <img src="https://img.shields.io/badge/Status-Playable-brightgreen" alt="Status: Playable" />
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-0078D6" alt="Platform: Windows x64" />
  <img src="https://img.shields.io/badge/License-GPL--2.0--or--later-blue" alt="License: GPL-2.0-or-later" />
</p>

<p align="center">
  <a href="#download">Download</a> ·
  <a href="#how-to-play">How to play</a> ·
  <a href="#controls">Controls</a> ·
  <a href="#gameplay">Gameplay</a> ·
  <a href="#known-issues">Known issues</a> ·
  <a href="#legal">Legal</a>
</p>

<p align="center">
  <img src="assets/media/launcher.png" alt="The ChronoVan Launcher" width="720" />
</p>

---

## What it is

ChronoVan turns **your own** PS Vita copy of *Sly Cooper: Thieves in Time* (PCSA00068, USA 1.00) into a native Windows
game. [Project Nativ](https://github.com/TheLostPantheon/nativ) recompiles the game's code once, on your PC, before you
play: nothing is emulated while you play. It runs at the original 30 FPS or, if you choose so, from 60 up to
uncapped, in English, French, Spanish or Portuguese, with sound, saves and controller support.

> **No game files are distributed here.** You bring your own legally obtained copy; it is converted on your own PC.

## Gameplay

<p align="center">
  <img src="assets/media/gameplay-1.gif" alt="Running and jumping across rooftops as a security helicopter approaches" width="400" />
  <img src="assets/media/gameplay-2.gif" alt="Walking a tightrope, climbing a pole and sliding down a cable" width="400" />
</p>
<p align="center">
  <img src="assets/media/gameplay-3.gif" alt="Climbing a wall and crossing the rooftops toward the museum" width="400" />
  <img src="assets/media/gameplay-4.gif" alt="Sneaking up on a guard and pickpocketing him with the cane" width="400" />
</p>

### Exploring

<p align="center">
  <img src="assets/media/explore-1.gif" alt="Sliding down a cable across the rooftops and climbing a pole" width="400" />
  <img src="assets/media/explore-2.gif" alt="Leaping around an ivy-covered tower at night" width="400" />
</p>

### Story

<p align="center">
  <img src="assets/media/cutscene-1.gif" alt="Sly Cooper's introduction" width="400" />
  <img src="assets/media/cutscene-2.gif" alt="Sly talking with Bentley on a rooftop" width="400" />
</p>

## Download

**[Download the latest release](https://github.com/gotolouco/ChronoVan/releases/latest)**: the zip
`ChronoVan-<version>-windows.zip`. What changed: [CHANGELOG.md](CHANGELOG.md).

## How to play

### You need

| | |
|---|---|
| Your game package | The PKG of PCSA00068 (USA) 1.00 |
| Your licence | The RIF (`work.bin`) that goes with that PKG |
| PS Vita firmware | `PSVUPDAT.PUP` |
| A PC | Windows 10 / 11 x64 with a Vulkan-capable graphics card |

### With the Launcher

The ChronoVan Launcher does everything from one window, without a command prompt:

1. Extract the zip anywhere and open `ChronoVan.exe`.
2. **Install**: pick your three files once. The launcher checks them, then builds the game (about 30 to 40 minutes the first time on our test PCs; a laptop on battery or a PC short of memory takes longer, see [How long the install takes](docs/player-guide.md#how-long-the-install-takes)).
   The first time it also downloads what the build needs (about 300 MB: portable Git, Project Nativ and its
   toolchain); it asks before it does.
3. **Play**.

It also opens your saves folder, makes a diagnostics ZIP for bug reports and sets up your keyboard and controllers
(Settings).

### Without the Launcher

Set up once by following [docs/BUILDING.md](docs/BUILDING.md), then run
`powershell -ExecutionPolicy Bypass -File tools\phase2_play_manual.ps1 -NoRecord -ShotEvery 0`.
Your saves and how to back them up: [docs/player-guide.md](docs/player-guide.md).

## Controls

Controllers work out of the box (PlayStation 4/5, PlayStation 3, Xbox, Switch Pro; any other pad gets a short set-up
in the launcher). Change keys and buttons in the launcher, under **Settings > Keyboard and controllers**; Start and
Select are fixed, and so are a controller's sticks and stick clicks. When the game is started from the launcher, the game's **F10** menu, *Controls* page,
shows the bindings but does not change them, except **L and R buttons** (until you bind L, R, L2 or R2 in the launcher).
The mouse options and **L and R buttons** can also be changed on the launcher's page, with the game closed.
Every pad has the same layout: the bottom face button jumps (A on Xbox, B on a Switch Pro). The full table, with the
Vita and PS3 originals, is in [docs/player-guide.md](docs/player-guide.md).

| Vita input | Keyboard / mouse | Controller |
|---|---|---|
| D-pad | Arrow keys | D-pad |
| Left / right stick | W A S D / mouse | Sticks |
| Cross / Circle / Square / Triangle | Space / C / F / E | Same buttons / A, B, X, Y |
| L / R | Q / R, or right / left mouse button (changeable in the launcher) | L1 / R1 (LB / RB) |
| Start / Select | Enter / Tab | Options / Share (Menu / View) |
| Binocucom (front touch icon) | **F3** | **L3** (stick click) |
| Front touch panel | Alt + click or drag | Touchpad, or hold L2 (LT) + stick cursor |
| Rear touch panel | Alt + right click or drag | Touchpad with R2 (RT) held |
| Motion sensor | — | DualShock 4 / DualSense gyro; R3 recentres |

| Key | Action |
|---|---|
| **F10** / Esc | Settings menu |
| F1 | On-screen FPS |
| F2 | Render scale 1x to 6x |

F1 to F5, F7, F8, F10, F12, Alt and Esc belong to the game; the launcher does not let you assign them to anything else.

## Known issues

- Lamp glow may look slightly weaker than on the Vita.
- PSN online features, Cross-Save and the AR camera are not supported; the game shows its own offline messages.

More: [docs/LIMITATIONS.md](docs/LIMITATIONS.md) · [docs/FAQ.md](docs/FAQ.md) · [docs/ROADMAP.md](docs/ROADMAP.md). Found a bug? Open an issue with the
*Bug report* template.

---

**Developers:** building from source and the command-line flow are in [docs/BUILDING.md](docs/BUILDING.md). Patches,
probes and the PowerShell tooling live on the
[`developer`](https://github.com/gotolouco/ChronoVan/tree/developer) branch; see [CONTRIBUTING.md](CONTRIBUTING.md).

## Credits

- **[Project Nativ](https://github.com/TheLostPantheon/nativ)** by **TheLostPantheon** and its contributors: the
  recompiler, runtime and pipeline that do the heavy lifting.
- Third-party libraries: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Legal

- *Sly Cooper: Thieves in Time* and all related names and marks belong to their respective owners. ChronoVan is a
  fan project and is not affiliated with, endorsed by, or sponsored by Sony Interactive Entertainment, Sanzaru Games
  or Sucker Punch Productions.
- This repository contains **no copyrighted game content**. Use only a copy of the game you own, dumped from your own
  hardware or account.
- ChronoVan is distributed under GPL-2.0-or-later ([NOTICE.md](NOTICE.md), [LICENSE](LICENSE)).
- `assets/` holds original project artwork. `assets/media/` holds a few short, low-resolution gameplay captures of the
  port running on the maintainer's own copy, and a capture of the launcher, for illustration only.
