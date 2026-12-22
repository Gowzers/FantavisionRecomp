# Fantavision PC Recomp

Static recompilation of Fantavision (PS2) into a native Windows program.
Solo hobby project. Players must supply their own disc image.

## Goals

1. Boots and is playable start to finish on Windows, from the player's own ISO.
2. Two-player versus works with two controllers.
3. PC features: widescreen, Escape menu with "Exit game", controller rumble.
4. A launcher: the player adds their ISO, it is checked and built with a
   progress bar, then played. Settings for the PC features live there too.
5. Public GitHub repo and a RecompLauncher listing.
6. More quality-of-life changes later, chosen by the owner.

**Not a goal:** a full decompilation. Only reverse engineer the functions a
specific fix or feature needs, and record them in `docs/addresses.md`.

## Hard rules

- `romiso/` holds the owner's original ISO. Never modify, move or delete it.
- Never commit or upload: ISOs, files extracted from the disc, the game ELF,
  memory cards, BIOS files, C++ generated from the game, or built game programs.
- Check `git status` for the above before every commit.
- Reuse tools already installed on this PC. Ask before installing anything.
- The previous recomp's folders are read-only reference. Never edit them.
- Test one change at a time, and commit after each one that works.
- Don't claim something works until it has been run. Ask the owner to check
  anything that needs eyes, ears or a controller.

## Environment

- Root and git repo: `P:\fantavision`, a normal Windows folder.
- The last recomp's Windows build used MSYS2 MINGW64. It is at `P:\msys64` (not
  `C:\msys64`) and is not on the Windows PATH. See `docs/progress.md` for the
  full tool inventory.
- Work in Windows, not WSL: the target is a Windows program, and WSL is slow on
  Windows drives. Git Bash runs the `.sh` scripts (`P:\` is `/p/` there).

## Layout

| Path | Contents | In git? |
|---|---|---|
| `romiso/` | Original ISO | No |
| `tools/` | Recomp toolkit and other downloads | No |
| `work/` | Extracted files, generated code, builds, logs | No |
| `patches/` | Our changes to the toolkit, and game patches | Yes |
| `src/` | Our own code (menu, settings, input) | Yes |
| `scripts/` | Setup, build and packaging scripts | Yes |
| `docs/` | `addresses.md`, `progress.md`, notes | Yes |

The toolkit writes to its own `games/` and `build/` folders; that is fine because
`tools/` is ignored.

### .gitignore (create this first, before `git add`)

```gitignore
/romiso/
/tools/
/work/
/dist/
*.iso
*.bin
*.cue
*.chd
*.elf
*.ELF
*.irx
*.IRX
*.ps2
SCUS_*
SCES_*
SCPS_*
*.exe
*.dll
*.pdb
*.obj
```

## Game versions

| Region | Serial | Two-player versus |
|---|---|---|
| US | SCUS-97105 | Yes |
| Europe | SCES-50002 | Yes |
| Japan | SCPS-11002 | No, added in later releases |

Identify the owner's ISO from `SYSTEM.CNF` on the disc. Support only that version
at first: code addresses differ between versions. Record its serial and SHA-256
in `docs/progress.md`.

## Previous recomp: Dead Ball Zone (reuse this)

https://github.com/Gowzers/DeadBallZoneRecomp, by the same owner. PlayStation 1,
built with PSXRecomp. Local copies may be in WSL (`~/dbz-decomp`, `~/dbz-export`);
the published repo is the reference.

**Does not carry over:** PSXRecomp itself, its patches, `game.toml`, the overlay
profile, the PS1 disc tools and the widescreen/HUD plugins. PS2 hardware differs.

**Reuse, adapting names, disc checks and paths:**

- `launcher/dbz_launcher.c`: the player's program. Downloads a pinned toolchain,
  builds from their disc, then plays. Has the `--prepare` mode for RecompLauncher.
  Check whether its Clang pack suits the PS2 toolkit before reusing the pin.
  The base for milestone 8; see "Launcher" below.
- `tools/build_local.py`: verify, generate, compile, build stamp, clear errors.
- `recomplauncher.json`: a complete example in the current `inputs` format.
- `.gitignore`, `tools/git-hooks/`, issue templates, and the README/docs structure.
- The habits: pinned framework fork, changes exported to `patches/`, scripted test
  runs with blank memory cards, exact-dump disc check.

The Esc quit prompt there is patch `0009`: reuse the design, not the code. That
port has no rumble, so there is nothing to copy for milestone 7.

The repo is GPL-3.0-or-later (owner's choice, 2026-12-21), the same as the toolkit it
ships. The launcher started from the DBZ launcher (MIT, same owner). PSXRecomp is
PolyForm Noncommercial, so don't copy code from the `psxrecomp/` submodule or
`patches/psxrecomp/`.

## Toolkit

**First choice: ps2-native-recomp** (GPL-3.0-or-later since 2026; MIT before)
https://github.com/exoteric33/ps2-native-recomp

- Its README reports 35 games running with no game-specific code. Fantavision is
  not mentioned, so it is untested here.
- Needs no BIOS. Uses SDL for controllers. Has an F1 menu, resolution scaling,
  and can apply PCSX2 `.pnach` widescreen patches at build time.
- README does not mention rumble. No multitap, which two players don't need.
- Its README says generated C++ and built programs must not be shared.

**Fallback: PS2Recomp** (GPL-3.0)
https://github.com/ran-j/PS2Recomp

- More manual: Ghidra export, TOML config, game overrides in C++. Its README
  calls it experimental and lists VU and graphics performance as weak.

Read the toolkit's current README before running commands; these projects change
quickly. Record the exact commit used in `docs/progress.md`.

First build, from Git Bash inside the toolkit folder:

```bash
bash scripts/setup.sh --native-only
bash scripts/port.sh fantavision "/p/fantavision/romiso/NAME.iso" --native-only
# then run the command that port.sh prints
```

## Milestones

Finish each before starting the next. Keep `docs/progress.md` current.

0. **Inventory.** Find what the previous recomp left installed (Git, compiler,
   CMake, Ninja, Python, MSYS2, Ghidra, PCSX2), in Windows and in WSL. Look only.
   Report what is present and missing.
1. **Identify the disc.** Serial, hash, two-player support.
2. **First boot.** Unmodified build. Log what works and what breaks.
   **Decision point:** if it can't reach gameplay, report why before going on.
3. **Playable.** Full run, audio, video, saving. Compare against PCSX2.
4. **Two players.** Two controllers in versus, including unplugging and
   reconnecting. Also keyboard plus one controller.
5. **Escape menu.** Resume, settings, exit game. Extend the toolkit's existing
   menu if practical. Exiting must not interrupt a memory card save.
6. **Widescreen.** Try an existing PCSX2 patch first. Widen the 3D view without
   stretching the 2D interface. Check menus, movies and split-screen versus.
7. **Rumble.** First find out whether the game sends rumble commands itself.
   If so, pass them to SDL. If not, trigger rumble from game events such as
   detonations and chains. Send it to the right player; add an off switch.
8. **Launcher.** See "Launcher" below. Test it from a fresh folder with no
   toolchain, with each kind of wrong file, and with `--prepare`.
9. **Release.** See below.

## Launcher

Based on `launcher/dbz_launcher.c` from Dead Ball Zone (MIT, same owner). Keep its
shape: one C99 + Win32 program at the top of the release folder, pinned toolchain
checked by SHA-256, build stamp fast path, `--data=`, `--setup` / Shift to reopen
the window. Rename it (e.g. `Fantavision.exe`) and replace the PS1 disc handling.

Flow in the window:

1. **Insert the ISO** by dragging it onto the window or with **Browse...**.
   Drag and drop is new; the DBZ launcher only has Browse.
2. **Check it** before building, and show what was found (title, region, serial).
   Each failure gets its own plain message that says what to do, for example:
   - not a PS2 disc image, or not an ISO (say which formats are accepted);
   - a PS2 disc, but not Fantavision (name the serial that was found);
   - Fantavision, but a region not supported yet (name it and list the supported ones);
   - the right version, but the hash doesn't match (bad or modified dump).
3. **Build** with a progress bar and a status line: toolchain download (first
   time only), disc check, extract, generate, compile. On failure, show the
   reason and where the log is.
4. **Play** once built. Later starts go straight to the game.

**Settings** (new; DBZ has no settings window): widescreen, resolution,
fullscreen, rumble on/off, and which controller is player 1 and player 2.
Save them in a file the game reads at start, beside the build (inside `--data=`
when given). Find out whether each one can change without rebuilding; if
widescreen is a build-time `.pnach` patch, say in the window that it rebuilds.
Settings must match the Escape menu, not duplicate it with different values.

**`--prepare` mode for RecompLauncher**: keep it working as in DBZ: no window,
never waits for input, UTF-8 `progress <0..1> <text>` lines,
`wrong-input game <reason>` for a wrong file, the reason last on failure,
exit 0 when built. Use the same disc check and messages as the window.

## Release plan

Same model as Dead Ball Zone: ship our code, patches and a builder, not a finished game
program. The player picks their ISO, the builder checks it, then recompiles the
game on their own PC. This follows the toolkit's sharing rule.

- Never ship or link to the ISO, game files or a BIOS.
- Keep the toolkit's license and credit its authors.
- Test the release on a PC or clean Windows account without the dev tools.

RecompLauncher (https://recomplauncher.com/submit):

- Submit the GitHub repo link once there is a working release.
- Name the release like `FantavisionRecomp-v0.1.0-Windows-x64.zip`.
- Put `recomplauncher.json` at the top of the zip, beside the program.
- Read the current developer guide before writing that file, since its format is
  changing (`inputs` is replacing the older `game` field):
  https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md
