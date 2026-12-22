# Fantavision Recompiled

Fantavision (PlayStation 2, 2000) as a native Windows game, built on your own PC from
your own disc. Unofficial fan project.

This repository contains **no game code, no game data and no BIOS**. The game's
program is translated to C++ by [ps2-native-recomp](https://github.com/exoteric33/ps2-native-recomp)
on your machine, from your disc image, and compiled into a native program there.
Nothing taken from the game is ever uploaded here.

## What you need

- The **USA disc, `SCUS-97105`**, as an `.iso` image. Only this exact image is
  accepted:

  | `.iso` | |
  |---|---|
  | Size | 1,924,235,264 bytes |
  | SHA-1 | `4ad2aa99553245446ed3c77757de379d0bc05d72` |
  | SHA-256 | `f2230e85dcc12c5f935b156d4796bc9f7e6aea1fa44df389fe9ac363d14d2012` |
  | MD5 | `090372d99d8e314d05e5ad600bfba434` |
  | CRC32 | `df47fc98` |

  The European (`SCES-50002`) and Japanese (`SCPS-11002`) versions are not supported
  yet. `.bin`/`.cue`, `.chd` and compressed images are refused: make a plain `.iso`
  copy of your disc.
- **Windows 10 (1803 or newer) or 11, 64-bit**, with a graphics card that supports
  DirectX 12.
- About **3 GB** of free disk space while building (1.3 GB once built), and an
  internet connection for the first build.
- No BIOS dump.

## Easy build (Windows)

1. Download `FantavisionRecomp-v<version>-Windows-x64.zip` from
   [Releases](https://github.com/Gowzers/FantavisionRecomp/releases), right-click
   it → Properties → **Unblock**, and extract it to a short folder that OneDrive does
   not sync, such as `C:\Games\FantavisionRecomp`.
2. Double-click **`Fantavision.exe`**. Drag your `.iso` onto the window (or pick it
   with **Browse...**). It is checked at once: you see which disc it is, or why it
   can't be used.
3. Click **Build the game** and wait. The first build downloads the build tools
   (about 312 MB, once) and takes about 5 to 10 minutes.
4. Click **Play**. From then on, `Fantavision.exe` starts the game directly. Hold
   **Shift** while starting it to open the window again (settings, another disc,
   build again).

No admin rights needed. Everything stays inside the folder: the build tools and the
build in `toolkit\`, your memory card and settings in `saves\`, build logs in `logs\`.
To remove the game, delete the folder (copy `saves\` first if you want to keep your
memory card). Your disc image is only read, never changed.

### Settings

The launcher window and the game's **Esc** menu share the same settings, saved in
`saves\keys.ini`:

| Setting | Default | Notes |
|---|---|---|
| Widescreen | on (16:9) | Switches at once, even while playing. 4:3 is the original picture. |
| Resolution | 3x (1440p) | 1x (480p) to 4x (4K). |
| Full screen | on | F11 switches it too. |
| Rumble | on | The game's own rumble, sent to your controller. |
| Keyboard and mouse | player 1 | Set it to player 2 to play versus with one controller. |

The Esc menu has a few more picture options (renderer, look, sharp 2D), and **Exit
game**, which waits for a memory card save to finish before closing.

### With RecompLauncher

The release carries a `recomplauncher.json`, so
[RecompLauncher](https://recomplauncher.com) sets the game up by itself: pick your
`.iso` on its setup screen, and it runs the same build (`Fantavision.exe --prepare`).
Then Play starts the game. Everything the game writes (the build, memory card,
settings, logs) goes into the game's data folder, which RecompLauncher backs up.
Windows only.

## Controls

**Controllers** (Xbox layout): A = ✕, B = ○, X = □, Y = △, Start = Start, Back = Select.
The **Xbox / Guide button** opens the menu and pauses the game. The first controller
plugged in is player 1, the second is player 2.

**Keyboard** (player 1 by default):

| PS2 button | Key |
|---|---|
| D-pad | Arrow keys |
| Left stick | W A S D |
| □ / ✕ / ○ / △ | J / K / L / I (laid out like the controller's buttons) |
| L1 / R1 | U / O |
| L2 / R2 | Y / P |
| Start / Select | Enter / Tab |
| Menu | Esc |

The mouse buttons work too: left = □, right = △, middle = ○. Every key can be changed
in `saves\keys.ini`; the file explains how.

## Status and known issues

- Tested by hand: the intro, title and menus, single-player up to stage 3–4 and a game
  over, two-player versus, saving to and loading from the memory card, two controllers
  (and unplugging and replugging them), keyboard as player 1 or 2, rumble, and 16:9.
- Not tested yet: the later stages and the ending.
- In 16:9 the 3D is shown wider; the 2D menus and the films are stretched.
- Only the USA version works.

## Troubleshooting

- **The disc check refuses your file**: the message says why (not an `.iso`, not a
  PS2 disc, not Fantavision, another region, or a bad or modified copy). Compare your
  file with the checksums above.
- **The build fails**: attach the newest log from `logs\` to an issue. Logs contain no
  disc data. Never attach your disc image or anything from `toolkit\games\`.
- **Antivirus**: the game program is compiled on your PC, so it is new to every
  scanner. Windows Defender may slow down its first start or flag it.
- **Hold Shift** while starting `Fantavision.exe` to reach the window when the game
  won't start.

## Build it yourself (developers)

You need Git for Windows (for Git Bash). Everything else (Clang, CMake, Ninja, Python)
is a private copy the toolkit downloads, checked by SHA-256.

```
git clone https://github.com/Gowzers/FantavisionRecomp.git
cd FantavisionRecomp
sh scripts/get-toolkit.sh
cd tools/ps2-native-recomp
powershell -ExecutionPolicy Bypass -File scripts/portable.ps1
P=$(pwd)/tools/portable && export PATH="$P/llvm-mingw/bin:$P/cmake/bin:$P/ninja:$P/python:$PATH:$P/mingit/cmd:$P/mingit/usr/bin:$P/busybox"
bash scripts/setup.sh --native-only
bash scripts/port.sh fantavision <your .iso> --native-only --pnach ../../patches/fantavision-widescreen.pnach --pnach-section "Widescreen 16:9 (switchable)"
```

`get-toolkit.sh` clones ps2-native-recomp at the pinned commit and applies our
patches from `patches/ps2-native-recomp/`. Note: on Windows `port.sh` makes a hard
link to your `.iso`; build from a copy if you want the original left completely alone.

- The launcher: `sh launcher/build.sh` (uses the toolkit's Clang).
- A release folder: `sh scripts/make-release-folder.sh <folder>`.
- What was done, how it was tested, and the addresses we patch:
  [docs/progress.md](docs/progress.md), [docs/addresses.md](docs/addresses.md).

## How it works

ps2-native-recomp statically recompiles the PS2's main processor code (the game's
`SCUS_971.05`) into C++, and compiles it together with a runtime that emulates the rest
of the console (graphics, sound, the I/O processor, memory cards, controllers). This
repository adds:

- a **switchable 16:9 patch**: the game's 3D projection value is translated both ways,
  and a switch in unused memory picks one each frame, so 16:9 and 4:3 change without
  rebuilding;
- **toolkit changes** for this game (`patches/ps2-native-recomp/`): the Esc menu and
  its settings, keyboard as player 2, rumble on/off, a 1440p default resolution, and
  settings that a launcher can write before the first start;
- the **launcher** (`launcher/`), which checks the disc, builds and starts the game.

## Legal

Fantavision was developed and published by Sony Computer Entertainment. This project
is not affiliated with or endorsed by Sony Interactive Entertainment or any other
rights holder. "Fantavision" and "PlayStation" are trademarks of their owners.

This repository contains no game code, game data or BIOS. You need your own disc. We
cannot help you obtain a disc image, and issues asking for one are closed.

## Credits

- [ps2-native-recomp](https://github.com/exoteric33/ps2-native-recomp) by exoteric33
  and contributors, which started from Samir Nuri's ps2-web-recomp: the recompiler,
  runtime and build tools this port is built on.
- [PCSX2](https://github.com/PCSX2/pcsx2) by the PCSX2 Dev Team: the toolkit's PCSX2
  renderer.
- Arapapa, for the 16:9 value of Fantavision's widescreen patch in
  [PCSX2's patch collection](https://github.com/PCSX2/pcsx2_patches).
- [SDL](https://www.libsdl.org/), [wgpu-native](https://github.com/gfx-rs/wgpu-native)
  and [DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler),
  which the build downloads.
- The launcher started from the one in
  [Dead Ball Zone Recompiled](https://github.com/Gowzers/DeadBallZoneRecomp).

## License

| Part | License |
|---|---|
| This repository (launcher, patches, scripts, docs) | [GPL-3.0-or-later](LICENSE) |
| ps2-native-recomp (in the release's `toolkit\` folder, with our patches) | GPL-3.0-or-later; see its `NOTICE.txt` for the parts under other licenses |
| The game | not ours; you need your own disc |

A built game contains the toolkit's runtime, so it is under GPL-3.0-or-later too.
