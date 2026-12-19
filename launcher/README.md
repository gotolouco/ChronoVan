# ChronoVan Launcher

A small window for players: pick your own files once, build, play. No command prompt.

Stack: C++17, [SDL 3](https://libsdl.org) and [Dear ImGui](https://github.com/ocornut/imgui) on SDL_GPU, the same stack
as Project Nativ's runtime overlay and launcher. Everything it needs already comes with `tools\nativ` (toolchain and
`third_party\imgui`), so the launcher adds no dependency.

## Phases

| Phase | Engine behind the buttons | Platforms |
|---|---|---|
| 1 (now) | The existing scripts in `tools\` (Windows PowerShell 5.1), run hidden | Windows |
| 2 | `tools/chronovan.py`, Python standard library only, printing one JSON object per line | Windows, Linux, Steam Deck, macOS |

The window code does not change between phases: only `engine_command()` in `src/engine.cpp` does.

## Layout

| File | Role |
|---|---|
| `build.ps1` | Builds `out\launcher\ChronoVan.exe` (+ `SDL3.dll`) with `tools\nativ\toolchain\llvm-mingw`; `-Package` makes the release zip |
| `chronovan.manifest` | asInvoker, UTF-8 code page, per-monitor DPI |
| `src/main.cpp` | SDL window, GPU device, Dear ImGui frame loop |
| `src/ui.cpp` | The four actions, progress bar, status line and log |
| `src/input_profiles.*` | Controller profiles, presets, key rebinding and the files the game reads (`docs/INPUT_MAP.md`); `--input-selftest <file>` runs its checks |
| `src/engine.cpp` | `Job`: a hidden child process read line by line on a worker thread. Windows: `CreateProcessW` with `CREATE_NO_WINDOW`, in a job object; elsewhere: SDL 3 process API |
| `src/project.cpp` | Finds the checkout (walks up to `.chronovan`), reads `project.psd1` and `builds.json`; player settings |
| `src/texture.cpp` | PNG / JPEG (stb_image) uploaded to an SDL_GPU texture for Dear ImGui |

## Look

The window is the Figma design *ChronoVan design* (frame "Main - Fixed 960x640 Desktop Launcher Window", node `2:1624`),
exported at 2x and drawn on its 960 x 640 grid, scaled to the window (kept at 3:2).

| File | Use |
|---|---|
| `assets/launcher/ui/base.png` | The screen without the parts that change: frame, title banner, *Your files* card, progress track |
| `assets/launcher/ui/<control>[_hover\|_disabled].png` | One control in one state, drawn at its design position: `stamp_red` / `stamp_green`, `browse`, `play`, `install`, `rebuild`, `saves`, `diag`, `log` / `log_open`, `settings` |
| `assets/launcher/ui/progress_fill.png`, `spark.png` | Progress bar fill (clipped to the progress) and the spark at its head |
| `assets/launcher/ui/small*.png`, `icon_download*.png`, `icon_refresh*.png` | Blank small plate (normal / hover / disabled) and the icons for Build / Rebuild, whose label is drawn in code |
| `assets/fonts/Truculenta-{Bold,SemiBold}.ttf` | Text drawn in code: paths, progress caption, status line, panels (static instances of the OFL variable font) |

Drawn in code: the dynamic text, the Build / Rebuild label, the window buttons (the window has no system title bar;
drag it by the strip above the right panel, resize it from any edge) and the right half: the info panel (game, status,
play build, build date, last session, saves, in-game keys) or, when open, the Log / Settings panel. The empty
progress track is hidden while nothing runs. The title, PLAY and the icons are part of
the images (rendered by Figma from Fruktur and Material Symbols), so those fonts are not shipped. To change the look,
edit the Figma frame, export the pieces again with the same names and sizes, and keep the positions in `src/ui.cpp`
in step with the frame.

The launcher is for players. Development choices (other patch sets and builds, input recording, screenshots, the test
save) are not in it: use the scripts in `tools\` on the `developer` branch.

## What the buttons do (Phase 1)

| Button | Runs | Notes |
|---|---|---|
| Build / Rebuild | `tools\build.ps1 -Pkg … -Rif … -Pup … -Set <set> -WhatIf`, then the same without `-WhatIf` (`<set>` comes from the play build in `builds.json`: `PCSA00068_shadow` gives `shadow`; other sets are built from the command line) | Enabled only when the three inputs are valid: the PKG starts with `7F 50 4B 47`, the RIF is 512 bytes, the PUP can be read (each field shows the file name and size, or the reason in red). Checks 15 GB of free space first. When `tools\nativ`, its toolchain, the venv or Git are missing, asks first (a window names what is missing and the download, about 300 MB once), then runs `tools\setup.ps1` (pinned downloads; see `docs/BUILDING.md` section 3). Nothing is downloaded if the player says Not now. Progress comes from the lines `build.ps1` appends to `logs\20_stage_times.tsv`, weighted by measured stage times |
| Play | `tools\phase2_play_manual.ps1 -NoRecord -ShotEvery 0` (the play build) | The `jogar.bat` route: copies the play build into Nativ's library, backs up saves, copies the game log to `logs\` |
| Open saves | opens `<library>\decrypted\PCSA00068\recomp\fs\savedata0` | Session backups stay in `out\saves` |
| Diagnostics | `tools\collect-diagnostics.ps1` | Opens `out\` when the ZIP is written |
| Settings | nothing; opens a panel | Player options: animations, minimise while playing, open save backups, how to play, setup guide, releases page, **Keyboard and controllers** (profiles, remapping; `input\` next to `launcher.ini`, see `docs/INPUT_MAP.md`); kept in `launcher.ini` (`%LOCALAPPDATA%\ChronoVan\Launcher\` on Windows: the values belong to this machine, so not Roaming). Graphics and language stay in the game's F10 menu |

"Installed" means `out\<play build>\game_host.exe` and an `.img` exist; the play build is the one whose status is `play`
in `builds.json` (today `PCSA00068_shadow`).

Cancel ends the dry run and the diagnostics at once. A real build is first sent Ctrl+C on its hidden console, so that
`build.ps1`'s `finally` block puts your files in `tools\nativ` back. The event is sent by a throwaway helper,
`ChronoVan.exe --ctrl-c <pid>` (it checks that the pid is a running `powershell.exe`): the launcher never attaches to the
build's console, because every process attached to it gets the event (that killed the launcher, 2026-12-19). If the build
has not stopped 90 s after the Ctrl+C was sent, or 10 s after the helper could not send it, it is ended by
force (job object), and the log then names `logs\build_saved\<stamp>`, where the originals are. Closing the
launcher during a build asks "Stop the build and quit?" first, then does the same.

When a setup, a file check or a build fails, the launcher opens the log and a window with the message and three buttons:
**Retry** (starts the build again), **Copy diagnostics** (makes the problem report and puts its ZIP path on the clipboard)
and **Close**.

A build ended by force is put back by the next build (`logs\build_restore_pending`, D71). `build.ps1` also writes
`logs\build_running` while it runs: when the launcher opens, or Build is pressed, while that build is still alive (a
launcher that died left it running), it offers Attach (its progress, from `logs\20_stage_times.tsv`) or Kill and restart.

The Log panel holds the raw output (errors red, warnings amber) with Copy, Save as and Open log folder; every line also
goes to `logs\launcher\<stamp>.log`, one file per launcher session.

## Build

```powershell
powershell -ExecutionPolicy Bypass -File launcher\build.ps1            # release build
powershell -ExecutionPolicy Bypass -File launcher\build.ps1 -DebugBuild -Clean
.\out\launcher\ChronoVan.exe
```

The executable is not committed. The icon comes from `assets/chronovan.ico`, made from `assets/chronovan-logo.webp`
(sizes 16 to 256 px).

### Release zip

```powershell
powershell -ExecutionPolicy Bypass -File launcher\build.ps1 -Package -Version v0.3
```

Writes `out\ChronoVan-v0.3-windows.zip`: the committed tree of `HEAD` as `git archive` gives it (the `export-ignore`
paths of `.gitattributes` left out) with `ChronoVan.exe` and `SDL3.dll` at its root. Files only a developer needs
(`.github`, `launcher\`, `jogar.bat`, `DECISIONS.md`, `SECURITY.md`, the demo GIFs, all of `docs\` but the setup and player guides, probes) are dropped by the `$drop` list of
`build.ps1`, which then checks that what the launcher opens at run time is still there; they stay in Git and in
GitHub's source archive. A player extracts it, sets up
Project Nativ once in `tools\nativ` (the launcher names what is missing) and starts `ChronoVan.exe`. Run it from `main`
with a clean tree; attach the zip to the GitHub release.

## Open points (Phase 1)

- Built and opened on Windows with llvm-mingw (2026-12-17).
- Console flash: fixed. PowerShell is started with `CREATE_NO_WINDOW` (it is a console program and the launcher is not,
  so Windows used to open a console for it). Cancel by force ends the whole process group (job object); closing the launcher
  while the game runs leaves the game running.
- `Write-Host` lines of `build.ps1` are expected on the redirected stdout; the progress bar does not depend on them.
- Build sets up what is missing (`tools\setup.ps1`): Git, Project Nativ at the locked commit, the toolchain, the venv.

## Licences

The launcher's own sources are distributed under the repository's licence (see `NOTICE.md`). The executable links
SDL 3 (zlib) and Dear ImGui (MIT); both are listed in `THIRD_PARTY_NOTICES.md`.

No code from Project Nativ's launcher (`tools/nativ/launcher/hub.cpp`, GPL 2.0 or later) is used. If any is adapted,
keep its copyright line in the adapted file and add this row to the launcher table of `THIRD_PARTY_NOTICES.md`:

```markdown
| [Project Nativ](https://github.com/TheLostPantheon/nativ) launcher (`launcher/hub.cpp`), adapted in `launcher/src/<file>` | commit `<nativ.lock commit>` | GPL 2.0 or later |
```
