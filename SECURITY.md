# Security policy

## Scope
In scope: the scripts in `tools/`, the launcher in `launcher/`, the CI workflow, and the runtime patches
in `patches/` (for example a script that runs an untrusted file, writes outside the project or the Nativ library, leaks
local paths or credentials, or a patch that corrupts memory). Out of scope: Project Nativ itself (report to its
repository) and the game.

## Reporting a vulnerability
Use GitHub's private reporting: **Security** tab, then **Report a vulnerability**
(<https://github.com/gotolouco/ChronoVan/security/advisories/new>). Do not open a public issue for it.
Include the script or patch, the steps, and what an attacker gains. You will get an answer as soon as the maintainer
can; fixes are released as a normal commit with credit, unless you ask otherwise.

## What the launcher downloads and runs
The launcher has no network code of its own: it opens links in your browser and starts PowerShell scripts from this
folder, hidden. Two scripts download: the updater, described below, and `tools/setup.ps1`, which **Build** runs when
Project Nativ is not installed yet. Setup downloads only after a window has told the player what and how much (about
300 MB) and the player said Install, and only these three items:

| What | From | Goes to |
| --- | --- | --- |
| MinGit, only when `git` is not on your PATH | `github.com/git-for-windows/git` releases | `tools/git` |
| Project Nativ source, fetched as one commit (`git fetch --depth 1`) | `github.com/TheLostPantheon/nativ` | `tools/nativ` |
| The Nativ release zip: llvm-mingw toolchain, SDL3, ffmpeg, zlib and a Python from python-build-standalone (`install_only` build) | the same repository's releases | `tools/nativ/toolchain`, `tools/nativ/python` |

- **Pinned.** `tools/nativ.lock` names the Nativ commit, the release tag, and the SHA-256 of the Nativ release zip and of
  the MinGit zip. A download whose hash differs is deleted and setup stops with `checksum mismatch`; nothing from it is
  unpacked. Zip entries with `..`, a drive or an absolute path are refused. Everything is unpacked into a `.partial`
  folder first and renamed only when complete. Downloads are cached in `%TEMP%\chronovan_setup`.
- **What the pins do and do not cover.** They stop a download from changing after the pin was made, or arriving damaged.
  They do not prove the pinned files are harmless: the toolchain, the Python and the Nativ code are third-party
  programs that you run as yourself. The maintainer changes a pin only in a reviewed commit. The Nativ release hash
  matches the `SHA256SUMS` published with that release; the MinGit hash is the digest GitHub shows for that asset.
- **Rights.** Nothing needs administrator rights. Setup writes under the project folder and `%TEMP%\chronovan_setup`;
  it changes `PATH` only inside its own process. The launcher keeps its settings in
  `%LOCALAPPDATA%\ChronoVan\Launcher\launcher.ini` and its logs in `logs/launcher`.
- **Cancel helper.** `ChronoVan.exe --ctrl-c <pid>` sends Ctrl+C to one process, and only if that process is a running
  `powershell.exe`. It does nothing else.
- **No game files leave your PC.** The PKG, RIF and PUP are read from where you picked them; nothing is uploaded.

To check a pin yourself, compare the hashes in `tools/nativ.lock` with the release page of each project before you run
Build.

## The updater (beta)
`tools/update.ps1` is the only thing that replaces ChronoVan's own files, **including `ChronoVan.exe` and `SDL3.dll`**.

- **What it asks for, and when.** At most once every 6 hours, when the launcher starts, it asks the GitHub API for the
  tag of the latest release of `gotolouco/ChronoVan`. Nothing is sent besides the request itself. Settings > **Check for
  new versions** turns this off.
- **Nothing is downloaded without a click** on **Update to vX (beta)**.
- **Digest.** The download is compared with the SHA-256 that GitHub publishes for that release asset. No digest, or a
  different one, and nothing is installed. The zip's `manifest.json` then names every file and its SHA-256, and only
  those paths are written. It may not name `out/`, `logs/`, `pkg/`, `firmware/`, `jobs/`, `.git/`, `tools/git/` or
  `tools/nativ/`.
- **What the digest does not cover.** The digest and the zip come from the same place. It catches a damaged or swapped
  download, **not a compromised GitHub account**: whoever can publish a release can publish a matching digest, and the
  updater runs that code as you. The builds are not signed. If that risk is too much, turn the check off and download
  releases by hand.
- **Unsigned programs.** Microsoft Defender or SmartScreen may warn about or quarantine a new `ChronoVan.exe`. If the new
  version does not start, restore it from Defender's history only if its SHA-256 matches the `ChronoVan.exe` one on the release page, or use
  **Roll back**.
- **A local zip** (Settings > **Update from a zip**) is checked against the `.sha256` file beside it. That proves the
  zip was not damaged, not who made it.

## Game files are never accepted
ChronoVan does not distribute the game and does not accept any of its files. **Do not attach or link** to issues,
pull requests, discussions or security reports: PKG, RIF licences, PUP firmware, decrypted files, `game_host.exe`,
`.img` or `.dll` builds, saves, memory or texture dumps, or keys. Such attachments are deleted. A log or the ZIP from
`tools/collect-diagnostics.ps1` is enough; read it first, and remove anything personal.
