# Decision index

Generated from the headings of [DECISIONS.md](../../DECISIONS.md), which stays the full record (Pick / Reason / rollback).
Status is a reading of the entries: **active** = still holds; **historical** = done and still true, nothing to act on; **superseded by** / **corrected by** / **withdrawn** = read the later entry. When a decision is superseded, update its row here; nothing in DECISIONS.md is deleted.

| ID | Date | Title | Status |
|---|---|---|---|
| D1 | 2026-12-13 03:18 | Shell is a Linux VM | active |
| D2 | 2026-12-13 03:18 | Nativ's library is outside the project folder | active |
| D3 | 2026-12-13 03:23 | Windows job-runner refused | superseded by D10 (VM), D19 (runner) |
| D4 | 2026-12-13 03:23 | Cross-build in the VM | active |
| D5 | 2026-12-13 04:01 | VM limits and what they forced | active |
| D6 | 2026-12-13 04:18 | Wine refused | superseded by D10 |
| D7 | 2026-12-13 04:20 | Gate closed as not proven | superseded by D14 |
| D8 | 2026-12-13 04:22 | Hook says retry Phase 2; static probe done instead | historical |
| D9 | 2026-12-13 04:32 | libsmart rebuilt in the VM | active |
| D10 | 2026-12-13 14:28 | User approved Wine and the runner in chat | active |
| D11 | 2026-12-13 14:34 | Memory patch in the VM runtime copy | active |
| D12 | 2026-12-13 14:34 | import run in the VM | active |
| D13 | 2026-12-13 14:38 | lavapipe unpacked without root | active |
| D14 | 2026-12-13 14:39 | Gate set CONDITIONAL, not FAIL | superseded by D18 |
| D15 | 2026-12-13 14:41 | rest of the Wine ladder | active |
| D16 | 2026-12-13 14:49 | background run test | active |
| D17 | 2026-12-13 18:01 | first Windows run of tools/phase2_windows.ps1 failed on my pack edit | active |
| D18 | 2026-12-13 18:33 | Gate verdict PASS | active |
| D19 | 2026-12-13 18:39 | Windows job runner approved by the user (revises D3) | active |
| D20 | 2026-12-13 20:04 | Job 002 stopped at a missed function; reseed and rebuild (stage A, goal of 19:54) | active |
| D21 | 2026-12-13 20:41 | Stage B: unpaced probe on the reseeded build | active |
| D22 | 2026-12-13 20:50 | Stage C starts with a diagnostic, not a decoder change | active |
| D23 | 2026-12-13 20:57 | F32M left as is for now | superseded by D27-D29 |
| D24 | 2026-12-13 20:57 | Capture the save written at the autosave, then test loading it | active |
| D25 | 2026-12-13 21:13 | Stage D stress run uses seeded pseudo-random play from the loaded save | active |
| D26 | 2026-12-13 21:23 | Stop and hand over for hands-on play | withdrawn (D27) |
| D27 | 2026-12-13 21:24 | Stop hook says the goal is not met; F32M gets an A/B experiment | active |
| D28 | 2026-12-13 21:30 | F32M: the A/B by pixel diff failed; build with F32M decoded as F32 anyway, judged by other evidence | superseded by D29 |
| D29 | 2026-12-13 21:40 | F32M decoded as F32: kept, out\PCSA00068_f32m is the working build | active |
| D30 | 2026-12-13 21:47 | touch and pause-menu result, and what is left for a person | active |
| D31 | 2026-12-13 22:08 | second round after the stop hook: what is shown and what is left | active |
| D32 | 2026-12-13 22:21 | F32M on the GPU path, pixel A/B, touch delivery | active |
| D33 | 2026-12-13 22:27 | stop by rule (c): five jobs in a row without net progress | historical (stop rule) |
| D34 | 2026-12-13 23:40 | new goal (Binocucom front touch, lighting and VFX): measurement, findings so far, and the plan | active |
| D35 | 2026-12-13 23:48 | quick-tap hotkey built and smoke-tested; play_manual now uses it | active |
| D36 | 2026-12-13 23:58 | diagnostic switch RECOMP_GPU_SKIP_FPROG to measure what the F32M pass contributes | extended by D38 |
| D37 | 2026-12-13 00:20 | what the F32M pass draws: light glow, not the dark quad | active |
| D38 | 2026-12-14 00:30 | a translucent hard-edged quad behind Sly in the Paris frames; bisect it with a skip list | active |
| D39 | 2026-12-14 00:50 | bisect tooling ready, quad still not isolated | superseded by D40 |
| D40 | 2026-12-14 01:00 | per-program contribution sweep on a still scene | active |
| D41 | 2026-12-14 00:45 | Frente A closed; manual play now captures screenshots and save copies | active |
| D42 | 2026-12-14 20:55 | F11 bug mark: screenshot and save copy stamped with date and time | active |
| D43 | 2026-12-14 | Bug analysis on the save from Chief's manual session | active |
| D44 | 2026-12-14 | GPU-vs-software check of fragment program 10b6af00 | active |
| D45 | 2026-12-14 | Diagnostic switches for the check, diag build only | active |
| D46 | 2026-12-14 | Mono-channel check result and what the per-draw check can not answer | active |
| D47 | 2026-12-14 | Draw-number determinism on the rooftop (2026-12-14, job 098): not deterministic, bisect by draw number stopped | historical (bisect stopped) |
| D48 | 2026-12-14 | Skip and dump by draw key on the rooftop | active |
| D49 |  | Shadow-map origin: a depth-only scene writes 0x24e40000, but the runtime reads the F32M texture from guest... | active |
| D50 |  | Diag-only log of the shadow render target (RECOMP_LOG_SHADOWRT), planned before the edit | active |
| D51 |  | Result of RECOMP_LOG_SHADOWRT (job 112, slot 8, presents 1990 and 1991) and the patch proposal for the shad... | active |
| D52 |  | Patch for the shadow atlas read (F32M texture over a 32-bit float depth surface), diag build only | active |
| D53 |  | Result of the atlas patch (D52) on the slot 8 rooftop, diag build only | active |
| D54 |  | Playable build out\PCSA00068_shadow (patches a and b of D52, with the reduced c), planned before the build | active |
| D55 |  | Manual test of out\PCSA00068_shadow, and first evidence on the light cones | corrected by D57 |
| D56 |  | Diag log of the on-screen size of the cone quads, the mip levels of their texture, and the laser draws (REC... | active |
| D57 |  | Result of RECOMP_LOG_CONE (D56), a correction to D55, and the laser replay | active |
| D58 |  | Autonomous follow-up on the cones and the dark rectangle (Chief could not reproduce the save); diag log of... | active |
| D59 | 2026-12-15 | Per-draw isolation log RECOMP_GPU_ISO, diag build only; and a synthetic input replay that reaches a white-c... | active |
| D60 | 2026-12-15 | Dark rectangle detector RECOMP_GPU_DARKRECT, diag build only, off by default | active |
| D61 | 2026-12-15 | White polygon isolation log RECOMP_GPU_WHITE, diag build only, off by default | active |
| D62 | 2026-12-15 | Main menu rays as a deterministic test case for the translucent effect family | active |
| D63 | 2026-12-15 | Menu glints on the gold frame: which draws, what they add | active |
| D64 |  | Audit of the effects, particles and blend pipeline (goal of Chief at 22:14); instrumentation RECOMP_LOG_FXS... | active |
| D65 | 2026-12-15 | Depth free shading check of the effect programs on the rooftop replay; RECOMP_GFX_CHECK_ONLY and a per prog... | active |
| D66 | 2026-12-15 | What Chief's own captures of the laser scene show | active |
| D67 | 2026-12-15 | What blocks the goal and what is needed from Chief | active |
| D68 | 2026-12-16 | Repository clean up for publication | active |
| D69 | 2026-12-17 | sceGxmDrawInstanced drawn as the hardware draws it: the yellow shards around Sly | active |
| D70 | 2026-12-19 | The launcher installs Git, Nativ, the toolchain and Python by itself | active |
| D71 | 2026-12-19 | An interrupted build is put back by the next one; one build at a time | active |
| D72 | 2026-12-19 | Close confirmation, a way out of a failed build, SECURITY.md for the launcher | active |
| D73 | 2026-12-19 | Controller profiles and key rebinding in the launcher, one folder the game reads | active |
| D74 | 2026-12-21 | The missed function is seeded in the pack; a release without the seed is refused | active |
| D75 | 2026-12-21 | A moved ChronoVan folder repairs its Python environment by itself | active |
| D76 | 2026-12-21 | The launcher updates itself, with a rollback | active |
| D77 | 2026-12-22 | The launcher caps its frame rate (#11) | active |
| D78 | 2026-12-23 | L and R: the F10 choice holds until the launcher binds them | active; two sentences corrected by D79 |
| D79 | 2026-12-24 | The launcher edits the F10 input options | active |
| D80 | 2026-12-25 | The mouse buttons are set in keyboard.ini, button first | active |
| D81 | 2026-12-25 | The launcher is decorated at Christmas | active |
| D82 | 2026-12-25 | The launcher compares the build with its inputs | active |
| D83 | 2026-12-25 | A rollback past the input copies deletes them | active |
| D84 | 2026-12-25 | The frame rate is a setting, 30 to 240 or no limit | active |
| D85 | 2026-12-25 | The language is set in the launcher | active |
| D86 | 2026-12-25 | VSync above 60 FPS is a launcher option | active |
| D87 | 2026-12-25 | The game's waits last as long as it asks on Windows | active |
| D88 | 2026-12-26 | The mouse starts past the game's dead zone, and holds the aim in Bentley's hacking game | active |
| D89 | 2026-12-26 | Reset clears the F10 options, and the launcher keeps lines it does not know | active |
| D90 | 2026-12-26 | Where the render thread's time goes: first cut and a sampler | active |
| D91 | 2026-12-26 | Button prompts that follow the device: replace cells of the font sheets, starting with one glyph | active |
| D92 | 2026-12-26 | All the button prompts, in v0.4.0 | active |
| D93 | 2026-12-31 | The launcher is decorated at New Year | active |
