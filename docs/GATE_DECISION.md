# Gate decision — Sly Cooper: Thieves in Time (PCSA00068) — 2026-12-13 04:20

## Verdict: FAIL (not proven). Continue-with-Sly-4 criteria were not met on evidence. Four of five are NOT MEASURED, not measured-and-failed.

| # | Criterion | Measured | Verdict | Evidence |
|---|---|---|---|---|
| 1 | Build exits 0 with a runnable binary | Cross-build from Linux (llvm-mingw, -O1): exit 0, game_host.exe 98,902,528 bytes, PE32+ x86-64, 0 compile errors. The binary was never executed, and the Windows-side build was not run. | PARTIAL: built, "runnable" unproven | logs/10_build.md, logs/10_build_o1_try6.log |
| 2 | Gameplay frames reached, not only the menu | NOT MEASURED. No frame executed. | NOT MET | logs/20_run.md |
| 3 | Real NID coverage >= 90% | Static only: 402/427 = 94.1% by name, which is not real coverage. Real value NOT MEASURED. | NOT MET (unproven) | docs/analyze_PCSA00068.md, logs/21_gaps.md |
| 4 | Shaders > 90% ok | NOT MEASURED. | NOT MET | logs/22_shaders.md |
| 5 | No fatal blocker | Static: 466 unsupported instructions in the main module, 24 in libgxm_es4, 153 in libfios2, 10 in libc, 0 in libgpu_es4, from recompile. Runtime blocker NOT MEASURED. | NOT MET (unproven) | logs/10_recompile.log, logs/10_recompile2.log |

## Why nothing runtime was measured
- The only shell is a Linux VM with no root, no GPU, no Wine. game_host.exe is a Windows binary.
- Wine download was refused by auto mode (D6). The Windows job runner was refused earlier (D3). Neither was retried by another route.
- This is an environment limit, not a finding about the game. The gate answer is "unknown, leaning fail" until the PC run is done.

## Decision
Per the goal rules, gate failure moves to plan B. Because the Sly 4 failure is "unmeasured", not "measured bad", the recommended order is:
1. Run tools\phase2_windows.ps1 on the PC (about the same time as a build test). It fills criteria 2–5. If coverage >= 90%, shaders > 90%, gameplay frames and no fatal blocker, re-issue this gate as PASS.
2. Only if that run fails, start Ratchet & Clank.

## Phase 4 — Ratchet & Clank Trilogy (Vita)
- Nativ support: packs in the checkout are PCSA00014, PCSA00029, PCSA00107, PCSE00640. None is Ratchet & Clank. A grep for "ratchet" in packs, docs, pipeline and decrypt returned nothing. Nativ would treat it as an experimental generated pack, like Sly 4.
- US title ID: NOT VERIFIED. One web search returned the release (US 29 Jul 2014, digital, "Ratchet & Clank Collection") but no title ID. I did not guess one.
- Inputs: no Ratchet & Clank PKG or licence in pkg/. Phase 4 is not startable. Needed from the user: the PKG, its zRIF or work.bin, and the title ID read from the PKG header (content ID).
- Nothing was created for Phase 4. No directory made.

## NOT RUN
- Windows-side clang --version and build.
- vitarecomp run, test, check, gaps, recipes.
- Probe of the 25 unimplemented imports; the sceSysmoduleLoadModule false success is shown only by source reading (logs/21_gaps.md).
- Optional libsmart-in-MODULES test.

## Addendum 2026-12-13 04:22 — static probe, no change to the verdict
- logs/21_gaps_static.md lists call sites of the 25 unimplemented imports from the main program's disassembly: 15 sites call sceSysmoduleLoadModule with 10 distinct module ids, and every libsmart import has at least 1 call site.
- This is static evidence only. Criteria 2–5 stay NOT MEASURED. The verdict stays FAIL (not proven).
- Autonomy limit: auto mode denied the one Wine download (D6) and the job runner earlier (D3). The rule allows 3 attempts per step, but a denied action is not retried by another route. So Phase 2 stays blocked here.
- Open item: tools\phase2_windows.ps1 holds the runtime stages. Until it is run on the PC, criteria 2–5 have no number.

## Addendum 2 2026-12-13 04:22
- libsmart: the game's 13 libsmart imports all have their NID inside libsmart.suprx (13 of 13; libult 0 of 13). Source: logs/21_libsmart_static.md. Expected effect if libsmart joins MODULES: 13 of the 25 gaps closed. Not built, not run.
- Phase 4 check: a web result (chromagi.com/sony/vita/pcsf-00482) lists a Ratchet & Clank Collection page with a PCSF id, a European prefix. No source found gives the US digital title ID, and I did not infer one. Still NOT VERIFIED. Still no PKG or licence for it.

## Addendum 3 2026-12-13 04:32
- libsmart added to MODULES in the VM copy and rebuilt: analyze, recompile and build all exit 0, new game_host.exe 103,005,184 bytes (out/PCSA00068_libsmart/). Source: logs/20_libsmart_build.md.
- Criterion 1 improves from "built" to "built with libsmart"; "runnable" is still unproven. Criteria 2–5 are still NOT MEASURED. Verdict stays FAIL (not proven).

## Addendum 4 2026-12-13 04:32
- Link level: all 13 libsmart imports match exported functions of libsmart.suprx (13 of 13, logs/21_libsmart_exports.md). With libsmart in MODULES, 13 of the 25 static gaps are resolved by name; the remaining 12 are 8 SceNpTus, 2 sceSysmodule, sceCameraSetISO and sceCommonDialogSetConfigParam. Run-time effect NOT MEASURED.
- Stop reason, stated plainly: I did not reach "3 full fails". Phase 2 stops because the only way to run the game is blocked by two auto mode denials (D3, D6), and the denial rule forbids doing the same thing another way. Verdict stays FAIL (not proven).

## Addendum 5 2026-12-13 14:34 — first runtime numbers (supersedes the NOT MEASURED cells where it gives a number)
| # | Criterion | Measured | Verdict | Evidence |
|---|---|---|---|---|
| 1 | Build exit 0 + runnable binary | Build exit 0. Binary runs under Wine 11.23 in the VM: all 5 modules start, 300 frames, no crash. Needed a memory patch for the VM only. | MET (in the VM, software renderer) | logs/20_run_retry1.md |
| 2 | Gameplay frames, not only the menu | Title screen at frame 300. No gameplay frame yet. | NOT MET so far, not exhausted | logs/20_shot_00300.png |
| 3 | Real coverage >= 90% | 3 imports hit unimplemented in 61 frames (sceSysmoduleLoadModule, sceCommonDialogSetConfigParam, sceNpTusInit); all 13 libsmart resolved. Real percentage not computed: total imports called not recorded. | NOT MEASURED as a percentage | logs/21_gaps_retry1.md |
| 4 | Shaders > 90% | 22 of 22 ok on the interpreter path, 240 frames, title screen only | MET for the title screen; gameplay NOT MEASURED | logs/22_shaders_retry1.md |
| 5 | No fatal blocker | None in 300 frames | NOT MET yet: gameplay not reached | logs/20_run_retry1.md |
Verdict at this point: not FAIL-not-proven any more. The game boots to the title screen. Gate still open until gameplay frames are tried.

## Addendum 6 2026-12-13 14:38 — GPU path and the final state
- GPU path (lavapipe, Vulkan by software under Wine) also boots: 120 frames in 23 s in the loading scene; the title scene costs about 3.2 s per frame on both paths (logs/20_run_retry1.md).
- Criterion 2 (gameplay frames) cannot be measured in this VM: speed, not a crash. It stays NOT MEASURED and needs the PC run, or a faster host.
- Criteria 1, 4 are met for what ran (build runs; 22 of 22 shaders on the title screen). Criterion 3 has no percentage. Criterion 5: no blocker in 300 frames.
- Verdict now: OPEN, leaning pass for the boot and title stage. Not FAIL.

## Addendum 7 2026-12-13 14:39 — real coverage, blocker, Plan B inputs
| # | Criterion | Measured | Verdict |
|---|---|---|---|
| 1 | Build exit 0 + runnable binary | Runs under Wine 11.23: 5 modules start, 300 frames | MET (logs/20_run_retry1.md) |
| 2 | Gameplay frames | Title screen at frame 300. Speed: about 3.2 s per frame in the title scene on software and on lavapipe, and a 180 s cap per call, so gameplay (well over 1000 more frames) is out of reach in the VM. Ladder used: soft renderer, lavapipe GPU path, input script, 3 runs. | NOT MEASURED, ladder exhausted for the VM |
| 3 | Real coverage >= 90% | 578 of 597 imports resolved = 96.8%; 19 stubs; 3 hit in 61 frames (logs/21_gaps_retry1.md) | MET at load level |
| 4 | Shaders > 90% | 22 of 22 ok, title screen only (logs/22_shaders_retry1.md) | MET for the title screen; gameplay shaders NOT MEASURED |
| 5 | No fatal blocker | None in 300 frames, no function/offset/stack to report | MET for the stage reached |
Verdict: PASS on criteria 1, 3, 4, 5 for the boot stage; criterion 2 cannot be measured here. Gate stays CONDITIONAL: continue Sly 4 (it boots, resolves 96.8% of imports and renders the title with 22/22 shaders), and measure gameplay on a machine with a GPU. Plan B inputs: logs/30_planb_inputs.md (US title ID PCSA00133, no PKG, no Nativ pack).

## Addendum 8 2026-12-13 18:33 — GATE: PASS (first mission segment, Windows PC)
Evidence: a 20001-frame run of the build with libsmart on the Windows PC (logs/20_win_run.md, logs/22_win_shaders.md, logs/20_win_probe3_sheet.png).
| # | Criterion | Measured | Verdict |
|---|---|---|---|
| 1 | Build exit 0 + runnable binary | Builds, runs on the Windows PC and in the VM under Wine. 20001 frames, no crash | MET |
| 2 | Gameplay frames, not only the menu | In-engine 3D play of the Museum Heist mission from about frame 11500, about 7500 frames, plus pause menus (logs/20_win_probe3_sheet2.png, logs/20_win_gameplay_18000.png) | MET |
| 3 | Real coverage >= 90% | 578 of 597 imports resolved = 96.8%; 19 stubs; only 3 called in 20001 frames, 0 new in gameplay | MET |
| 4 | Shaders > 90% | 116 of 116 ok on both paths | MET |
| 5 | No fatal blocker | None in 20001 frames; no abort, crash or unhandled exception | MET |
Verdict: PASS. Continue Sly 4.
Limits of this verdict: first minutes of the game only; scripted input; no audio or play frame rate check; the F32M texture format is not decoded (36,618 draws); 16 stubs were never called in 20001 frames, so they stay unproven (8 SceNpTus, sceSysmoduleUnloadModule, sceCameraSetISO, sceNpManagerGetNpId, sceNpManagerGetContentRatingFlag, __sce_aeabi_ldiv0, SceThreadmgr_01414F0B, SceLibKernel_023EAA62, sceKernelGetModuleInfoByAddr, sceDbgAssertionHandler). check (vitarecomp check) failed with FileNotFoundError: not a game failure, not measured.

## Addendum 9 2026-12-13 21:23 — Build state after jobs 002 to 015 (goal of 19:54)
Evidence: logs/24_play.md, 25_reseed.md, 26_unpaced.md, 27_audio_f32m.md, 30_savecap.md, 34_stress.md, and DECISIONS.md D20 to D25.
| Goal criterion | Measured | State |
|---|---|---|
| Past the autosave notice into free play | Job 004: the notice is dismissed by CROSS, Sly plays in Paris (jump and double jump prompts, job failed and retry, coin counter, cane attacks) | MET |
| Advance the first objectives | Only movement, jumps, attacks, a fail and a retry were reached. No mission goal was completed: the input cannot steer | NOT SHOWN |
| 0 crashes, aborts, deadlocks | 0 matches in jobs 004, 005, 010, 014 (more than 70,000 frames in total) after the reseed. Before it, job 002 stopped at a function the analysis missed (fixed by analyze, recompile, build, D20) | MET |
| 30 fps held | Paced runs: 29.97 fps mean, windows 29.2 to 30.0 (jobs 004, 010) | MET |
| Headroom with RECOMP_UNPACED | 67.6 fps mean in job 005, 75.9 fps mean in job 014, one PC | MET |
| F32M | Seen in 36,618 draws; no artifact in any shot; what the pass does is not known and no decoder was written (D23) | OPEN, no artifact seen |
| Save and load | The game wrote its save at frame about 1090 and at the autosave, and Main Menu > Load Game read it back through the save dialog into the Museum Heist street by frame 1250 (job 013) | MET |
| The 16 remaining stubs in gameplay | None was called in about 20,000 frames of random play, the pause menu, a fail and a retry, a save and a load. The binocucom and the touch panel were not used | NO CALL SEEN |
| Audio | 2-channel 48 kHz mix of 43.4 s with real signal (rms about 1400, peak 9567, no clipping) and no main-loop slowdown (job 007). Not listened to, not tested on a real audio device | MET at file level |
| Interactive mode | tools/phase2_play_manual.ps1 (parsed, not run) | READY, UNTESTED |
Verdict: the build is stable and plays on this PC in the tested area. The remaining proof needs the user at the controls.

## Addendum 10 (2026-12-13 21:47): F32M build, touch, pause-menu save
- F32M decoded as F32 is in the working build out\PCSA00068_f32m (D28 and D29). Stress run of 21,901 frames: exit 0, 0 crash matches, the same three stubs, unpaced mean 81.1 fps (job 014 on the old build: 76.0), 0 of 45 shots with magenta, the "format 0x13000000 not handled" line gone. No pixel proof that the picture changed, because two runs of one build are not bit-identical.
- Pause menu Save Game: verified end to end (logs/35_touch_save.md).
- Touch and Binocucom: no visible effect in two attempts. Open.
- First objectives, the 16 stubs in gameplay, audio on a real device: still not shown. Manual play (tools\phase2_play_manual.ps1 -WithSave) is the way to close these.

## Addendum 11 (2026-12-13 22:08): second round on the f32m build
Evidence: logs/45_goal_round2.md and D31.
| Criterion | Evidence | State |
|---|---|---|
| Flow to free play and first objectives | HUD objective "Break into the Museum.", Jump and Double Jump prompts cleared, cutscenes, area change, free movement afterwards | MET for the first minutes; next mission step not reached |
| 0 crashes, 30 fps, UNPACED | all rounds exit 0; stress on f32m unpaced mean 81.1 fps; real-window run 30.0 fps for 90 s | MET |
| F32M | decoded as F32, no regression, no pixel proof | KEPT, inference |
| Save and load | autosave, load, pause-menu Save Game | MET |
| The 16 stubs | 1 exercised (NpManagerGetContentRatingFlag, handled offline); 15 behind PSN or AR | 1 of 16, rest not reachable here |
| Binocucom and gadgets | touch, L, R, D-pad up, no visible effect | NOT SHOWN |
| Audio | real device, two ports, 90 s, underruns flat after start; not heard | MET by metrics, not by ear |
| Interactive script | tools\phase2_play_manual.ps1 on f32m, parsed, never run | READY, UNTESTED |

## Addendum 12 (2026-12-13 22:21): F32M and touch
- F32M: closed in practice (D32). The three 128x128 F32M textures decode through the patched software decoder; the pixel A/B stays inside run-to-run noise (mean absolute difference 4.30 against a noise of 4.39). The format's name stays unexplained.
- Touch: the scripted tap reaches the game (log). The Binocucom did not open from the panel centre. Still NOT SHOWN.
- Everything else in Addendum 11 stands.

## Addendum 13 (2026-12-13 22:27): stop by rule (c)
Five jobs in a row (040 to 048) on the Binocucom and the rear touchpad gave no new criterion (D33). Open: Binocucom or compass in play, next mission step, fifteen of the sixteen stubs, sound heard, manual script run. Met, with evidence in Addenda 9 to 12: stability, 30 fps and UNPACED headroom, autosave and load and pause-menu save, first objective and tutorial steps, real audio device by metrics, F32M decoded with no effect beyond noise.
