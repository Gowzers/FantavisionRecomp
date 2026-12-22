# Addresses

Functions and data reverse engineered for a specific fix or feature.
Version: SCUS-97105 (US, disc version 1.10). Addresses differ between versions.

| Address | Name | Used for | Notes |
|---|---|---|---|
| `0x00191C20` | 3D projection X scale (`lui at, 0x4420` = 640.0f) | Widescreen (milestone 6/8) | PCSX2 patch by Arapapa sets `0x43F0` (480.0f) for 16:9. Toggled at run time by `0x000FF000` (`patches/fantavision-widescreen.pnach`). |
| `0x000FF000` | Unused RAM halfword: our widescreen switch | Widescreen switch (milestone 8) | Not game data. 0x80000–0xFFFFF stayed zero through a 19-minute play-through (replay of `run_2026-12-21_17-49-58`, `PS2_TRACK=80000,80000`, no change logged). Written every frame by ps2run's widescreen switch (`--widescreen-patches patches/fantavision-widescreen-switch.txt`): 1 = 16:9, 0 = 4:3. |
