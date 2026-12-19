# ChronoVan — Patches

Diffs against Project Nativ at commit `1707e5053045694b11986464cfa5819efdcf0e70`, applied in `tools\nativ`
(see [../docs/BUILDING.md](../docs/BUILDING.md#4-apply-the-project-patches)). They modify GPL-2.0-or-later code and are
distributed under the same licence. The repository holds only the diffs; unmodified rollback copies of the patched files are
kept locally in `tools\patches\<name>\orig\` and are not committed (git ignores them). The patches are made with LF line
endings: on a CRLF checkout of Nativ apply them with `git apply --ignore-whitespace`.

| Patch | Files | Purpose | Status | Decision |
|---|---|---|---|---|
| [`f32m/f32m.diff`](f32m/f32m.diff) | `runtime/gfx/gfx_soft.c`, `runtime/debug/gfx_coverage.c` | Decode texture base format `0x13000000` (F32M) as F32 instead of falling back to magenta | Kept; in every play build | D27–D29, D32 |
| [`touch_hotkey/touch_hotkey.diff`](touch_hotkey/touch_hotkey.diff) | `runtime/ui/window.c`, `runtime/ui/overlay.cpp` | F3 / L3 = one tap on the front panel at `RECOMP_TOUCH_HOTKEY` (default 124,1040, the Binocucom icon); row in the F10 shortcut table | Kept; confirmed by hand | D34, D35, D41 |
| [`diag/skip_fprog.diff`](diag/skip_fprog.diff) | `runtime/gfx/gfx_gpu.c` | `RECOMP_GPU_SKIP_FPROG=<hex>[,<hex>…]` drops every draw of the listed fragment programs. No effect when unset | Diagnostic only | D36, D38 |
| [`shadow_build/shadow_build.patch`](shadow_build/shadow_build.patch) | `runtime/gfx/gfx_gpu.c`, `gfx_soft.c`, `runtime/debug/gfx_coverage.c`, `runtime/ui/window.c`, `overlay.cpp` | The sources of the `PCSA00068_shadow` play build, as one cumulative diff against the base commit: F32M decode, the F3 / L3 touch hotkey and the atlas edits of D52. **Replaces `f32m` and `touch_hotkey`: apply it instead of them, not with them** | Kept; the playable build | D27–D35, D41, D52 |
| [`bugmark_f11/bugmark_f11.patch`](bugmark_f11/bugmark_f11.patch) | `runtime/gfx/gfx_soft.c`, `runtime/ui/window.c`, `overlay.cpp` | F11 bug mark: one-time screenshot named with date and time, a `.mark` file, an on-screen toast. Apply after `shadow_build` | Written, never built or tested | D42 |
| [`diag_effects/diag_effects.patch`](diag_effects/diag_effects.patch) | `runtime/gfx/gfx_gpu.c`, `gfx_soft.c` | The diagnostic switches of the diag build (RECOMP_GPU_ISO, DUMP_KEY, GFX_CHECK_*, LOG_FXSTATE, SOFT_PROBE and others, all off by default). Apply after `shadow_build` and `bugmark_f11`; it already contains `diag/skip_fprog.diff`, so do not apply that one as well | Diagnostic only | D36–D66 |
| [`gxm_instancing/gxm_instancing.diff`](gxm_instancing/gxm_instancing.diff) | `runtime/gfx/gxm_sony.c` | `sceGxmDrawInstanced` as the hardware draws it: position i reads index i % wrap and instance i / wrap; per-instance streams (index source 2, 3) step per instance. Unrolled into a plain draw in a guest scratch ring. Also `RECOMP_LOG_INSTANCED=1` (diagnostic, off by default). Fixes the hard-edged yellow shards around Sly, coins and enemies. `upstream.diff` in the same folder is the fix alone, for Project Nativ ([UPSTREAM_PATCHES.md](../docs/UPSTREAM_PATCHES.md)) | Kept; in every set | D69 |
| [`input_map/input_map.patch`](input_map/input_map.patch) | `runtime/ui/window.c`, `runtime/ui/overlay.cpp` | `RECOMP_INPUT_MAP=<dir>`: the launcher's keyboard (`keyboard.ini`, SDL scancodes) and controller profiles (`<guid>.ini`, else `default.ini`) are the only source of the bindings; F1, F2, F3, F5, F7, F10, F12 and Esc can never be bound; the F10 Controls page shows them read-only; when the active pad is unplugged another one takes over. No effect when unset or in a scripted run (`RECOMP_HEADLESS`). Format: [../docs/INPUT_MAP.md](../docs/INPUT_MAP.md). Apply after `shadow_build` | New; compiled, not yet played | D73 |
| [`vm_chunk_commit/win32_chunk_commit.patch`](vm_chunk_commit/win32_chunk_commit.patch) | `runtime/platform` (`plat_reserve`) | Commit guest memory in 256 MB chunks so Wine in a 4 GB VM can load `game.img` | VM only; **do not apply on Windows** | D11 |

Rollback: `git -C tools\nativ checkout -- <file>`, or reverse a patch with `git apply -R --ignore-whitespace <patch>`, then
rebuild. Previous builds stay in `out\` (`seed1` → `f32m` → `hotkey`; `diag` is separate).
