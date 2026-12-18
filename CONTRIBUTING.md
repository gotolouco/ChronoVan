# Contributing to ChronoVan

Thanks for helping. Three rules come before everything else:

1. **No game content in Git, ever.** No executables, `.img` / `.dll` builds, PKG, RIF, PUP, saves, screenshots of
   protected material beyond the short captures in `assets/media/`, audio, dumps or keys. `.gitignore` is the
   authority; if it misses something, fix `.gitignore` in the same pull request.
2. **Runtime changes are patches.** Never commit `tools/nativ/` (it is a separate, ignored clone). Changes to Project Nativ
   go into `patches/<name>/` as a diff against the commit pinned in `tools/nativ.lock`, and into `patches/set.json`.
3. **Windows PowerShell 5.1 is the target.** The runner, `jogar.bat` and CI use 5.1.

## Branches
| Branch | For | Receives |
|---|---|---|
| `developer` | All work: patches, probes (`tools/phase2_*`), fixes, docs, the PowerShell flow | Every pull request |
| `main` | Players: the stable state and the Launcher | Validated releases (merge from `developer` + tag) and Launcher updates |

- **Every pull request targets `developer`.** Pull requests with patches, probes or fixes against `main` are retargeted.
- A runtime patch reaches `main` only when it is in every set of `patches/set.json` on `developer`, validated on the
  play build, and recorded as a decision (`DECISIONS.md`).
- `README.md` differs between the branches: `main` keeps the player README. When merging `developer` into `main`, keep
  `main`'s `README.md`.
- Paths marked `export-ignore` in `.gitattributes` stay in Git but are left out of the release source archives.

## Pull requests
- Branch from `developer` (`fix/...`, `feat/...`, `docs/...`); open a pull request to `developer`.
- Small, atomic commits, one finding or change each, with an imperative title and a prefix:
  `fix:`, `feat:`, `docs:`, `ci:`, `chore:`, `refactor:`.
- CI must be green: the PowerShell parse check and the Markdown link check.
- A decision that changes behaviour gets an entry in `DECISIONS.md` (Pick / Reason / rollback) and a row in
  `docs/decisions/INDEX.md`.

## PowerShell scripts
- No `#Requires -Version 7`; use `Set-StrictMode -Version Latest` (via `tools/lib/common.ps1`) and `-ErrorAction Stop`
  where a failure must stop the script.
- Dot-source `tools/lib/common.ps1`, call `Assert-Project`, and take the title and paths from `project.psd1`;
  do not hard-code the title ID or `%LOCALAPPDATA%`.
- In strings, write `${name}:` when a colon follows a variable (`"$name:"` is parsed as a drive-qualified variable).
- Variable names are case-insensitive: do not name a variable `$p`, `$cfg` or `$root` differently from what
  `common.ps1` sets (`$script:P`, `$script:Cfg`, `$script:Root`).
- Keep `*.ps1` and `*.bat` in CRLF and Markdown in LF (`.gitattributes` does it on checkout).

## Patches (`patches/set.json`)
- `base` must equal `Commit` in `tools/nativ.lock`.
- Add the file under `files`, its place under `order`, and its relations under `rules`:
  `replaces` (never applied together), `requires` (must come before it), `contains` (already included in it),
  `onlyOn` (platform-specific).
- Each set under `sets` is applied in `order`; `tools/build.ps1 -Set <name> -WhatIf` checks every patch with
  `git apply --check` on the base sources without touching anything. Run it before you open the pull request.

## Checks before a pull request
```powershell
powershell -ExecutionPolicy Bypass -File tools\phase2_syntax_check.ps1          # must print "0 with errors"
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Pkg <pkg> -Rif <rif> -Pup <pup> -Set shadow -WhatIf
```

## Bug reports
Use the *Bug report* issue template and attach the ZIP from:
```powershell
powershell -ExecutionPolicy Bypass -File tools\collect-diagnostics.ps1
```
It holds logs, GPU / CPU names, the play build hash and the Nativ lock; your home folder is replaced by `%USERPROFILE%`.
Open the ZIP and read it before you attach it. Questions that are not bugs go to
[Discussions](https://github.com/gotolouco/ChronoVan/discussions).

By contributing you agree that your contribution is licensed GPL-2.0-or-later ([NOTICE.md](NOTICE.md)) and that you
follow the [Code of Conduct](CODE_OF_CONDUCT.md).
