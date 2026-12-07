#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
expected=$(sha256sum Dockerfile | cut -d' ' -f1)
actual=$(docker image inspect --format '{{index .Config.Labels "nds-shell.dockerfile"}}' nds-shell-build 2>/dev/null || true)
if [ "$actual" != "$expected" ]; then
    docker build --label "nds-shell.dockerfile=$expected" -t nds-shell-build .
fi
exec docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp \
    -v "$PWD:/work" --entrypoint bash nds-shell-build "$@"
