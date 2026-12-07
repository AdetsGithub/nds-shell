#!/bin/bash
set -euo pipefail
cd /work
preset=${1:-blocksds-release}
case "$preset" in
    blocksds-release|blocksds-dsi|blocksds-dsi-dev|blocksds-dsi-launcher) ;;
    *) echo "Usage: scripts/build.sh [blocksds-release|blocksds-dsi|blocksds-dsi-dev|blocksds-dsi-launcher]" >&2; exit 2 ;;
esac
revision=$(git rev-parse HEAD)
cmake --preset "$preset" -B "build/$preset"
cmake --build "build/$preset" -j"${BUILD_JOBS:-4}"
out="dist/$preset"
mkdir -p "$out"
cp "build/$preset/nds-shell.nds" "$out/nds-shell.nds"
cp "build/$preset/nds-shell.elf" "$out/nds-shell.elf"
(cd "$out" && sha256sum nds-shell.nds nds-shell.elf > SHA256SUMS)
printf '%s\n' "$revision" > "$out/source-commit.txt"
if [ "$(git rev-parse HEAD)" != "$revision" ]; then
    echo "Source revision changed during build; rebuild before deploying." >&2; exit 1
fi
git diff --binary HEAD > "$out/source-changes.patch"
wf-pacman -Q > "$out/toolchain-packages.txt"

if [[ "$preset" == *-dev || "$preset" == *-launcher ]]; then
    mkdir -p "$out/licenses" "$out/source"
    cp devkit/third_party/GPL-2.0.txt "$out/licenses/Development-GPL-2.0.txt"
    cp devkit/third_party/README.txt "$out/licenses/loader-notices.txt"
    # Include the actual source used, including uncommitted edits, without local secrets.
    tar --exclude=.git --exclude=.cache --exclude=build --exclude=dist --exclude=local \
        -czf "$out/source/nds-shell.tar.gz" .
fi
