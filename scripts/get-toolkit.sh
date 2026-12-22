#!/bin/sh
# Gets the toolkit for development: ps2-native-recomp at the pinned commit, with our patches
# (patches/ps2-native-recomp/*.patch) on a branch named fantavision, in tools/ps2-native-recomp.
#
#   sh scripts/get-toolkit.sh [source [folder]]
#     source  the toolkit's git URL (default: GitHub) or a local clone that has the pinned commit
#     folder  where to put it (default: tools/ps2-native-recomp)
#
# Then, from Git Bash in the toolkit folder: powershell -ExecutionPolicy Bypass -File scripts/portable.ps1,
# put tools/portable's folders first on the PATH, and run scripts/setup.sh --native-only (README: Build it yourself).
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd)
pin=265be956a342a7da756eff627d2e4d972e4cf1ad
src=${1:-https://github.com/exoteric33/ps2-native-recomp.git}
dest=${2:-$repo/tools/ps2-native-recomp}
if [ -e "$dest" ]; then echo "$dest already exists: remove or rename it first" >&2; exit 2; fi
git clone --no-checkout "$src" "$dest"
git -C "$dest" checkout -q -B fantavision "$pin"
# git am records a committer; use a neutral one when this PC has none set up
who=""
git -C "$dest" config user.email > /dev/null 2>&1 || who="-c user.name=FantavisionRecomp -c user.email=fantavision@localhost"
# shellcheck disable=SC2086
git -C "$dest" $who am -q --committer-date-is-author-date "$repo"/patches/ps2-native-recomp/*.patch
echo "toolkit ready in $dest: $(git -C "$dest" log --oneline -1)"
