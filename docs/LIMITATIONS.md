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
| Lighting: hard-edged quad near Sly | Open | Under investigation (D37-D40, D43-D66, [RENDER_NOTES.md](RENDER_NOTES.md)) | A dark or pale rectangle in some rooms |
| Lighting: lamp glow, light cones | Partial | F32M shadow / glow input read as F32; atlas fix in the play build (D52, D54) | Glow strength may be slightly off; some cones show hard edges |
| Run-to-run repeatability | Limited | Two identical runs differ even on the fixed clock (D28, D47) | Pixel A/B only works on still scenes |
| Performance | Works | 30 FPS paced, ~81 FPS unpaced on the dev PC (hardware not recorded yet, AUDIT B-07) | Numbers are not a baseline for other machines |
| Other regions and versions | Untested | Only PCSA00068 (USA) 1.00 is in `overrides/PCSA00068/pack.toml` | Other dumps may not import or may mis-hook |
