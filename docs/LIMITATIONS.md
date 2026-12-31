# Limitations

What does not work, or works only in part, in the current play build (`builds.json`, status `play`). Source of each row: the
decision log ([DECISIONS.md](../DECISIONS.md), index in [decisions/INDEX.md](decisions/INDEX.md)) and the reports in `logs/`.

| Feature | State | Stub / cause | Effect in the game |
|---|---|---|---|
| PSN online features (`SceNpTus`) | Not supported | 8 imports without an implementation | Online menus answer as offline; play is not affected |
| Cross-Save / cloud download | Not supported | `sceNpManagerGetContentRatingFlag` reached from the Cross-Save menu (D31) | The game shows its own offline dialog and carries on |
| AR camera (AR Treasures) | Not supported | `sceCameraSetISO`; the AR module `libsmart` is recompiled (D9), but no camera is emulated | AR menus cannot start a session |
| Other unimplemented imports | Partial | 578 / 597 imports resolved (96.8 %); 3 stubs are called in every run (listed in `gaps.json`), 16 others were never reached by any probe | No crash or visible effect seen in 20,000+ frame runs |
| Front touch, Binocucom icon | Works with a shortcut | A mouse tap is Alt + click; the icon tap is mapped to F3 / L3 (`patches/touch_hotkey`, D34, D41) | Use F3 / L3 to open the Binocucom |
| Rear touch | Works | Right mouse button, or the controller touchpad with R1 held | Not tested beyond scripted taps (D33) |
| Mouse buttons | Works with limits | Five buttons can be set in the launcher, and only while the game holds the mouse; the wheel cannot be bound (D80) | Use a key |
| DualShock 3 | Untested on hardware | The mapping and the profile are covered by the launcher's selftest only; no real pad has been tried | Use another pad if it misbehaves |
| Lighting: hard-edged shapes | Fixed | Shadow quad near Sly (D53, D55); shards, laser rectangle and light cones came from instanced draws (`patches/gxm_instancing`, D69) | None seen on the play build |
| Lighting: lamp glow | Fixed | Its F32M shadow input read as zeros; the atlas fix is in the play build (D52, D54) | None seen on the play build |
| Run-to-run repeatability | Limited | Two identical runs differ even on the fixed clock (D28, D47) | Pixel A/B only works on still scenes |
| Performance | Works | 30 FPS by default; 120 and 144 hold in light scenes on the dev PC (Ryzen 5 5500 + Radeon RX 7600), heavy scenes dropped to about 100-130 in play (D84), before the change of D90; the stress benchmark averages 192, lowest 137 | Numbers are not a baseline for other machines |
| Picture above 60 FPS | Works with limits | Where the driver has no mailbox mode (AMD on Windows) the window presents without vsync (D84) | The picture can tear; use **VSync above 60 FPS** in the launcher (D86), or a limit of 30 or 60 |
| Other regions and versions | Untested | Only PCSA00068 (USA) 1.00 is in `overrides/PCSA00068/pack.toml` | Other dumps may not import or may mis-hook |

## The updater (beta)

- It updates only releases that carry a `manifest.json` (v0.3.1 and later), so v0.3 and older are updated by hand.
- The launcher knows a build is old from the copies `tools\build.ps1` keeps in `out\<build>.inputs`. A build made another
  way (the `phase2_` scripts, or by hand) writes none: the launcher goes by the copies an earlier build left and, with none,
  asks for a **Rebuild**. `tools\phase2_play_manual.ps1` still runs it.
- If you go back to v0.3.2 **by hand** (its zip extracted over the folder) and rebuild there, press **Rebuild** again once
  you update: v0.3.2 does not refresh those copies, so the launcher can take the old build for a current one (D83).
- A release that needs another Project Nativ (`Commit` or `NativRelease` in `tools\nativ.lock` changed) is refused:
  download it and extract it into a new folder.
- A folder you cannot write to (Program Files, a read-only drive) is refused. So is a Git checkout: use `git`.
- Files you changed that the release also ships are replaced. **Roll back** keeps only the one previous version.
- Power lost in the short moment when `ChronoVan.exe` is renamed can leave the folder without it. Then run, in that
  folder, `powershell -ExecutionPolicy Bypass -File tools\update.ps1 -Rollback`, or extract the release over it.
- `logs\update.log` says what the updater did. `-Force` lets it run on a Git checkout and **overwrites your work**.

## A function the analysis missed (exit code 2)

ChronoVan is built from the game's code ahead of time. The analysis that finds every function can miss one that the game
calls only in some situations. When the game reaches such a function it stops with exit code 2, and the log (the
launcher's Log panel, `session.log`) has a line like this:

    the run found a function the analysis missed: 0x8165924c thumb in seeds.txt (re-run analyze, recompile, build)

The fix is to list the address in the pack, in `overrides\PCSA00068\pack.toml`, as one setting: words `address:kind`
separated by spaces, with no commas.

    FUNCTION_SEEDS = "0x8165924c:thumb"

Then the game is built again. The release zip carries the pack, so players get the fix in the next release.
The address `0x8165924c` is already in it.

If a player sees this on a new address:

1. The launcher shows the address and a **Copy address** button after the game stops. Send it with a problem report
   (Diagnostics), or attach the log. The report's template has a field for the line.
2. A maintainer runs `tools\seed-check.ps1 -Log <the log file>`: it prints the new `FUNCTION_SEEDS` line, and `-Apply`
   writes it into the pack and checks it.
3. `tools\check-pack.ps1` must pass before a release. `tools\release.ps1 -Version vX.Y.Z` runs it first, and so does
   `launcher\build.ps1 -Package`: a pack without a seed stops the release.

A line that ends in a module name instead of `seeds.txt` (for example `libc.txt`) is a seed of a firmware module. Its
number is an offset in that module, it does not go in the pack, and it belongs to Project Nativ.
