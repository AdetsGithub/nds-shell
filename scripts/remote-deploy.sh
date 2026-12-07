#!/bin/bash
# Build, publish, launch and collect controlled hardware-test results.
set -euo pipefail
root=$(CDPATH='' cd -- "$(dirname "$0")/.." && pwd)
application=${1:?Usage: scripts/remote-deploy.sh [nds-shell|DSiSSH]}
case "$application" in
    nds-shell) project=$root; rom=$root/dist/blocksds-dsi-dev/nds-shell.nds ;;
    DSiSSH) project=$root/../DSiSSH; rom=$project/dist/development/DSiSSH-dev.nds ;;
    *) echo 'Unknown application' >&2; exit 2 ;;
esac
if [ -n "$(git -C "$project" status --porcelain)" ]; then
    echo 'Commit source changes before deploying a reproducible build.' >&2
    exit 1
fi
if [ "$application" = nds-shell ]; then
    (cd "$project" && scripts/container.sh scripts/check.sh)
else
    (cd "$project" && scripts/check.sh)
fi
if [ "$application" = nds-shell ]; then
    (cd "$root" && scripts/container.sh devkit/tests/check.sh && scripts/container.sh scripts/build.sh blocksds-dsi-dev)
else
    (cd "$project" && scripts/container.sh scripts/build-dev.sh && scripts/dev-ssh-fixture.sh)
fi
revision=$(git -C "$project" rev-parse HEAD)
results=$root/local/dsidev/results/$application/$revision/$(date -u +%Y%m%dT%H%M%SZ)
mkdir -p "$results"
"$root/scripts/dsidev" deploy "$application" "$rom" --revision "$revision" --launch > "$results/deployment.json"
if [ "$application" = DSiSSH ]; then
    "$root/scripts/dsidev" mkdir fixtures
    "$root/scripts/dsidev" put "$project/local/dsidev-fixture/fingerprint.txt" fixtures/fingerprint.txt
    "$root/scripts/dsidev" test ssh > "$results/ssh.json"
fi
"$root/scripts/dsidev" test smoke > "$results/smoke.json"
"$root/scripts/dsidev" input 1 1
"$root/scripts/dsidev" input 4096 2 --x 60 --y 140
"$root/scripts/dsidev" test input-check > "$results/input.json"
"$root/scripts/dsidev" capture "$results/screens"
"$root/scripts/dsidev" status > "$results/status.json"
"$root/scripts/dsidev" end
printf 'Hardware results: %s\n' "$results"
