# Archived probes

Scripts from earlier stages of the port, kept for reference and for the decision log ([DECISIONS.md](../../DECISIONS.md),
index in [docs/decisions/INDEX.md](../../docs/decisions/INDEX.md)), which cites them by name. They are superseded:
the build scripts by `tools\build.ps1 -Set`, the probes by the closed goals noted in the index (F32M, Binocucom, stubs,
first runs). `tools\runner.ps1` only runs scripts placed directly in `tools\`, so nothing here can be queued; several of
them also expect files that are no longer tracked (`tools\patches\*\orig`). Move one back to `tools\` before you use it.
