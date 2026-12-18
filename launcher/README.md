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
| `build.ps1` | Builds `out\launcher\ChronoVan.exe` (+ `SDL3.dll`) with `tools\nativ\toolchain\llvm-mingw` |
| `chronovan.manifest` | asInvoker, UTF-8 code page, per-monitor DPI |
| `src/main.cpp` | SDL window, GPU device, Dear ImGui frame loop |
| `src/ui.cpp` | The four actions, progress bar, status line and log |
| `src/engine.cpp` | `Job`: a hidden child process read line by line on a worker thread. Windows: `CreateProcessW` with `CREATE_NO_WINDOW`, in a job object; elsewhere: SDL 3 process API |
| `src/project.cpp` | Finds the checkout (walks up to `.chronovan`), reads `project.psd1` and `builds.json`; player settings |

Player settings (PKG, RIF and PUP paths) live in `%APPDATA%\ChronoVan\Launcher\launcher.ini` (`SDL_GetPrefPath`), never
in the checkout.

## What the buttons do (Phase 1)

| Button | Runs | Notes |
|---|---|---|
| Install / Rebuild | `tools\build.ps1 -Pkg … -Rif … -Pup … -Set shadow -WhatIf`, then the same without `-WhatIf` | Checks `tools\nativ`, the toolchain, `tools\nativ.lock` and the venv first. Progress comes from the lines `build.ps1` appends to `logs\20_stage_times.tsv`, weighted by measured stage times |
| Play | `tools\phase2_play_manual.ps1 -NoRecord -ShotEvery 0` | The `jogar.bat` route: copies the play build into Nativ's library, backs up saves, copies the game log to `logs\` |
| Open saves | opens `<library>\decrypted\PCSA00068\recomp\fs\savedata0` | Session backups stay in `out\saves` |
| Diagnostics | `tools\collect-diagnostics.ps1` | Opens `out\` when the ZIP is written |

"Installed" means `out\<play build>\game_host.exe` and an `.img` exist; the play build is the one whose status is `play`
in `builds.json` (today `PCSA00068_shadow`).

Only the check and the diagnostics can be cancelled. A real build is never killed from the window: `build.ps1` copies
the patched files into `tools\nativ\runtime` and puts yours back only when it ends on its own.

## Build

```powershell
powershell -ExecutionPolicy Bypass -File launcher\build.ps1            # release build
powershell -ExecutionPolicy Bypass -File launcher\build.ps1 -DebugBuild -Clean
.\out\launcher\ChronoVan.exe
```

The executable is not committed. Releases attach it.

## Open points (Phase 1)

- Built and opened on Windows with llvm-mingw (2026-12-17).
- Console flash: fixed. PowerShell is started with `CREATE_NO_WINDOW` (it is a console program and the launcher is not,
  so Windows used to open a console for it). Cancel ends the whole process group (job object); closing the launcher
  while the game runs leaves the game running.
- `Write-Host` lines of `build.ps1` are expected on the redirected stdout; the progress bar does not depend on them.
- No icon yet: an `.ico` made from the ChronoVan logo goes into `chronovan.rc` later. Only ChronoVan's own branding is
  used; no game art.

## Licences

The launcher's own sources are distributed under the repository's licence (see `NOTICE.md`). The executable links
SDL 3 (zlib) and Dear ImGui (MIT); both are listed in `THIRD_PARTY_NOTICES.md`.

No code from Project Nativ's launcher (`tools/nativ/launcher/hub.cpp`, GPL 2.0 or later) is used. If any is adapted,
keep its copyright line in the adapted file and add this row to the launcher table of `THIRD_PARTY_NOTICES.md`:

```markdown
| [Project Nativ](https://github.com/TheLostPantheon/nativ) launcher (`launcher/hub.cpp`), adapted in `launcher/src/<file>` | commit `<nativ.lock commit>` | GPL 2.0 or later |
```
