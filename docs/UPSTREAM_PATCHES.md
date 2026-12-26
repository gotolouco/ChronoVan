# Upstream triage of the runtime patches (B-10)

Which diffs in [`patches/`](../patches/README.md) could go to [Project Nativ](https://github.com/TheLostPantheon/nativ)
and which only make sense for ChronoVan. `patches/set.json` is unchanged. Nativ takes pull requests from its maintainer only
(its README, *Contributing*): each candidate goes upstream as an **issue** with the analysis and a link to the commit
on the fork `gotolouco/nativ`; the maintainer reimplements or reuses it with a `Co-authored-by` line. Base for all of them: Nativ `1707e50`. Line counts are added lines in the diff.

| Patch | Kind | Upstream? | Size |
|---|---|---|---|
| `gxm_instancing` | Generic GXM draw semantics (`sceGxmDrawInstanced`) | **Proposed**: [issue #175](https://github.com/TheLostPantheon/nativ/issues/175) | 46 lines |
| `f32m` | Generic GXM texture decode | **Candidate** | 4 lines |
| `diag/skip_fprog` | Generic debug switch | **Candidate** | 4 lines |
| shadow atlas edits (inside `shadow_build`) | Generic GPU-path texture resolution | **Candidate, after splitting** | part of 25 lines |
| `touch_hotkey` | Generic feature, title-specific default | **Candidate, reworked** | 15 lines |
| `win32_sleep` | Generic Windows bug fix (`win32_nanosleep`) | **Candidate** | 3 lines |
| `bugmark_f11` | ChronoVan workflow | No | 22 lines |
| `diag_effects` | Investigation instrumentation | No (as is) | 440 lines |
| `vm_chunk_commit` | Low-memory Wine VM workaround | No | 146 lines |

## Candidates

**`gxm_instancing` - draw `sceGxmDrawInstanced` with its index wrap and per-instance streams.** Nativ draws it as one
plain draw of `count` indices (`o_draw_instanced`, "one instance"). The game's index buffer holds only `wrap` indices,
so the draw reads past it (garbage vertices: stretched, hard-edged triangles), and streams whose index source is
INSTANCE_16BIT / INSTANCE_32BIT (2, 3) are read per vertex instead of per instance. The fix unrolls the draw: position
i reads index `i % wrap` and belongs to instance `i / wrap`; every stream the vertex program reads is copied per position
into an 8 MB guest scratch ring (`guest_alloc`, once) and drawn with sequential 32-bit indices, so the software and GPU
paths are untouched. Strip and fan primitives keep the plain path; the instance register stays 0.
Evidence (D69): `RECOMP_LOG_INSTANCED` showed vertex program `0x10ae0830` drawn with wrap 6 to 240, up to 27 instances,
stream 1 per instance (stride 68), and indices up to 65535 past a wrap whose largest index is 159; A/B with
`RECOMP_GPU_SKIP_FPROG` isolated the artifacts to that program. With the fix the artifacts (particle shards, a dark
rectangle around a laser, hard-edged light cones) are gone and the paced bench holds 30 FPS (min 29.9).
For the issue: link the commit of [`patches/gxm_instancing/upstream.diff`](../patches/gxm_instancing/upstream.diff)
on the fork (branch `gxm-draw-instanced`, commit `7974357`), the fix only, with generic comments; the `RECOMP_LOG_INSTANCED` switch of `gxm_instancing.diff` can follow separately if wanted.
It applies on `1707e50`, which is still Nativ's `HEAD` on 2026-12-18. Say in the issue: tested on one title;
not checked whether the GPU path copies vertex data at draw time (a draw kept past 8 MB of later instanced draws would
read a reused ring; never seen); no vertex program seen reads the instance register.

**`f32m` - decode texture base format `0x13000000` (F32M) as F32.** `gfx_soft.c`'s decoder had no case for `0x13` and
returned opaque magenta; `gxm_sony.c` already sized it at 4 bytes per texel like F32 (`0x12`). The patch adds `0x13` to the
swizzle family, the bytes-per-texel table and the texel fetch, and marks it supported in `debug/gfx_coverage.c`.
Evidence: the "format not handled" log line disappears, no regression in 21,901 stress frames (D29). Caveat for the pull
request: the reading of "M" as a depth-like float comes from the Sony depth format name `DF32M_S8` (D28), not from
documentation; say so.

**`diag/skip_fprog` - `RECOMP_GPU_SKIP_FPROG=<hex>[,<hex>...]`.** Drops every draw of the listed fragment programs
through `async_skip`, which keeps the target bookkeeping. No effect when unset. It complements Nativ's
`RECOMP_GPU_FORCE_SKIP` (draw number), which cannot target a pass across frames (D36). Small and title-independent.

**Shadow atlas read (the D52 edits (a) and (b) inside `shadow_build`).** (a) An F32M texture may resolve to a depth
surface whose format is DF32 (`0x44000`), at the surface key or inside it; (b) `view_mapping` accepts a non-zero byte
offset for a tiled texture over a tiled surface of equal stride when the offset is a whole number of 32-row tile rows
and stays inside the surface. Both are general GXM rules, not tied to this game, and (b) applies to any tiled colour or
depth source with such an offset. To upstream: split them out of the cumulative `shadow_build.patch` (which also carries
`f32m` and `touch_hotkey`), drop the D52 (c) note (the precompiled SPIR-V view shader was not changed), and attach the
before / after captures of the rooftop scene (D53). Tested on one title only.

**`touch_hotkey` - one key / button = one tap at a fixed front-panel point.** F3 and L3 (where the title has no PS TV
layout) tap the point from `RECOMP_TOUCH_HOTKEY=x,y`, through the mouse's touch plumbing so the game reads it at least
once. The mechanism is generic (any game with an on-screen icon), but the default `124,1040` is this game's Binocucom
icon. To upstream: make the point a per-title pack setting (for example `TOUCH_HOTKEY = "124,1040"` in `pack.toml`),
no default point, and keep the shortcuts-table row. Check first that F3 / L3 are free in Nativ's current key map.

**`win32_sleep` - `win32_nanosleep` reads the time before it clears the remainder.** `h_delay` passes the same `timespec` as both
arguments, so on Windows every `sceKernelDelayThread` slept 0, which `plat_sleep_ns` turns into a 100 us busy loop. Affects every
title on Windows. Evidence: D87.

## ChronoVan only

**`bugmark_f11`** - F11 writes a dated screenshot and a `.mark` file that `tools/phase2_play_manual.ps1` turns into a save
copy for bug reports (D42). It depends on this repository's capture helper; Nativ already has F5 (log mark + frame
history) and F12 (frame capture) for its own bug reports.

**`diag_effects`** - the diagnostic switches of the investigation (`RECOMP_GPU_ISO`, `DUMP_KEY`, `GFX_CHECK_*`,
`LOG_FXSTATE`, `SOFT_PROBE`, `LOG_SHADOWRT`, `LOG_CONE` and others; D36-D66), all off by default and built only into the diag
build. Too large and too tied to this title's programs to upstream as one diff; a few pieces (for example a per-draw
GPU-versus-software check) could be proposed later, one by one, if Nativ wants them.

**`vm_chunk_commit`** - commits the 4 GiB guest block in 256 MB chunks so Wine in a 4 GB VM with no swap can load
`game.img` (D11). It only matters for that test setup, never on a real Windows PC.

## Order of work (suggested)
0. `gxm_instancing`: [issue #175](https://github.com/TheLostPantheon/nativ/issues/175) with the fork commit, opened 2026-12-18 (status: proposed).
1. `f32m` and `skip_fprog`: small, separate issues.
2. The atlas edits, split from `shadow_build`, with the D53 evidence.
3. `touch_hotkey` reworked as a pack setting.
After each one is merged upstream, bump `tools/nativ.lock` and drop the matching patch from `patches/set.json`.
