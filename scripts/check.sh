#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
scripts/check-storage.sh
g++ -std=c++23 -Wall -Wextra -Werror -Wno-unused-parameter -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -D__BLOCKSDS__ -Itests/stubs -Iinclude \
    src/Commands.cpp src/commands/filesystem.cpp src/Storage.cpp tests/filesystem_commands_test.cpp \
    -o .cache/tests/filesystem-commands
.cache/tests/filesystem-commands
printf '%s\n' 'Filesystem command regression checks passed (ASan/UBSan).'
g++ -std=c++23 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-variable \
    -fsanitize=address,undefined -fno-omit-frame-pointer -g -D__BLOCKSDS__ \
    -Itests/wifi-stubs -Iinclude src/commands/wifi.cpp tests/wifi_commands_test.cpp \
    -o .cache/tests/wifi-commands
.cache/tests/wifi-commands
printf '%s\n' 'Wi-Fi command regression checks passed (ASan/UBSan).'
g++ -std=c++23 -Wall -Wextra -Werror -Wno-unused-parameter \
    -fsanitize=address,undefined -fno-omit-frame-pointer -g -Iinclude \
    src/Lexer.cpp src/Parser.cpp tests/parser_test.cpp -o .cache/tests/parser
.cache/tests/parser
printf '%s\n' 'Redirection lexer/parser regression checks passed (ASan/UBSan).'

devkit/tests/check.sh

g++ -std=c++23 -Wall -Wextra -Werror -Wformat=2 -Wno-unused-parameter \
    -fsanitize=address,undefined -fno-omit-frame-pointer -g -DNDSH_DEV_AGENT \
    -Itests/development-stubs -Iinclude -Idevkit/include src/Development.cpp \
    src/Lexer.cpp src/Parser.cpp src/Inventory.cpp tests/development_test.cpp -o .cache/tests/development
.cache/tests/development > .cache/tests/development-result.log
printf '%s\n' 'Development smoke-test formatting and command-idle checks passed (ASan/UBSan).'

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/Inventory.cpp tests/inventory_test.cpp \
    -o .cache/tests/inventory
.cache/tests/inventory
