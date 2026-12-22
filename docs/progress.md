# Progress

## Milestone 0: Inventory (done 2026-12-21)

Looked only; nothing installed.

### Windows

| Tool | Where | Version |
|---|---|---|
| Git (+ Git Bash) | `C:\Program Files\Git` | 2.54.0 |
| MSYS2 | `P:\msys64` (not `C:\msys64`) | |
| GCC / G++ (MSYS2 MINGW64) | `P:\msys64\mingw64\bin` | 16.2.0 |
| CMake (MSYS2 MINGW64) | `P:\msys64\mingw64\bin` | 4.5.1 |
| Ninja (MSYS2 MINGW64) | `P:\msys64\mingw64\bin` | 1.13.2 |
| Python (MSYS2 MINGW64) | `P:\msys64\mingw64\bin` | 3.14.10 |
| DBZ pinned pack `cmake-clang-v1` 1.0.14 | `%LOCALAPPDATA%\retcomm\toolchains\dbz-pinned\clang-1.0.14` | Clang 22.1.8, CMake 3.31.12, Ninja 1.13.2, Python 3.12.13, mingw32-make 4.4.1, SDL3 headers |
| Visual Studio Community 2022 | `G:\Program Files\Microsoft Visual Studio\2022\Community` | MSVC x64 tools + Clang component |
| Java 8 (Android Studio's JDK) | `C:\Program Files\Android\jdk\jdk-8.0.302.8-hotspot` | 8, too old for Ghidra |
| curl.exe, tar.exe | Windows built-in | |

None of MSYS2's tools are on the Windows PATH. `python` on PATH is the Microsoft
Store stub (not a real Python). MSYS2 MINGW64 has no SDL2/SDL3 package.

### WSL (Ubuntu)

Git, GCC 15.2.0, CMake 4.2.3, Ninja 1.13.2, Make, Python 3.14.4, pip.
No Clang, no Java, no SDL dev packages. `~/dbz-decomp` and `~/dbz-export` exist.

### Missing

- PCSX2 (needed for milestone 3 comparisons).
- Ghidra and a Java 21+ JDK (only if a fix needs reverse engineering).
- 7-Zip (Windows `tar.exe` handles zip; may not be needed).
- SDL for MSYS2 MINGW64 (the DBZ pinned pack has SDL3 headers).
- Whatever ps2-native-recomp's `setup.sh --native-only` asks for: not checked yet.

## Milestone 1: Identify the disc (done 2026-12-21)

| | |
|---|---|
| File | `romiso/Fantavision (USA).iso` |
| Size | 1,924,235,264 bytes (939,568 sectors, matches the volume size) |
| SHA-256 | `f2230e85dcc12c5f935b156d4796bc9f7e6aea1fa44df389fe9ac363d14d2012` |
| Serial | SCUS-97105 (boot file `SCUS_971.05`) |
| Region | US, NTSC |
| Disc version | `VER = 1.10` in `SYSTEM.CNF` |
| Volume created | 2000-09-07 |
| Two-player versus | Yes (US version) |

`SYSTEM.CNF`:

```
BOOT2	= cdrom0:\SCUS_971.05;1
VER	= 1.10
VMODE	= NTSC
```

Root of the disc: `DATA/`, `MODULES/`, `SCUS_971.05`, `SYSTEM.CNF`.
Read with a read-only ISO9660 parser; the ISO was not mounted or changed.

Not yet checked against a known-good dump list (Redump).

## Milestone 2: First boot (done 2026-12-21)

### Toolkit

- ps2-native-recomp, cloned 2026-12-21 into `tools/ps2-native-recomp`.
- Commit `265be956a342a7da756eff627d2e4d972e4cf1ad` (2026-12-20, "README: Forbidden
  Siren (Europe) in the game table (#290), 91 games").
- Fantavision is not in its README or docs, so it is untested there.

What changed since CLAUDE.md was written:

- **License is now GPL-3.0-or-later** (since its v0.1.0), because it includes PCSX2's
  graphics code (`pcsx2-gs/`). Older versions stay MIT. Anything we ship that contains
  or changes its code must be GPL, with source.
- 91 games work so far (35 with no changes), up from 35.
- It now has an app (`Start.cmd`) for players: pick disc, Build, Play, and *Choose extras*
  for PCSX2 widescreen patches. The command line (`setup.sh`, `port.sh`) still exists.
- Windows builds need clang (llvm-mingw UCRT). GCC can't build it. Visual Studio is not used.
- Rumble: the runtime already passes the game's rumble to SDL controllers
  (`host/window.cpp`, `rumble()`). `PS2_PAD_LOG=1` logs every rumble request. Useful for
  milestone 7.

### What `setup.sh --native-only` would do on this PC

From reading `scripts/setup.sh` and `scripts/portable.ps1` (not run yet). Git Bash has no
cmake, ninja, real python or clang on its PATH, so it would download, each SHA-256 checked,
into `tools/ps2-native-recomp/tools/portable/` (nothing system-wide):

| Tool | Version | Size |
|---|---|---|
| llvm-mingw UCRT (clang) | 20260908 | 191 MB |
| CMake | 4.4.4 | 54 MB |
| Ninja | 1.13.2 | 0.3 MB |
| Python (embeddable) | 3.13.16 | 11 MB |
| MinGit | 2.56.0.2 | 40 MB |
| BusyBox | | 0.7 MB |

Then into `third_party/`: wgpu-native, SDL2 and Microsoft's DXC shader compiler. Then
it builds the recompiler (`eerecomp`, `vurecomp`) in `build/tools`.

Alternative (not used): the DBZ pinned pack is also llvm-mingw UCRT (20260616, clang 22.1.8) with
CMake 3.31.12, Ninja and Python 3.12. Putting it on PATH would skip most downloads, but
it is not the setup the toolkit's author tests.

### Setup run (2026-12-21): worked

`bash scripts/setup.sh --native-only` from Git Bash, exit 0. Log:
`work/logs/setup-2026-12-21.log`. 283.5 MB downloaded, every checksum OK.
975 MB on disk in `tools/portable`.

Installed in the toolkit folder: clang 23.1.1 (llvm-mingw 20260908 UCRT), CMake 4.4.4,
Ninja 1.13.2, Python 3.13.16, bash 5.3.15, BusyBox 1.38.0, wgpu-native 29.0.1.1,
SDL2 2.32.10, DXC 1.9.2609. Built `build/tools/eerecomp.exe` and `vurecomp.exe`.
For later commands: `tools/portable/shell.cmd` puts these tools on PATH.

### Port run (2026-12-21): built

The ISO was **copied** (not linked) to `tools/ps2-native-recomp/games/fantavision/disc.iso`
first, SHA-256 checked equal, because `port.sh` on Windows hard-links the source ISO,
which would make `romiso/` writable through the toolkit. Original's hash unchanged.

Run from Git Bash in the toolkit folder with `tools/portable` tools first on PATH
(otherwise `port.sh` finds the Microsoft Store `python3` stub):

```bash
bash scripts/port.sh fantavision games/fantavision/disc.iso --native-only
```

Exit 0. Log: `work/logs/port-2026-12-21.log`. Built
`build/native-fantavision/ps2run.exe` (35 MB).

- Exploring: 1 round, 3,600 frames, **0 new entry points** (no missed code found).
- 51 VU programs (48 from the boot ELF).
- 3,443 pictures in 3,600 refreshes; the MPEG decoder (IPU) was used; 1 memory card read.
- Screenshots (`games/fantavision/shots`): Sony "Presents" intro (frame 300), title
  screen with fireworks (900), "PRESS START BUTTON" (1800), attract-mode ranking
  screens over the 3D city (2700, 3600). Graphics look correct in all of them.
- Not reached by the automatic presses: menus and gameplay. Needs a human test.

Run command (from the toolkit folder):

```
build/native-fantavision/ps2run --disc games/fantavision/disc.iso --window --game-dir games/fantavision --memcard games/fantavision/fantavision.ps2
```

### Owner's play test (2026-12-21): passed

Two runs with `scripts/play-dev.cmd`, 8BitDo controller (generic SDL) in port 1.
Logs: `work/logs/play-2026-12-21_1554.log` (about 8 min), `play-2026-12-21_1602.log`.

Owner's report: intro and title show; music and sound work; picked a mode and played;
speed looks right; no glitches or missing graphics seen. Saved to the memory card,
loaded it back, closed the game, started again: the save was still there.

From the logs:

- Run 1: 29,430 frames. New card formatted, 3,496 page writes. Run 2 read it back.
- No game code had to be translated while playing: the build had all of it.
- Pace: 29,189 pictures in 29,430 refreshes. 14 gaps of 4+ refreshes (brief hitches).
- Sound ran dry twice in 8 minutes (about 0.05 s of silence in total): the game fell
  briefly below full speed. Not noticed by the owner. Watch for it in milestone 3.
- Memory card file: `tools/ps2-native-recomp/games/fantavision/fantavision.ps2`
  (in `tools/`, so never committed; back it up before deleting the toolkit folder).

**Decision point: passed.** It reaches gameplay. Go on to milestone 3.

## Milestone 3: Playable (done 2026-12-21)

PCSX2 comparison: the owner chose (2026-12-21) to skip it unless something looks off.

### Play-through to a game over (2026-12-21)

Log: `work/logs/play-2026-12-21_1749.log`. About 19 minutes, 68,607 frames, 8BitDo
controller in port 1. Owner played until a game over. Stage reached: not recorded yet.

- Pace: 68,415 pictures in 68,607 refreshes. 9 gaps of 4+ refreshes in 19 minutes.
- Sound ran dry once (about 0.02 s). Better than the first test.
- No game code had to be translated while playing.
- Memory card: 2,526 page writes, no errors. The toolkit backed up the card first
  (`fantavision.backups/`).
- No F9 marks.
- Reached stage 3 or 4 before the game over.

### Open issue: quick menu opened by itself

At frame 67,697 (about 15 s before the window was closed) the toolkit's quick menu
opened, logged as "Select + Start on the controller", and closed in the same instant,
logged as "the Guide button". The owner did not press Select and Start together and did
not mean to open it.

How the toolkit decides (`host/window.cpp`, `menu_event`): it opens when SDL reports
Start pressed while Back is held (or the reverse), or a Guide press. Here SDL reported
Back + Start, then Guide, all at once.

**Cause (confirmed by the owner):** the controller is an **Xbox One controller connected
through an 8BitDo USB wireless adapter** (SDL sees "8BitDo Receiver", generic mapping).
The owner held the Xbox (Home) button to turn the controller off. The adapter reported
that press as Back + Start + Guide at once, which opened and closed the menu.

Effect: harmless (the menu opened and closed in the same instant), but players will
do the same. To look into in milestone 5 (Escape menu):
- Run with `PS2_PAD_LOG=1` and press each button once, including Xbox/Home, to see what
  SDL reports.
- Possible fixes: ignore Back + Start when it arrives together with Guide, or require
  Select to be held for a moment before Start opens the menu.
- Turning the controller off is also a disconnect mid-game: covered by milestone 4.

### Result (2026-12-21): done, by the owner's decision

The owner decided a run to a game over (stage 3 or 4) is enough for now. Audio, video,
controller and saving all work. **Not yet tested:** the later stages, the ending (films,
staff roll) and the other single-player modes. Test them before the release.

## Milestone 4: Two players (done 2026-12-21)

### Test with two controllers (2026-12-21)

Run with `scripts/play-padtest.cmd` (`PS2_PAD_LOG=1`). Log:
`work/logs/play-2026-12-21_1818.log`, 5,305 frames.

Controllers: a wired Xbox One controller (USB-C) took **port 1**; the wireless one via
the 8BitDo adapter took **port 2**. Both were connected before the game started, so
Windows chose the order (the toolkit gives each new controller the first free port).

| Check | Result |
|---|---|
| Versus with two controllers | Works (owner) |
| Unplug and replug player 1 (USB) | Came back as player 1 (owner + log) |
| Turn off and on player 2 (wireless) | Came back as player 2 (owner + log) |
| Keyboard with player 2's controller off | Keyboard drove **player 1**, together with player 1's controller |
| Keyboard with player 1's controller off | Keyboard drove player 1; player 2's controller stayed player 2 |

The log agrees: every unplug freed the right port, and every reconnect took the same
port back.

Notes:

- The Xbox button opened the quick menu cleanly this time ("Guide button" only), and the
  game waited while it was open. The 24 s of "silence" in the audio summary is the game
  paused in that menu, not a fault.
- **Keyboard + one controller is not two players yet.** The toolkit drives port 1 with
  the keyboard *and* the first controller (`host/window.cpp`, comment above line 95).
  It only works as two players when the controller happens to be in port 2. Needs a
  change in the toolkit (a patch in `patches/`, GPL like the toolkit). This also feeds
  the launcher's "controller assignment" setting (milestone 8).
- **The game sends rumble commands itself** (milestone 7's first question): 218 rumble
  commands in the log, 183 to port 1 and 35 to port 2, so each goes to the right player.
  The toolkit already forwards them to SDL (`host/window.cpp`, `rumble()`).
- When a controller was disconnected mid-match, the game did not react (no pause, no
  message); it carried on, and the controller worked again once reconnected. Not checked
  whether the PS2 original behaves the same. A pause on disconnect could be added later
  as a quality-of-life change.
- Rumble not yet felt by the owner (not watched for during the test). Confirm in a later
  test.

### Keyboard as player 2: toolkit change (2026-12-21)

The owner chose a setting (not automatic). Toolkit branch `fantavision` in
`tools/ps2-native-recomp`, commit `543deb3`, exported as
`patches/ps2-native-recomp/0001-Keyboard-and-mouse-can-drive-player-2-keyboard_playe.patch`
(GPL-3.0-or-later, like the toolkit).

- `keyboard_player = 1` (default) or `2` in `games/fantavision/keys.ini`. Read again when
  the game window gets the focus back after the file changed. `PS2_KEYBOARD_PLAYER=1|2`
  wins over it for one run.
- Player 2's port counts as plugged in while the keyboard drives it.
- The log says which player the keyboard is: `[pad] the keyboard and mouse are player N`.
- Rebuilt with `ninja -C build/native-fantavision ps2run` (only the changed files).
- Smoke test (180 frames, scratch memory card, no controllers on): with
  `PS2_KEYBOARD_PLAYER=2` the log says player 2 and the game polls port 2 as a connected
  pad; without it, player 1 as before.
- `scripts/play-keyboard-p2.cmd`: one run with the keyboard as player 2 and pad logging.

Owner test (2026-12-21, `work/logs/play-2026-12-21_1836.log`): passed. Controller (8BitDo
adapter) in port 1, keyboard as player 2: each drove its own player. Rumble felt on the
controller; all 53 rumble commands went to port 1. Owner is happy with the setting.

### Result (2026-12-21): done

Two controllers, unplug and reconnect, and keyboard against a controller all work.

Later (owner's wish): different default keyboard buttons. Space / E / Q / F / Shift are
not to the owner's liking. Keys can already be changed in the F1 quick menu or in
`keys.ini`; choosing better defaults for Fantavision fits milestone 5 or the launcher.

Head start for milestone 7: the game sends rumble itself, the toolkit forwards it to
the right player, and the owner felt it. Still to do there: an off switch.

## Milestone 5: Escape menu (done 2026-12-21)

The toolkit's F1 quick menu already had Resume, quick save/load, picture settings,
widescreen, full screen, change keys and Quit. Extended it rather than building a new one.

Owner's choices (2026-12-21): Esc opens the menu (Start moves to Enter); the Xbox button
opens the menu and pauses; keyboard defaults WASD + J K L I.

Toolkit commit `133ff06` on branch `fantavision`, exported as
`patches/ps2-native-recomp/0002-Escape-menu-Esc-opens-it-Exit-game-asks-No-Yes-and-w.patch`:

- **Esc opens the menu** (`menu = Esc` in keys.ini); F1 still does. Inside the menu Esc
  goes one page back, else closes it. Start is Enter / Keypad Enter. Window title hint
  "Esc = menu".
- **Exit game** (was "Quit the game") opens "Exit game?" with **No, keep playing** first
  and **Yes, exit the game**.
- **Exit never cuts a save.** Exit game and the window's X button check
  `ps2::memory_card_unsaved()` (new; true while the game has changed the card and not yet
  been quiet for the 50 frames after which the file is written). If a save is going on,
  the game keeps running with the note "Saving to the memory card... the game closes when
  it is done", and ends once the card is written. A second close, or 20 s, ends at once.
- **Keyboard player: < 1 / 2 >** entry in the menu; writes `keyboard_player` to keys.ini.
- **Xbox button flicker fixed:** a Guide or Start press within 300 ms of the menu opening
  does not close it again.
- **Default keys:** WASD left stick, arrows D-pad, K Cross, L Circle, J Square,
  I Triangle (diamond like the controller), U/O L1/R1, Y/P L2/R2, Enter Start, Tab Select,
  number pad 8/2/4/6 right stick. Mouse buttons kept as extras.

The runtime is a separate library: after changing `runtime/`, rebuild it first with
`ninja -C build/runtime-native-3389243178`, then `ninja -C build/native-fantavision ps2run`.

Owner's `games/fantavision/keys.ini` had only the old default keys; it was kept as
`keys.ini.old-defaults` and replaced with one written by the new build.

### Automatic exit tests (2026-12-21)

Scratch memory card, the toolkit's `PS2_TEST_CARD_DIRTY` switch to mark the card as
changed at frame 400 (as if the game were saving), then a window close (WM_CLOSE, as the
X button). Script: kept in the session scratchpad (`exit_test.ps1`).

| Test | Result |
|---|---|
| Close right after the change | Waited 0.8 s for the card to settle, wrote it, ended |
| Card never settles, close once | Ended after the 20 s limit, card written |
| Card never settles, close twice | Ended at once on the second close |
| Close with no save going on | Ended at once |

### Owner test (2026-12-21): passed

Log: `work/logs/play-2026-12-21_1849.log`.

| Check | Result |
|---|---|
| Esc opens and closes the menu | Works (owner + log) |
| Xbox button opens and closes the menu, no flicker | Works: opened 4 times, each stayed open until closed |
| Exit game → No | Works: the game kept going |
| New keyboard layout | Works (owner) |
| Keyboard player 1 → 2 → 1 in the menu | Works (owner + log) |
| Exit during a real save | Works: "exit asked ... while the game is saving", save done after 0.7 s, card backed up and written (408 page writes) |

After the exit-during-save test, a copy of the card was loaded headless for 600 frames:
it passed the toolkit's card check (no damage warning), and the game read it as normal.
Still to confirm by eye: loading that save in the game.

Note: `write_card` clears `dirty` before the file is written, so "the save is done" can be
logged a moment before "card file written". Safe: the write runs on the emulation thread,
which finishes its frame before the halt ends the run (the log shows the write completing).

## Milestone 6: Widescreen (done 2026-12-21)

### The PCSX2 patch (2026-12-21)

Game program CRC: `40372109` (`scripts/pnach.py crc`). `pnach.py fetch` found
`SCUS-97105_40372109.pnach` in PCSX2's patch repository (github.com/PCSX2/pcsx2_patches),
saved to `work/pnach/` (not committed: community file, not ours).

`[Widescreen 16:9]`, by Arapapa: `gsaspectratio=16:9` plus one code word:

```
patch=1,EE,00191c20,word,3c0143f0 //3c014420   (X-Fov)
```

`lui at, 0x4420` (640.0f) becomes `lui at, 0x43f0` (480.0f): the 3D projection's
horizontal scale is cut to 3/4, so the 3D view is wider and not stretched at 16:9. Two
more lines (Zoom, Y-Fov) are commented out in the file.

Expected problem: the whole picture is shown at 16:9, so 2D drawn in screen space (score,
text, menus) is stretched 4/3 wide. CLAUDE.md wants it unstretched. Check after the build.

How the toolkit applies it: `port.sh --pnach FILE --pnach-section "Widescreen 16:9"` writes
the word into the program before translation, so the 16:9 view is built in
(`widescreen_built`) and the menu's widescreen switch is off for that build. Switching at
run time would need a toggle (`toggles.txt`, `eerecomp --toggles`): later, for the
launcher's widescreen setting.

Second build `fantavision-wide` (game folder `games/fantavision-wide`, its own copy of the
memory card and keys.ini), so the 4:3 build stays for comparison. Log:
`work/logs/port-wide-2026-12-21.log`.

### Widescreen build (2026-12-21): built

`port.sh fantavision-wide ... --pnach work/pnach/SCUS-97105_40372109.pnach --pnach-section
"Widescreen 16:9"`: exit 0, "applied [Widescreen 16:9], meant for a 16:9 screen", 1 explore
round, 0 new entry points. Start it with `scripts/play-wide.cmd`.

Screenshots (game pixels, before the 16:9 stretch) compared with the 4:3 build at the same
frames: the 3D city shows more (buildings narrower, as intended), while the 2D text,
ranking lists, frame and logo are drawn at the same pixels. Shown at 16:9 the 3D is right
and **the 2D is stretched 4/3 wide**. Needs fixing for the milestone, unless the owner
accepts it.

### Owner's look at the widescreen build (2026-12-21)

Log: `work/logs/play-wide-2026-12-21_1901.log` (about 11 minutes).

- 3D looks fine at 16:9. **The owner finds the stretched 2D (text, menus) OK** and the
  4:3 films did not look stretched. So the PCSX2 patch alone is accepted for now; a 2D fix
  is not needed.
- Exit during a save worked again ("save is done after 0.7 s").
- Owner wants: **start in full screen**, and **a clearer, cleaner picture** (soft overall,
  more noticeable in full screen).

Cause of the softness: the game draws at the PS2's 640x448 (scale 1), enlarged more than
3x to the owner's 2560x1440 screen. GPU: RTX 4070, Direct3D 12.

Headless speed test, widescreen build, 1,800 frames (30 s of game time), no window:

| Renderer | Scale | Time |
|---|---|---|
| classic | 1x | 5.4 s |
| classic | 3x | 8.9 s |
| classic | 4x | 11.2 s |
| pcsx2 | 3x | 6.2 s |
| pcsx2 | 4x | 5.2 s |
| pcsx2 | 6x | 5.2 s |

All far faster than real time. Frame comparison at 4x (title screen): both renderers very
close; classic shows faint blocky squares in the left background that pcsx2 does not.
Part of the softness is the game's own art (glows, low-resolution textures).

Changes for the owner to try: `scale = 4` added to `games/fantavision-wide/keys.ini`;
`scripts/play-wide.cmd` now starts with `--fullscreen`. Renderer and resolution can be
switched live in the menu.

### Resolution default (2026-12-21)

Owner tried 1x to 4x live with the classic renderer: 3x and 4x "looked great" (the menu
called them 1080p and 4K). Owner's request: default to 1440p, keep the menu option up to 4K.

The menu's old labels were off (3x is 1344 lines, not 1080p; 4x is 1792, not 4K). Toolkit
commit on branch `fantavision`, patch `0003-Resolution-3x-...`:

- No `scale` line in keys.ini: start at **3x** (about 1440p). Smoke test with a fresh
  folder: `[video] resolution 3x (the default; no scale line in ...)`.
- Menu labels: 1x 480p, 2x 900p, 3x 1440p, 4x 1800p, 5x 4K.
- Menu stops at 5x (4K). The classic renderer stops at 4x, so 4K needs the new (PCSX2)
  renderer.

Open: should the widescreen build become the main build (and the 4:3 one go)? Full screen
at start: done in `play-wide.cmd` for now; a launcher setting later.

### Result (2026-12-21): done

- Owner: two-player versus in widescreen looks good. Owner is happy with widescreen and
  made it the default.
- Owner's choice: the menu calls 4x "4K" (it is 1792 lines, not 2160), so players are not
  confused. The menu now ends at 4x for both renderers (patch `0004-Resolution-menu-4x-is-
  labelled-4K...`). Labels: 1x 480p, 2x 900p, 3x 1440p (default), 4x 4K.
- **The widescreen build is now the main build.** `scripts/play-dev.cmd` starts
  `fantavision-wide` in full screen (and so do `play-padtest.cmd` and
  `play-keyboard-p2.cmd`, which call it). The 4:3 build stays for comparison:
  `scripts/play-4x3.cmd`. Saves and keys of the main build:
  `tools/ps2-native-recomp/games/fantavision-wide/` (its memory card was copied from the
  4:3 build after the owner's last 4:3 session, so no saves were left behind).
- Rebuilding the main build from scratch:

```bash
bash scripts/port.sh fantavision-wide games/fantavision/disc.iso --native-only \
  --pnach /p/fantavision/work/pnach/SCUS-97105_40372109.pnach --pnach-section "Widescreen 16:9"
```

  (from the toolkit folder, `tools/portable` first on PATH; the toolkit branch
  `fantavision` with patches 0001 to 0004 checked out).

Not done, by the owner's choice: keeping 2D unstretched at 16:9. Widescreen is built in, so
the menu's widescreen switch is off in this build; a run-time switch (for the launcher's
widescreen setting) would need a toggle. Full screen at start comes from `--fullscreen` in
the play script for now; a launcher setting later.

## Milestone 7: Rumble (done 2026-12-21)

Already known from milestone 4: the game sends rumble commands itself, the toolkit
forwards them to SDL, each to the right player, and the owner felt it.

Off switch (2026-12-21), toolkit patch `0005-Rumble-on-off-keys.ini-rumble-and-a-menu-entry`:

- `rumble = on` (default) or `off` in keys.ini.
- Esc menu entry **Rumble: < on / off >**, remembered in keys.ini. Off sends nothing to
  the controllers and stops any rumble at once; switching on gives a short buzz.

Automatic test: replayed the owner's two-player recording
(`games/fantavision/states/run_2026-12-21_18-18-49_f000000.inputs`, its starting card)
for 2,700 frames, with a virtual controller (`PS2_PAD_SCRIPT`, `PS2_PAD_NO_HARDWARE=1`)
in port 1 to receive the rumble, `PS2_PAD_LOG=1`:

| keys.ini | Rumble commands logged | Virtual controller rumbled |
|---|---|---|
| `rumble = on` | 53 | 50 |
| `rumble = off` | 0 (not forwarded) | 0 |

Exit code 4 in both: the replay was stopped at 2,700 of 5,305 frames (expected).

Owner test (2026-12-21, `work/logs/play-2026-12-21_1938.log`, `_1939.log`): passed. Rumble
off: no rumble; on: rumble again; the choice was still there after a restart
(`rumble = on` in keys.ini).

## Milestone 8: Launcher (done)

### Decisions (2026-12-21)

- Owner: the widescreen setting should switch instantly if possible (else rebuild on
  change). Controller assignment: only "Keyboard player 1 / 2" (already in the Esc menu).
- Release plan: ship our launcher, our scripts and the toolkit **source** at our pinned
  commit with our patches applied (4.4 MB zipped; GPL source included that way). The
  player's PC downloads the build tools (about 312 MB, SHA-256 checked by the toolkit's
  `portable.ps1`) on the first build.

### Instant widescreen switch

The toolkit can translate one instruction both ways and pick at run time by a halfword in
RAM (`toggles.txt`, `eerecomp --toggles`, made by `pnach.py` from conditional pnach lines).
Our own `patches/fantavision-widescreen.pnach` makes the X-Fov word conditional on the
halfword at `0x000FF000`; `patches/fantavision-widescreen-switch.txt` makes the runtime's
widescreen switch write 1 there when 16:9 is on, 0 when off (`--widescreen-patches`).

Choosing the address: in the explore RAM dumps only two 4K pages below `0x100000` (where
the program loads) are non-zero (`0x00000`, `0x7F000`). Replaying the owner's 19-minute
session to a game over with `PS2_TRACK=80000,80000` logged no write in `0x80000-0xFFFFF`
(the replay matched the recording to the end; the same tracker on `0x7F000` logged 729
changes in 600 frames, so it works).

Dry run: `pnach.py apply` prints "toggled 00191C20: 3C0143F0 while the variable at
000FF000 is 1, otherwise 3C014420"; the program file keeps the game's own word.
Test build `fantavision-switch` (log `work/logs/port-switch-2026-12-21.log`).

Build: `port.sh fantavision-switch ... --pnach patches/fantavision-widescreen.pnach
--pnach-section "Widescreen 16:9 (switchable)"`, exit 0, "1 of them switched at run time".
Run with `--widescreen-patches patches/fantavision-widescreen-switch.txt` and **no**
`--patches` (else the runtime treats 16:9 as built in and greys out the menu switch).

Checks (headless, `--window`, virtual pad script, 3000 frames, a picture every 60 frames):
- switch build in 16:9 vs the built-in-16:9 build (`fantavision-wide`): all 50 pictures equal.
- switch build in 4:3 vs the original 4:3 build (`fantavision`): all 50 pictures equal.
- 16:9 vs 4:3 on the switch build: equal on 2D screens, different from frame 840 (3D).
- Note: a replay recorded in 4:3 reports DIFFERENT at frame 15 when played in 16:9; the
  replay checkpoints hash RAM, and the switch halfword is in RAM. Expected.

Owner test (2026-12-21): starts full screen in 16:9; Esc menu Widescreen switches 4:3/16:9
live; the choice is kept after exit and restart. **Passed.** The switch build is now the
main build (`scripts/play-dev.cmd`, folder `games/fantavision-switch`); `fantavision-wide`
stays as a backup.

### Settings that the launcher and the Esc menu share

All settings live in `keys.ini` next to the memory card (the game reads it at start; the
Esc menu writes the same lines). Two toolkit changes made that work for the launcher:
- **0006** `fullscreen = on/off`: read at start (wins over `--window`/`--fullscreen`),
  written when the menu or F11 switches. Checked headless: `off` gave a window with
  `--fullscreen`, `on` gave full screen with `--window`, no line: the command line decides.
- **0007** a keys.ini that starts with `# written by the app before the first start`
  (what the launcher writes when there is no keys.ini yet) is filled in to the full file at
  the first start, keeping every setting line (before: only `renderer`). Checked: the 5
  launcher lines were applied (window, 4:3, 4x, rumble off, keyboard player 2) and the
  file became the full 119-line one with them in it.

### The launcher (`launcher/fantavision_launcher.c`, `Fantavision.exe`)

Based on the DBZ launcher. C99 + Win32, built by `launcher/build.sh` with the toolkit's
portable llvm-mingw. Release folder (`scripts/make-release-folder.sh <dir>`, 19 MB):
`Fantavision.exe`, `VERSION`, `fantavision/` (our pnach + switch file), `toolkit/`
(`git archive` of our toolkit branch, plus `FILES.txt` and `FANTAVISION_PIN.txt`).
The player's files go to `saves/` (card `fantavision.ps2`, `keys.ini`, quick saves),
logs to `logs/`; with `--data=<dir>` all three and a copy of the toolkit go there.

Build = the toolkit's own steps with a clean PATH (as `tools/portable/env.ps1`):
`scripts/portable.ps1 -ForApp` (only when a tool is missing; pinned SHA-256 per tool),
`setup.sh --native-only` (when its outputs are missing), then
`port.sh fantavision <iso> --native-only --pnach fantavision/fantavision-widescreen.pnach
--pnach-section "Widescreen 16:9 (switchable)"`. The bar follows `@app download`,
`== [n/6]` and ninja's `[a/b]` lines, and creeps by time in silent steps.
Play: `ps2run games/fantavision/patched/SCUS_971.05 --disc ... --fullscreen --widescreen
--widescreen-patches fantavision/fantavision-widescreen-switch.txt --memcard saves/fantavision.ps2`
(keys.ini's lines win over the two defaults).

Disc check, `--check-disc` on test images (made with the toolkit's `mkiso.py`):

| File | Message (short) |
|---|---|
| owner's ISO | ok Fantavision (USA), SCUS-97105 (full SHA-256 in 3 s) |
| right size, wrong contents | bad or modified copy (SHA-256 shown) |
| SCUS-97105, wrong size | not the right size: bad or modified copy |
| SCES-50002 / SCPS-11002 | Fantavision (Europe / Japan), only USA supported so far |
| SLUS-20001 | a PS2 disc, but not Fantavision: serial named |
| PS1 SYSTEM.CNF (BOOT=) | a PlayStation 1 disc image |
| ISO without SYSTEM.CNF | not a PlayStation 2 game |
| random bytes / raw 2352 sync / 5 bytes | no ISO 9660 / raw CD image / too small |
| .cue / .zip / folder / missing | not an .iso / extract it first / a folder / not found |

First full build through the launcher (`work/release-test/FantavisionRecomp`, made by
`make-release-folder.sh`; the build tools and third_party libraries were copied in from
the dev toolkit, so nothing was downloaded): `Fantavision.exe --prepare --disc=<iso>`
exit 0, 3.5 minutes on this PC (setup 11 ninja steps, port.sh 6 steps, the patch
"switched at run time"), `progress` lines 0 to 1 in order, the stamp written. A second
`--prepare`: `progress 1 Already built` in 0.04 s. `Fantavision.exe --frames 300`
started the game with `--fullscreen --widescreen --widescreen-patches ...` and wrote
`saves/keys.ini` (default keys) next to the card.

Owner test of the launcher window (2026-12-21), all **passed**: Shift + double-click
opens the window; dragging europe.iso, game.cue and other-ps2.iso gave their messages,
the good ISO "Found: Fantavision (USA)... a good copy"; settings set in the window
(widescreen off, 4x, keyboard player 2) showed in the game and its Esc menu; changes
made in the Esc menu (widescreen on, full screen off) were used at the next start
(straight into the game, in a window) and shown in the window afterwards.

Fresh test (owner OK'd the download): a new release folder with no build tools and no
third_party libraries, `Fantavision.exe --prepare --disc=<iso>`: portable.ps1 fetched the
6 tools (each "checksum ok"), setup.sh fetched wgpu-native, SDL2 and DXC and built the
translator, port.sh built the game. Exit 0 in 4.5 minutes (this PC's compile cache may
have helped), 194 progress lines, never backwards. A play run afterwards: exit 0.

`--data` test: `--prepare --data=work/data-test` from the already-built test release
copied the toolkit (737 files from FILES.txt) into `<data>/toolkit`, built there (exit 0),
`saves/`, `logs/` and `launcher-state.txt` went to the data folder; the release folder's
own `saves/keys.ini` was not touched. Again: "Already built"; a play run: exit 0.
Wrong file in `--prepare` (europe.iso, with `--force`): `wrong-input game <reason>` last,
exit 3; `--prepare` with no `--disc`: the same, exit 3.

**Milestone 8 done** (2026-12-21): fresh folder without tools, each kind of wrong file,
`--prepare`, `--data`, and the owner's window test all passed.

## Milestone 9: Release (done)

- Licence: GPL-3.0-or-later (owner, 2026-12-21), `LICENSE` is the GPL text.
- `README.md` (owner approved), build time stated as 5 to 10 minutes (owner's choice).
- `scripts/get-toolkit.sh`: clone at the pinned commit + `git am` our patches; tested
  from the local clone: same tree and commit (`5e47c8d`) as our branch.
- `recomplauncher.json` (from RecompLauncher's docs/DEVELOPERS.md and schema, read
  2026-12-21): input `game` (.iso, `check` iso9660 `SCUS_971.05` + ids `SCUS-97105`,
  `dumps` size 1924235264 + CRC32 `df47fc98` of the owner's verified image; RecompLauncher
  only compares CRC32 and size), `prepare` = `Fantavision.exe --prepare
  --disc={input:game}` with `done` = the build stamp under `{data}`, `start` =
  `Fantavision.exe --disc={input:game}`, saves = the card and keys.ini only (the saves
  folder also holds the toolkit's last few session recordings with card copies, 8.6 MB
  each, too big for RecompLauncher's 64 MB per item). `{data}` reaches the launcher as
  RECOMPLAUNCHER_DATA: tested, `--prepare` said "Already built" against the data-test
  folder and the start command played from it. Still to do: check the file with
  RecompLauncher's Developer tab (Settings > Developers > Add a build).

Owner test in RecompLauncher (2026-12-21), the v0.1.0 release folder added as a local
build: the Developer tab said "Works, with 2 things worth a look" (the card and keys.ini
not there yet), no red lines. Easy Setup with the ISO copy: "Matches the verified USA
(SCUS-97105) disc" (size + CRC32 from our manifest), our step texts shown with a time
estimate; the prepare step downloaded the 6 tools (each checksum ok), set up and built in
2 m 44 s (21:25:11 to 21:27:55). Play started the game, the owner saved to the card;
Check Again: "Everything checks out". **Passed.**
Zip: `dist/FantavisionRecomp-v0.1.0-Windows-x64.zip`, 4.7 MB, manifest at the top.

Clean-account test (owner, 2026-12-21): a new local standard Windows user without the
dev tools: `FantavisionRecomp-v0.1.0-Windows-x64.zip` extracted, `Fantavision.exe` run,
the ISO added, the game built, played, and a save made. **Passed.**

Release (owner OK, 2026-12-21): the repo was made public and **v0.1.0** published,
https://github.com/Gowzers/FantavisionRecomp/releases/tag/v0.1.0, with
`FantavisionRecomp-v0.1.0-Windows-x64.zip` (SHA-256 d22a7e16...1fab; downloaded back
from GitHub: same hash). The owner's clean-account test showed no Windows warning and
built in about 5 minutes. **Milestone 9 done.** Left for the owner: submit the repo at
https://recomplauncher.com/submit.
