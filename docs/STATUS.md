# Status

_Last updated: 2026-12-25._ Short dashboard; the details live in [LIMITATIONS.md](LIMITATIONS.md) and the decision log
([DECISIONS.md](../DECISIONS.md), indexed in [decisions/INDEX.md](decisions/INDEX.md)).

| | |
|---|---|
| Release | [`v0.4.0`](https://github.com/gotolouco/ChronoVan/releases/tag/v0.4.0) |
| Title | Sly Cooper: Thieves in Time, PCSA00068 (USA) 1.00 |
| Backend | Project Nativ `1707e50` (pinned in [`tools/nativ.lock`](../tools/nativ.lock)) |
| Play build | `PCSA00068_shadow` (status `play` in [`builds.json`](../builds.json)) |
| Overall | **In-Game / Playable** |

## Works
- Boot, menus, cutscenes and free play; 20,000+ frame runs without a crash.
- 30 FPS paced (30 mean, min 29.9, `bench.ps1 -Mode paced` on the play build, 2026-12-17; Ryzen 5 5500 + Radeon RX 7600);
  about 81 FPS unpaced. The v0.4.0 build held 30.0 for almost 6 minutes of play by hand (2026-12-25).
- 48 kHz audio; save and load through the game's menus.
- 578 / 597 imports resolved (96.8 %); 116 / 116 shaders seen in play translate.
- Front touch on the Binocucom icon with F3 / L3; rear touch with the right mouse button.
- The launcher's Controls page sets the six F10 input options with the game closed (D79).
- Mouse buttons can be set in the launcher (D80; needs a game build; tried in the game on Windows on 2026-12-25).
- One-command build (`tools/build.ps1`), CI on pull requests, diagnostics ZIP for bug reports.
- Instanced effects drawn correctly: `sceGxmDrawInstanced` honours the index wrap and per-instance streams
  (`patches/gxm_instancing`, D69, in every build set). Gone on the play build: the yellow shards around Sly, the dark
  rectangle around the green laser (Paris laser scene, D58-D67) and the hard-edged light cones (D52-D57, D64-D65).
- **VSync above 60 FPS** in the launcher (D86), and the game's waits at their real length (D87): played by hand on 2026-12-25.
- **Bentley's hacking game with the mouse** (D88) and **Reset** in the launcher (D89): played and tried by hand on 2026-12-26.
- **Button prompts** of the device in use (D92): the full set played with the keyboard on 2026-12-26 and 27; with a controller, only
  the one-glyph prototype was.
- The launcher's Language choice (D85): all four languages reported good by hand on Windows on 2026-12-25.
- Frame rates above 30 (D84): played by hand on 2026-12-25 with no fault reported. In a 10-minute session's log, 120 and 144 held
  steady in light scenes; with a higher limit or none the game mostly ran at 180 to 300. Heavy scenes drop to about 100-130 at any
  limit above that (Ryzen 5 5500 + Radeon RX 7600).

## Under active investigation
- Nothing open in rendering.
- Details: [RENDER_NOTES.md](RENDER_NOTES.md).
- Missed functions: the static analysis can miss a function that the game only calls on some runs. When that happens the
  game stops with exit code 2 and the log says `the run found a function the analysis missed: 0x... thumb in seeds.txt`.
  The one known address, `0x8165924c`, is in the pack's `FUNCTION_SEEDS`, so a clean install builds it. A new address
  is added from a player's log with `tools\seed-check.ps1`; see [LIMITATIONS.md](LIMITATIONS.md#a-function-the-analysis-missed-exit-code-2).

## Install
- A first install takes much longer than a rebuild: 28 min on the main desktop PC (Ryzen 5 5500 + Radeon RX 7600), 36 min
  on a laptop whose hardware is not recorded (clean builds); a rebuild on the desktop, about 7 min. The last stage (`build_build`, compiling) is about 20 min of a first install.
- The ChronoVan folder can be moved after the install (D75); tried on the laptop on 2026-12-21.
- The launcher updates itself (beta, D76, `tools\update.ps1`). Tried on Windows on 2026-12-22:
  selftest, update from a zip, roll back, repair, a refused download, and downloads of v0.3.1 from GitHub that installed,
  from PowerShell and from the button.

## Not supported
PSN online features, Cross-Save cloud, AR camera: see [LIMITATIONS.md](LIMITATIONS.md).

## Next
- Upstream the generic runtime patches to Project Nativ: triage in [UPSTREAM_PATCHES.md](UPSTREAM_PATCHES.md).
