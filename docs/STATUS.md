# Status

_Last updated: 2026-12-17._ Short dashboard; the details live in [LIMITATIONS.md](LIMITATIONS.md) and the decision log
([DECISIONS.md](../DECISIONS.md), indexed in [decisions/INDEX.md](decisions/INDEX.md)).

| | |
|---|---|
| Release | [`v0.1-in-game`](https://github.com/gotolouco/ChronoVan/releases/tag/v0.1-in-game) |
| Title | Sly Cooper: Thieves in Time, PCSA00068 (USA) 1.00 |
| Backend | Project Nativ `1707e50` (pinned in [`tools/nativ.lock`](../tools/nativ.lock)) |
| Play build | `PCSA00068_shadow` (status `play` in [`builds.json`](../builds.json)) |
| Overall | **In-Game / Playable** |

## Works
- Boot, menus, cutscenes and free play; 20,000+ frame runs without a crash.
- 30 FPS paced (29.7 mean in `bench.ps1 -Mode paced` on a Ryzen 5 5500 + Radeon RX 7600); about 81 FPS unpaced.
- 48 kHz audio; save and load through the game's menus.
- 578 / 597 imports resolved (96.8 %); 116 / 116 shaders seen in play translate.
- Front touch on the Binocucom icon with F3 / L3; rear touch with the right mouse button.
- One-command build (`tools/build.ps1`), CI on pull requests, diagnostics ZIP for bug reports.
- Instanced effects (glints, coin and jump sparkles) drawn correctly: `sceGxmDrawInstanced` now honours the index wrap and
  per-instance streams (`patches/gxm_instancing`, D69). Verified on the diag build: the yellow shards around Sly and the
  dark rectangle around the green laser (Paris laser scene, D58-D67) are gone, 30 FPS paced.
  **The play build needs a rebuild to get it:** `tools/build.ps1 -Set shadow`.

## Under active investigation
- **Light cones and lamp glow** strength after the shadow atlas fix (D52-D57, D64-D65).
- Details: [RENDER_NOTES.md](RENDER_NOTES.md).

## Not supported
PSN online features, Cross-Save cloud, AR camera: see [LIMITATIONS.md](LIMITATIONS.md).

## Next
- Fix the quad near Sly once a frame shows it reliably (needs a save from the room where it appears).
- Upstream the generic runtime patches to Project Nativ: triage in [UPSTREAM_PATCHES.md](UPSTREAM_PATCHES.md).
