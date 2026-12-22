#!/bin/sh
# Builds Fantavision.exe (the launcher) with the toolkit's portable llvm-mingw.
#   sh launcher/build.sh [output.exe]       default: work/launcher/Fantavision.exe
set -eu
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/.." && pwd)
out=${1:-$repo/work/launcher/Fantavision.exe}
bin=$repo/tools/ps2-native-recomp/tools/portable/llvm-mingw/bin
mkdir -p "$(dirname "$out")"
obj=$(dirname "$out")/fantavision_launcher.res.o
"$bin/x86_64-w64-mingw32-windres" -I "$here" "$here/fantavision_launcher.rc" -O coff -o "$obj"
"$bin/x86_64-w64-mingw32-clang" -std=c99 -O2 -Wall -Wextra -municode -mwindows -static \
  -o "$out" "$here/fantavision_launcher.c" "$obj" \
  -lcomctl32 -lcomdlg32 -lshell32 -lole32 -lbcrypt -luuid
echo "built $out"
