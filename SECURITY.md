# Security policy

## Scope
In scope: the scripts in `tools/`, `jogar.bat`, the CI workflow, and the runtime patches in `patches/` (for example a
script that runs an untrusted file, writes outside the project or the Nativ library, leaks local paths or credentials,
or a patch that corrupts memory). Out of scope: Project Nativ itself (report to its repository) and the game.

## Reporting a vulnerability
Use GitHub's private reporting: **Security** tab, then **Report a vulnerability**
(<https://github.com/gotolouco/ChronoVan/security/advisories/new>). Do not open a public issue for it.
Include the script or patch, the steps, and what an attacker gains. You will get an answer as soon as the maintainer
can; fixes are released as a normal commit with credit, unless you ask otherwise.

## Game files are never accepted
ChronoVan does not distribute the game and does not accept any of its files. **Do not attach or link** to issues,
pull requests, discussions or security reports: PKG, RIF licences, PUP firmware, decrypted files, `game_host.exe`,
`.img` or `.dll` builds, saves, memory or texture dumps, or keys. Such attachments are deleted. A log or the ZIP from
`tools/collect-diagnostics.ps1` is enough; read it first, and remove anything personal.
