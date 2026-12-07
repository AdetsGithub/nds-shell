#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
scripts/check-storage.sh
g++ -std=c++23 -Wall -Wextra -Werror -Wno-unused-parameter -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -D__BLOCKSDS__ -Itests/stubs -Iinclude \
    src/Commands.cpp src/Storage.cpp tests/filesystem_commands_test.cpp \
    -o .cache/tests/filesystem-commands
.cache/tests/filesystem-commands
printf '%s\n' 'Filesystem command regression checks passed (ASan/UBSan).'
