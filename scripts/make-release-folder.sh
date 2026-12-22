#!/bin/sh
# Puts a release folder together (no game files: those are made on the player's PC from their disc):
#   Fantavision.exe            the launcher (launcher/build.sh)
#   VERSION                    this release's version
#   fantavision/               our widescreen patch and its switch file
#   toolkit/                   ps2-native-recomp's source at our branch (pinned commit + patches/ps2-native-recomp),
#                              with FILES.txt (its file list, for --data) and FANTAVISION_PIN.txt (which commit)
#
#   sh scripts/make-release-folder.sh <empty or new folder>
# Run it from Git Bash with the toolkit's portable tools first on the PATH (README: Building).
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd)
out=${1:?give the folder to fill}
tk=$repo/tools/ps2-native-recomp
if [ -e "$out" ] && [ -n "$(ls -A "$out" 2>/dev/null)" ]; then echo "$out is not empty" >&2; exit 2; fi
mkdir -p "$out/fantavision" "$out/toolkit"

sh "$repo/launcher/build.sh" "$out/Fantavision.exe"
rm -f "$out/fantavision_launcher.res.o"
cp "$repo/VERSION" "$repo/recomplauncher.json" "$repo/README.md" "$repo/LICENSE" "$out/"
cp "$repo/patches/fantavision-widescreen.pnach" "$repo/patches/fantavision-widescreen-switch.txt" "$out/fantavision/"

# the toolkit: what git has at our branch's last commit (no build output, no downloaded tools, no game files)
head=$(git -C "$tk" rev-parse HEAD)
base=$(git -C "$tk" merge-base HEAD 265be956a342a7da756eff627d2e4d972e4cf1ad)
count=$(git -C "$tk" rev-list --count "$base..HEAD")
git -C "$tk" archive --format=tar HEAD | tar -x -C "$out/toolkit"
git -C "$tk" ls-files > "$out/toolkit/FILES.txt"
printf '%s (ps2-native-recomp %s + %s patches of FantavisionRecomp)\n' "$(echo "$head" | cut -c1-12)" "$(echo "$base" | cut -c1-12)" "$count" > "$out/toolkit/FANTAVISION_PIN.txt"
echo "release folder: $out (toolkit $(cat "$out/toolkit/FANTAVISION_PIN.txt"))"
