#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .cache/tests
for variant in generic dsi; do
    flags=()
    if [ "$variant" = dsi ]; then flags+=(-DNDSH_DSI_NATIVE_SD); fi
    g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined \
        -fno-omit-frame-pointer -g "${flags[@]}" -Itests/stubs -Iinclude \
        src/Storage.cpp tests/storage_test.cpp -Wl,--wrap=stat,--wrap=chdir \
        -o ".cache/tests/storage-$variant"
    ".cache/tests/storage-$variant"
done
printf '%s\n' 'Storage policy checks passed (generic and native DSi SD; ASan/UBSan).'
