# Roadmap

Where ChronoVan is going. Nothing here has a date or is promised. The sections are in order; the items inside one are not.
What works today is in [STATUS.md](STATUS.md), what does not in [LIMITATIONS.md](LIMITATIONS.md), and what each release
changed in the [CHANGELOG](../CHANGELOG.md).

## Next release: v0.4.0

Written and played on Windows:

- [x] Frame rate setting: 30, 60, 90, 120, 144, 165, 240 or Uncapped (D84).
- [x] Language setting: English, French, Spanish (Latin America) and Portuguese (Brazil) (D85).

In the same release:

- [x] VSync above 60 FPS, a launcher option (D86).
- [x] A game thread that kept a whole processor core busy (D87): from 99.6 to 0.6 percent of a core.
- [x] The mouse in Bentley's hacking game ([#22](https://github.com/gotolouco/ChronoVan/issues/22), D88): the green aim mark goes where the mouse points.
- [x] Reset on the Controls page ([#15](https://github.com/gotolouco/ChronoVan/issues/15), [#16](https://github.com/gotolouco/ChronoVan/issues/16)) and lines the
  launcher does not know ([#20](https://github.com/gotolouco/ChronoVan/issues/20)) (D89).
- [ ] Button prompts that show the keys, the mouse or the Xbox controller in use (D91, D92, [PROMPT_GLYPHS.md](PROMPT_GLYPHS.md)).
  Played with the keyboard; the full set is still to be played with a controller.
- [x] Find what the render thread spends its time on, and cut the first cost (D90). `bench.ps1 -Mode stress` averages 192 FPS (lowest
  137) on the main test PC (Ryzen 5 5500 + Radeon RX 7600), from about 120; part of the rise is the benchmark no longer recording
  data that play never records. The render thread is now 88 percent busy and the main one 81, so neither holds the other back by much.

Before the release:

- [x] Play the current build with the limit at 30: a steady 30.0 for almost 6 minutes (2026-12-25).
- [ ] Run `tools\phase2_syntax_check.ps1` on Windows.
- [x] Update the pages that said the game runs at 30 FPS only: the README, the [FAQ](FAQ.md) and
  [LIMITATIONS.md](LIMITATIONS.md).

## After that

### Performance
- Measure Project Nativ's profile-guided build (`vitarecomp pgo`; about 7 percent on another game, by its own numbers). Left out of
  v0.4.0: it compiles the whole game again on every player's PC, and its options are split at spaces, so a Windows user name with
  one would break the build.
- Collect frame rates from other PCs: every number so far comes from one.

### Controllers
- Try a real DualShock 3, and the set-up steps for a controller the launcher does not know. Only the launcher's selftest covers
  them today.

### Project upkeep
- Offer the general runtime fixes to Project Nativ, in the order of [UPSTREAM_PATCHES.md](UPSTREAM_PATCHES.md). The first one is
  proposed ([issue #175](https://github.com/TheLostPantheon/nativ/issues/175)).
- Move to a newer Project Nativ once it carries some of those fixes, and drop the matching patches.

## Ideas

Not started, and not known to be possible.

### macOS build

Players have asked for it. ChronoVan runs on Windows 10/11 x64 with a Vulkan GPU today, and the launcher and setup scripts are written for Windows. Nothing has been tried on macOS, and it is not known whether the runtime can run there.

Status: idea.

### HD textures from the PS3 version

Replace the Vita's textures with higher-resolution ones taken from the player's own copy of the PS3 version. The render scale option (F2, 1x to 6x) already makes the picture sharper, but it cannot add detail to the textures themselves.

What it would take:

- A texture replacement hook in the runtime. The runtime decodes textures in one place before uploading them to the GPU (see [RENDER_NOTES.md](RENDER_NOTES.md)), which is the likely spot for it.
- A reader for the PS3 game's files.
- A way to match each PS3 texture to its Vita counterpart. It is not known whether the names or IDs match between the two versions.
- Conversion to the texture format the runtime expects.

The textures would come only from the player's own PS3 copy. The project would ship the tool and never the textures. Models and lighting would stay as on the Vita.

Status: idea, not started, feasibility unknown.

### Other regions and versions of the game

Only PCSA00068 (USA) 1.00 is supported. The patches and hooks use that version's addresses, so each other version needs its own
analysis and a player who owns it to test it.

Status: idea, not started.

## Not planned

- PSN online features and Cross-Save: the game shows its own offline messages and carries on.
- The 15 other languages whose text is in the game files: this release does not accept them, and they have no voices (D85).
- Game files of any kind in this repository or its releases.

## Suggest something

Ideas and questions go to [Discussions](https://github.com/gotolouco/ChronoVan/discussions), bugs to an issue with the
*Bug report* template. To work on an item, read [CONTRIBUTING.md](../CONTRIBUTING.md) first.
