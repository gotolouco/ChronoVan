# ChronoVan — Debug Menu, Shortcuts and Flags

## F10 menu

**F10** (or Esc / the controller's Guide or PS button) opens Nativ's in-game menu, drawn with Dear ImGui. The game
pauses while it is open. Pages used during this port:

| Page | Use |
|---|---|
| Display | Window mode, render scale, frame-rate cap |
| Controls | Keyboard and controller bindings; mouse look, mouse aim, mouse sensitivity and invert vertical look; touch cursor speed and stick deadzone; the host shortcuts, including the F3 / L3 row added by `patches/touch_hotkey`. Started from the launcher, bindings are changed in the launcher, and the only one that can be changed here is **L and R buttons**. That choice and the mouse options are also on the launcher's Controls page ([INPUT_MAP.md](INPUT_MAP.md)) |
| Game | Per-title options (controller layout, field of view where supported) |

F10 and Guide cannot be rebound.

## Host shortcuts

| Key / button | Action |
|---|---|
| F1 | On-screen stats: off, FPS, full |
| F2 | Render scale 1x → 6x |
| **F3** / **L3** | **Quick tap on the front panel** at a fixed point (default 124,1040 = Binocucom icon). Added by this project |
| F4 | FSR anti-aliasing off and on |
| F5 | Log mark plus the last 180 frames in `captures\f5_<frame>\` |
| F8 | Mouse aim: Direct or Stick |
| F12 | Capture one frame's GPU work for graphics bugs |
| Alt + click / Alt + right click | Free the cursor and touch the front / rear panel with the mouse |

L3 fires the tap only when the title has no PS TV layout (the Vita has no stick clicks). The tap holds at least
60 ms so the game reads it at least once.

## Environment flags

Set before launching (`$env:NAME = 'value'` in PowerShell). Unset flags change nothing.

### Added by this project

| Flag | Value | Effect |
|---|---|---|
| `RECOMP_TOUCH_HOTKEY` | `x,y` (front panel, 1920x1088) | Moves the F3 / L3 tap point. Default `124,1040`. Clamped to the panel |
| `RECOMP_GPU_SKIP_FPROG` | hex address, or comma list (`10ba9a70,10b6af00`) | **Diagnostic.** Drops every draw that uses those fragment programs, keeping render-target bookkeeping intact. Used to measure what one pass contributes. Needs the `diag` build |

### Nativ flags used here

| Flag | Value | Effect |
|---|---|---|
| `RECOMP_UNPACED` | frame number | Paced until that frame, then runs as fast as possible. Used for headroom measurement (~81 FPS mean on the stress route) |
| `RECOMP_CLOCK` | `fixed` | Guest time follows frame count; needed with `RECOMP_UNPACED` so scripted input lines up |
| `RECOMP_HITCH_LOG` | ms (`0` = off) | Logs frames slower than the threshold with what the renderer did. Default 50; probes used 40 |
| `RECOMP_METRICS` | `1` | One line per second: FPS, frame times, draws, CPU |
| `RECOMP_GPU_STATS` | `1` | Per-frame draw counts, fallbacks, skipped draws |
| `RECOMP_SHOT` | n | Save frame n (`phase2_play_manual.ps1 -ShotEvery` uses it) |
| `RECOMP_DUMP_FRAME` | n | Log every draw of frame n |
| `RECOMP_INPUT_RECORD` / `RECOMP_INPUT_PLAY` | file | Record / replay all input, for repeatable runs |
| `RECOMP_TOUCH` | `from-to:x,y;…` | Scripted front touches |
| `RECOMP_AUDIO_STATS` | `1` | Audio queue and underrun counters |
| `RECOMP_AUDIO_WAV` | file | Write the final mix to a WAV (local only; never commit) |

Full list: `tools\nativ\docs\debugging.md`.

## Example: A/B a pass on a still scene

```powershell
$env:RECOMP_CLOCK = 'fixed'
$env:RECOMP_GPU_SKIP_FPROG = '10ba9a70'   # the light-glow pass
# run tools\phase2_diag_still.ps1, then compare shots with tools\shotdiff.py
```
