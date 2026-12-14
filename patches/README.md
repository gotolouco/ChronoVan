# ChronoVan — Patches

Diffs against Project Nativ at commit `1707e5053045694b11986464cfa5819efdcf0e70`, applied in `tools\nativ`
(see [../docs/BUILDING.md](../docs/BUILDING.md#4-apply-the-project-patches)). They modify GPL-2.0-or-later code and are
distributed under the same licence. Unmodified copies of every patched file are kept in `tools\patches\<name>\orig\`
for rollback; the build scripts in `tools\` refer to them there.

| Patch | Files | Purpose | Status | Decision |
|---|---|---|---|---|
| [`f32m/f32m.diff`](f32m/f32m.diff) | `runtime/gfx/gfx_soft.c`, `runtime/debug/gfx_coverage.c` | Decode texture base format `0x13000000` (F32M) as F32 instead of falling back to magenta | Kept; in every play build | D27–D29, D32 |
| [`touch_hotkey/touch_hotkey.diff`](touch_hotkey/touch_hotkey.diff) | `runtime/ui/window.c`, `runtime/ui/overlay.cpp` | F3 / L3 = one tap on the front panel at `RECOMP_TOUCH_HOTKEY` (default 124,1040, the Binocucom icon); row in the F10 shortcut table | Kept; confirmed by hand | D34, D35, D41 |
| [`diag/skip_fprog.diff`](diag/skip_fprog.diff) | `runtime/gfx/gfx_gpu.c` | `RECOMP_GPU_SKIP_FPROG=<hex>[,<hex>…]` drops every draw of the listed fragment programs. No effect when unset | Diagnostic only | D36, D38 |
| [`vm_chunk_commit/win32_chunk_commit.patch`](vm_chunk_commit/win32_chunk_commit.patch) | `runtime/platform` (`plat_reserve`) | Commit guest memory in 256 MB chunks so Wine in a 4 GB VM can load `game.img` | VM only; **do not apply on Windows** | D11 |

Rollback: `git -C tools\nativ checkout -- <file>`, or copy the file back from `tools\patches\<name>\orig\`, then
rebuild. Previous builds stay in `out\` (`seed1` → `f32m` → `hotkey`; `diag` is separate).
