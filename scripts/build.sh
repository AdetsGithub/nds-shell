#!/bin/bash
set -euo pipefail
cd /work
preset=${1:-blocksds-release}
case "$preset" in
    blocksds-release|blocksds-dsi) ;;
    *) echo "Usage: scripts/build.sh [blocksds-release|blocksds-dsi]" >&2; exit 2 ;;
esac
cmake --preset "$preset" -B "build/$preset"
cmake --build "build/$preset" -j"${BUILD_JOBS:-4}"
out="dist/$preset"
mkdir -p "$out"
cp "build/$preset/nds-shell.nds" "$out/nds-shell.nds"
(cd "$out" && sha256sum nds-shell.nds > SHA256SUMS)
git rev-parse HEAD > "$out/source-commit.txt"
git diff --binary HEAD > "$out/source-changes.patch"
wf-pacman -Q > "$out/toolchain-packages.txt"
