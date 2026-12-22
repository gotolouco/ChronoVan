# Roadmap

Ideas only. Nothing here is promised or scheduled, and nothing has been started unless it says so. The order is not a priority.

## macOS build

Players have asked for it. ChronoVan runs on Windows 10/11 x64 with a Vulkan GPU today, and the launcher and setup scripts are written for Windows. Nothing has been tried on macOS, and it is not known whether the runtime can run there.

Status: idea.

## HD textures from the PS3 version

Replace the Vita's textures with higher-resolution ones taken from the player's own copy of the PS3 version. The render scale option (F2, 1x to 6x) already makes the picture sharper, but it cannot add detail to the textures themselves.

What it would take:

- A texture replacement hook in the runtime. The runtime decodes textures in one place before uploading them to the GPU (see [RENDER_NOTES.md](RENDER_NOTES.md)), which is the likely spot for it.
- A reader for the PS3 game's files.
- A way to match each PS3 texture to its Vita counterpart. It is not known whether the names or IDs match between the two versions.
- Conversion to the texture format the runtime expects.

The textures would come only from the player's own PS3 copy. The project would ship the tool and never the textures. Models and lighting would stay as on the Vita.

Status: idea, not started, feasibility unknown.
