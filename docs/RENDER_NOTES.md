# ChronoVan — Render Notes

Technical summary of the GXM path for PCSA00068 and the lighting / shadow work. Source of truth:
DECISIONS.md D22–D41 and the logs they cite.

## Pipeline in brief

- The game talks to **libgxm** (recompiled from firmware, module `libgxm_es4` / `libgpu_es4`). Nativ's runtime
  replaces the GPU underneath: `runtime/gfx/gxm_sony.c` decodes GXM objects, `gfx_gpu.c` translates scenes and draws
  to Vulkan, `gfx_soft.c` is the software rasteriser and the **texture decoder** that both paths share for uploads.
- USSE shader programs are translated on first use. 116 / 116 programs seen in play translate.
- Render targets are tracked by address. A texture whose memory aliases a target is read through a GPU view when the
  format allows (`gfx_gpu.c` ~4237), otherwise downloaded and decoded in software.
- A typical gameplay frame has three scenes; the third (≈36 draws) ends on the present target. A ≈25-draw scene before
  it uses load/store-window vertex data and looks like particles.

## F32M patch (`patches/f32m`, base format `0x13000000`)

**Problem.** The coverage map flagged base format `0x13` (F32M) as not decoded: ≈36,600 draws over ≈9,000 frames.
`gfx_soft.c` had no case for it and returned opaque magenta (1,0,1,1). The pass that samples it also replaces depth,
so a magenta sample could write depth 1.0.

**Reasoning.** `gxm_sony.c` already sized `0x13` at 4 bytes per texel like F32 (`0x12`). Sony's API has a depth format
`DF32M_S8`, so F32M fits a 32-bit float depth surface read as a texture.

**Change.** Treat `0x13000000` as F32 in three places of `gfx_soft.c` (swizzle family, bytes per texel, texel fetch)
and mark it supported in `debug/gfx_coverage.c`.

**Result (D29, D32).** "texture format 0x13000000 not handled" gone; 0 crashes over 21,901 stress frames; unpaced
81.1 vs 76.0 FPS mean; 0 / 45 shots with magenta. Pixel A/B is inside run-to-run noise (4.30 vs 4.39 mean abs diff).
The true meaning of the "M" stays an inference.

## What the F32M pass draws (D34–D37)

- Three 128x128 F32M textures (`0x24e40000`, `0x24e50000`, `0x24e60000`) rotate per frame. In free play they read
  **all zero**, and no draw or download writes that memory (`RECOMP_GPU_TRACE_ADDR` silent). Either the game does not
  fill them here, or it fills them through a path the runtime does not carry.
- Fragment program **`0x10ba9a70`** samples one of them plus the scene depth view `0x24880000`, three draws per frame,
  first in the final scene.
- Still-scene A/B with `RECOMP_GPU_SKIP_FPROG=10ba9a70`: ≈1.3 % of pixels change, as soft round patches around lit
  windows and lanterns, ≈1 level darker without the pass.
- **Conclusion:** it is a depth-tested **light glow / halo** pass. It adds light; it does not draw a dark shape.
  With a zero input the glow may be slightly wrong in strength. F32M decode is left unchanged.

_Later: the shadow atlas fix (D52, D54) gave this pass its input, and the glow is right on the play build (checked by hand)._

## Fixed: hard-edged quad near Sly (D37–D40)

_Fixed by the same patch (D53, D55). The notes below are the investigation as it stood before._

- **Symptom.** A rectangle with straight edges around / under Sly: dark in the tutorial dark room (user screenshot),
  faint and pale behind the torso in the Paris route (frames 2100 / 2150).
- **Leading hypothesis.** Sly's **blob shadow**: a quad whose soft edge should come from a texture's alpha. Drawn
  hard, the texture's alpha or format is read wrongly. Untested, because no scripted frame showed Sly's feet.
- **Tooling ready.**
  - `RECOMP_GPU_SKIP_FPROG` takes a list (diag build, `patches/diag`).
  - `tools\phase2_quad_probe.ps1` + `tools\quad_skip.txt`: Paris route to frame 2160 with a skip list.
  - `tools\phase2_sweep.ps1` + `tools\sweep_list.txt`: one program skipped per run on the still Hideout scene,
    measuring changed-pixel share, bounding box and darker / lighter.
  - 25 fragment programs drawn in gameplay are listed in D39.
- **Why bisect stalled.** The Paris scene moves (Sly's pose differs per run) and skipping half the material programs
  removes most of the picture. A clean bisect needs a frame that shows the artifact clearly.
- **Next.** Use a save from the dark room captured by `phase2_play_manual.ps1` (PNG timestamps match save copies),
  load it into `out\PCSA00068_diag` on the fixed clock, then skip programs one at a time on that frame. Once the
  program is known, inspect its texture formats and alpha / blend state in the GPU trace.

## Measurement caveats

- Two identical runs on the fixed clock differ: 2–35 % of pixels by >16 levels while walking, ≈1.3 % on a still
  scene. Only still-scene A/B is meaningful.
- Magenta pixel counts (>20 per shot) are the quick check for any undecoded format.
