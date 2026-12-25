# ChronoVan — Building

Reproducible steps to go from **your own** copy of the game to a native Windows build. Every input below is supplied
by you and stays out of git (`.gitignore`). Paths are relative to the repository root unless noted.

## 1. Requirements

| Item | Notes |
|---|---|
| Windows 10/11 x64, Vulkan-capable GPU | The runtime draws GXM through Vulkan via SDL 3 |
| Git, Python 3.12 | `py -3.12`. Do not rely on `python` in PATH (may be 3.10) or `python3` (Store stub) |
| Project Nativ | Cloned into `tools\nativ` (tested at `1707e5053045694b11986464cfa5819efdcf0e70`) |
| Nativ Windows toolchain | `tools\nativ\toolchain\` copied from Nativ's Windows release (llvm-mingw 20261006, SDL 3.4.16, zlib, FFmpeg 7.1.1). MSVC / CMake are **not** used |

## 2. User inputs (never commit these)

| Input | Where to put it | Check |
|---|---|---|
| Game PKG, PCSA00068 (USA) 1.00 | `pkg\<name>.pkg` | magic `7F 50 4B 47`, content ID `UP9000-PCSA00068_00-0000000000000000` |
| Licence (NoNpDrm RIF, 512 bytes) | `pkg\<file>` (no extension needed) | same content ID; Nativ's `looks_like_licence` accepts it as is, no `work.bin` rename |
| Firmware update `PSVUPDAT.PUP` | `firmware\PSVUPDAT.PUP` | 3.74 used here |

Record your own SHA-256 hashes (`Get-FileHash`) in a local note; do not commit them alongside file names you got
from elsewhere.

## 3. Set up Nativ

The launcher does this by itself on the first Build. By hand, the same in one command:

```powershell
powershell -ExecutionPolicy Bypass -File tools\setup.ps1          # -WhatIf: only says what it would do
```

`tools\setup.ps1` installs, from downloads pinned with their SHA-256 in `tools\nativ.lock`: a portable Git (MinGit) in
`tools\git` (Assert-Project puts it first on PATH), Project Nativ at the locked commit in `tools\nativ`, the toolchain
and Python of Nativ's Windows release made from that same commit (`NativRelease`), and `tools\nativ\.venv` made from
that Python. A part that already exists is left as it is, so an existing checkout is never touched. It downloads about
300 MB once and needs no administrator rights. Manual equivalent:

```powershell
git clone https://github.com/TheLostPantheon/nativ tools\nativ
cd tools\nativ
git checkout 1707e5053045694b11986464cfa5819efdcf0e70
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
# copy the release's toolchain\ folder to tools\nativ\toolchain\
```

Nativ keeps its library in `%LOCALAPPDATA%\ProjectNativ\Nativ\library` (D2). Set `ATIV_DUMP` to that folder when
running the pipeline by hand.

## 4. Apply the project patches

From `tools\nativ` (see [../patches/README.md](../patches/README.md) for what each does):

```powershell
git apply --ignore-whitespace ..\..\patches\f32m\f32m.diff
git apply --ignore-whitespace ..\..\patches\touch_hotkey\touch_hotkey.diff
git apply --ignore-whitespace ..\..\patches\diag\skip_fprog.diff   # optional, diagnostic only
```

The three patches above are the incremental form. `patches\shadow_build\shadow_build.patch` is the same F32M and touch hotkey edits plus the atlas edits (D52) as one cumulative diff: apply it **instead of** `f32m` and `touch_hotkey`, never with them. `patches\bugmark_f11` and `patches\diag_effects` go on top of it, in that order (`diag_effects` already contains `skip_fprog`).

`tools\phase2_build_shadow.ps1` does this for the shadow build: it restores the base sources of the five patched files from commit `1707e50`, applies `shadow_build.patch`, builds into `out\PCSA00068_shadow` and puts your working files back afterwards. It needs `git` on the PATH (2.23 or later, for `git restore`).

`--ignore-whitespace` covers CRLF checkouts. Check with `git apply --check` first. Do **not** apply
`patches\vm_chunk_commit` on Windows; it is only for a low-memory Linux VM under Wine.

## 5. Import, analyse, recompile, build

From `tools\nativ`, with `$py = '.\.venv\Scripts\python.exe'` and `$vr = '.\pipeline\vitarecomp.py'`:

```powershell
$env:ATIV_DUMP = "$env:LOCALAPPDATA\ProjectNativ\Nativ\library"
& $py $vr firmware ..\..\firmware\PSVUPDAT.PUP
& $py $vr add (Get-ChildItem ..\..\pkg\*.pkg)[0].FullName --license ..\..\pkg\<licence file> --no-build
& $py $vr import  PCSA00068
& $py $vr analyze PCSA00068
```

PCSA00068 has no official pack; `import` generates an experimental one in `<library>\packs\PCSA00068\pack.toml`.
Add `libsmart` to its `MODULES` line so the 13 AR imports resolve to the recompiled module:

```toml
MODULES = "libc libgxm_es4 libgpu_es4 libfios2 libsmart"
```

Write the file as **UTF-8 without BOM** (Windows PowerShell 5.1's `Set-Content -Encoding UTF8` adds a BOM and breaks
`packconf.py`, D17). The project scripts keep a `pack.toml.bak` and do this for you. Then:

```powershell
& $py $vr analyze   PCSA00068
& $py $vr recompile PCSA00068
& $py $vr build     PCSA00068
```

Typical times on the dev PC: analyze ≈ 2 min, recompile + build ≈ 20–25 min (full), a runtime-only rebuild after a
patch ≈ 1–2 min (incremental).

If a run stops on a function the analysis missed, the runtime writes it to `<library>\analysis\seeds.txt`; rerun
analyze, recompile and build (`tools\phase2_reseed.ps1` does exactly that, D20).

## 6. Keep builds side by side

Each build lives in its own folder under `out\` (ignored). `builds.json` is the list of record: its `status` field says which
one is played (`play`), kept (`supported`), only for rollback (`archived`) or only for diagnostics (`diag`).
`tools\build.ps1 -Set <f32m|hotkey|shadow|diag>` builds into `out\PCSA00068_<set>` and keeps an older folder of that name as
`.prev_<stamp>`. It also keeps a copy of the patches and pack it used in `out\PCSA00068_<set>.inputs`; the launcher asks
for a rebuild when they differ from the ones in the folder.

| Folder | Build | Status |
|---|---|---|
| `out\PCSA00068_seed1` | reseeded build, no runtime patches | archived |
| `out\PCSA00068_f32m` | + F32M patch | supported |
| `out\PCSA00068_hotkey` | + touch hotkey | supported |
| `out\PCSA00068_shadow` | F32M + touch hotkey + shadow atlas fix (`patches/shadow_build`) | **play** |
| `out\PCSA00068_diag` | shadow + F11 bug mark + diagnostic switches | diag |

## 7. Run

```powershell
powershell -ExecutionPolicy Bypass -File tools\phase2_play_manual.ps1 -WithSave
```

Options: `-WithSave` seeds an empty save folder with `out\saves\autosave1`, `-NoRecord` disables input recording,
`-ShotEvery N` sets the screenshot interval (0 = off). The script copies `out\PCSA00068_hotkey` into the library and
runs `vitarecomp run PCSA00068`. `-NoRecord -ShotEvery 0` runs it with no capture helpers (what the launcher's Play does).

Do not play while `tools\runner.ps1` is running a job: only one `game_host.exe` at a time.

## 8. Utilities

| File | What it does | Needs |
|---|---|---|
| `tools\build.ps1` | The whole build in one command (inputs checked, patch set applied, the 6 pipeline stages, published to `out\`); `-WhatIf` changes nothing | Windows PowerShell 5.1, git |
| `tools\lib\common.ps1` | Shared helpers: project paths from `project.psd1`, Nativ lock check, build copy, pipeline stages | (dot-sourced by the scripts) |
| `tools\bench.ps1` | Performance run, `-Mode paced\|unpaced\|stress`: fps per window (CSV) and a JSON report with CPU, GPU, driver, RAM, OS, build hash and Nativ commit | Windows PowerShell 5.1, Nativ `.venv`; `stress` needs `out\saves\autosave1` |
| `tools\phase2_gxp_dis_prog.ps1` | Disassembles dumped shader programs: `-Fprog <hex> -Vprog <hex> [-Tag name]` (after `phase2_gxp_dis.ps1` built `usse_dis.exe`) | Windows PowerShell 5.1 |
| `tools\phase2_bug_sweep.ps1` | Fragment-program bisect on a save: `-InputFile <list>.txt -Build <name> -Prefix <tag>` (defaults: `bug_sweep.txt`, diag build) | Nativ `.venv` |
| `tools\collect-diagnostics.ps1` | ZIP for a bug report: `session.log`, `*.json` reports, GPU / CPU, play build hash, Nativ lock | Windows PowerShell 5.1 |
| `tools\phase2_play_manual.ps1` | Play by hand with input recording, screenshots and save copies (the launcher's Play runs it) | Nativ `.venv` |
| `tools\phase2_reseed.ps1` | Analyze, recompile and build again after a missed function lands in `seeds.txt` | Nativ `.venv` |
| `tools\runner.ps1` | Restricted job queue for the `phase2_*` probes (`jobs\<name>.json`, D19) | Windows PowerShell 5.1 |
| `tools\phase2_syntax_check.ps1` | Parses every script; the CI runs it | Windows PowerShell 5.1 |
| `tools\ppm2png.py` | PPM to PNG for the captures (`phase2_play_manual.ps1` uses it; a failure is now printed as a warning) | Python, standard library only |
| `tools\shotdiff.py` | Pixel difference between two shot folders (A/B runs) | Python **with Pillow** (`pip install pillow`; not needed to play) |
| `tools\archive\callsites.py` | Static call-site probe of the first spike (D8), archived | Python with Capstone; paths of the Linux VM |
