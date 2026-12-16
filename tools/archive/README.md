# Archived probes

Scripts from earlier stages of the port, kept for reference and for the decision log ([DECISIONS.md](../../DECISIONS.md),
index in [docs/decisions/INDEX.md](../../docs/decisions/INDEX.md)), which cites them by name. They are superseded:
the build scripts by `tools\build.ps1 -Set`, the probes by the closed goals noted in the index (F32M, Binocucom, stubs,
first runs). `tools\runner.ps1` only runs scripts placed directly in `tools\`, so nothing here can be queued; several of
them also expect files that are no longer tracked (`tools\patches\*\orig`). Move one back to `tools\` before you use it.

Merged after v0.1-in-game (their behaviour lives on in a parameterized script):

| Archived | Now |
|---|---|
| `phase2_gxp_dis2.ps1`, `phase2_gxp_dis3.ps1`, `phase2_gxp_dis4.ps1` | `tools\phase2_gxp_dis_prog.ps1 -Fprog <hex> -Vprog <hex> -Tag dis2` (or `dis3`, `dis4`) |
| `phase2_shadow_check.ps1` | `tools\phase2_bug_sweep.ps1 -InputFile shadow_check.txt -Build PCSA00068_shadow -Prefix shadowchk` |
| `phase2_fps_probe.ps1` | `tools\bench.ps1 -Mode paced` |
| `phase2_unpaced_probe.ps1` | `tools\bench.ps1 -Mode unpaced` |
| `phase2_stress_probe.ps1` | `tools\bench.ps1 -Mode stress` |
