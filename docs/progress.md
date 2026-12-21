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
