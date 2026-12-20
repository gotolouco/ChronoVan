# ChronoVan — Third-Party Notices

This repository contains only original scripts, documentation and small patches. It does **not** bundle any of the
software below; each is obtained by the user when installing Project Nativ (`tools/nativ/`, ignored by git) and keeps
its own licence text there. Versions are the ones pinned by the Nativ checkout used here
(commit `1707e5053045694b11986464cfa5819efdcf0e70`). For the authoritative list see `tools/nativ/THIRD_PARTY.md`.

## Project Nativ

| | |
|---|---|
| Project | [Project Nativ](https://github.com/TheLostPantheon/nativ) |
| Author | TheLostPantheon, with contributors listed in its `CONTRIBUTORS.md` |
| Licence | GNU GPL, version 2 or (at your option) any later version |
| Use here | Static recompiler, runtime and pipeline. The files in `patches/` are diffs against Nativ sources and are distributed under the same licence. The repository distributes only these `.patch` / `.diff` files, never full copies of Nativ source files: the unmodified rollback copies (`tools/patches/*/orig/`, `*/clean/`) stay on the author's disk and are ignored by git. |

## Runtime libraries (linked into `game_host.exe`)

| Software | Version | Licence |
|---|---|---|
| [SDL](https://libsdl.org) (SDL 3) | 3.4.16 | zlib |
| [FFmpeg](https://ffmpeg.org): libavcodec, libavutil (H.264, AAC, MP3 decoders only) | 7.1.1 | LGPL 2.1 or later |
| [zlib](https://zlib.net) | 1.3.1 | zlib |
| [Dear ImGui](https://github.com/ocornut/imgui) (F10 menu, overlay) | 1.92.9b | MIT |
| [stb_image / stb_image_write](https://github.com/nothings/stb) | 2.28 / 1.16 | MIT or public domain |
| [LibAtrac9](https://github.com/Thealexbarney/LibAtrac9) (ATRAC9 audio) | — | MIT |
| [Monocypher](https://monocypher.org) | 4.0.2 | BSD 2-clause or CC0 |
| [AMD FidelityFX SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK) (FSR 3.1 shaders) | v1.1.4 | MIT |
| HE-VAG coefficients from [vgmstream](https://github.com/vgmstream/vgmstream) | — | ISC |
| [Input Prompts](https://kenney.nl/assets/input-prompts) by Kenney (touch card icons) | 1.5A | CC0 1.0 |

Note: this runtime uses **SDL 3** for audio output and input. SDL2 and FAudio are **not** used by Nativ.

## ChronoVan launcher (`launcher/`, linked into `ChronoVan.exe`)

Built by `launcher\build.ps1` from the copies in `tools/nativ/` (toolchain and `third_party/imgui`); nothing is bundled
in the repository.

| Software | Version | Licence |
|---|---|---|
| [SDL](https://libsdl.org) (SDL 3) | 3.4.16 | zlib |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.92.9b | MIT |
| [stb_image](https://github.com/nothings/stb) | 2.28 | MIT or public domain |
| [Truculenta](https://github.com/Omnibus-Type/Truculenta) (Bold, SemiBold instances of the variable font) | Google Fonts | SIL OFL 1.1 (`assets/fonts/OFL-Truculenta.txt`) |

The launcher artwork in `assets/launcher/ui/` is exported from this project's own design (Figma file "ChronoVan design");
its title, PLAY label and icons are rendered from [Fruktur](https://github.com/SorkinType/Fruktur) (SIL OFL 1.1) and
[Material Symbols](https://github.com/google/material-design-icons) (Apache 2.0). Those two fonts are not shipped.

No code from Project Nativ's launcher is adapted; the row to add if that changes is in `launcher/README.md`.

## Build toolchain (Windows)

| Software | Version | Licence |
|---|---|---|
| [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (Clang, LLVM, mingw-w64) | 20261006 | ISC; LLVM: Apache 2.0 with LLVM exceptions; mingw-w64: ZPL and public domain |
| [Python](https://www.python.org) | 3.12 (venv) | PSF |
| [Capstone](https://www.capstone-engine.org) | 5.0.9 | BSD 3-clause |
| [PyCryptodome](https://www.pycryptodome.org) | 3.24.0 | BSD 2-clause, parts public domain |

## Ported code inside Nativ

Nativ's decryption tools are Python ports of [Vita3K](https://github.com/Vita3K/Vita3K) (GPL 2.0 or later), crediting
[sceutils](https://github.com/TeamMolecule/sceutils) (MIT), [pkg2zip](https://github.com/mmozeiko/pkg2zip)
(Unlicense) and [psvpfstools](https://github.com/motoharu-gosuto/psvpfstools). Function names by NID come from
[VitaSDK's NID database](https://github.com/vitasdk/vita-headers) (MIT).

## Used only during development (not shipped)

Wine 11.23 (LGPL 2.1+), Mesa lavapipe (MIT) and vkd3d-proton (LGPL 2.1) were used once in a Linux VM for the
feasibility gate (DECISIONS.md D10–D15). Nothing from them is in this repository.

## Game content

*Sly Cooper: Thieves in Time* and Sony's PS Vita firmware are proprietary and are **not** part of this repository.
