#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
scripts/check-storage.sh
gcc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Idevkit/include -c devkit/src/crypto.c -o .cache/tests/shared-crypto.o
g++ -std=c++23 -Wall -Wextra -Werror -Wno-unused-parameter -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -D__BLOCKSDS__ -Itests/stubs -Iinclude -Idevkit/include \
    src/Commands.cpp src/commands/grep.cpp src/TextFilter.cpp src/commands/find.cpp src/FileTree.cpp src/commands/filesystem.cpp src/FileCopy.cpp src/commands/checksum.cpp src/ChecksumManifest.cpp src/HashArt.cpp src/commands/binary.cpp src/BinaryTools.cpp src/FileHash.cpp .cache/tests/shared-crypto.o src/Storage.cpp tests/filesystem_commands_test.cpp \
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
gcc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Idevkit/include -c devkit/src/storage.c -o .cache/tests/publish-storage.o

g++ -std=c++23 -Wall -Wextra -Werror -Wformat=2 -Wno-unused-parameter \
    -fsanitize=address,undefined -fno-omit-frame-pointer -g -DNDSH_DEV_AGENT \
    -Itests/development-stubs -Iinclude -Idevkit/include src/Development.cpp src/FileCopy.cpp src/TextFilter.cpp src/GbaPolicy.cpp src/NetworkProbe.cpp src/HashArt.cpp src/LaunchPolicy.cpp src/GameCatalog.cpp src/BinaryTools.cpp src/WorkbenchLayout.cpp src/FileHash.cpp .cache/tests/shared-crypto.o \
    src/Lexer.cpp src/Parser.cpp src/Inventory.cpp src/FileTree.cpp src/WorkbenchRelease.cpp .cache/tests/publish-storage.o tests/development_test.cpp -o .cache/tests/development
.cache/tests/development > .cache/tests/development-result.log
printf '%s\n' 'Development smoke-test formatting and command-idle checks passed (ASan/UBSan).'

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/Inventory.cpp src/FileTree.cpp tests/inventory_test.cpp \
    -o .cache/tests/inventory
.cache/tests/inventory

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude -Idevkit/include src/FileHash.cpp \
    .cache/tests/shared-crypto.o tests/file_hash_test.cpp -o .cache/tests/file-hash
.cache/tests/file-hash

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude -Idevkit/include src/FileHash.cpp \
    src/WorkbenchLayout.cpp .cache/tests/shared-crypto.o tests/workbench_layout_test.cpp \
    -o .cache/tests/workbench-layout
.cache/tests/workbench-layout

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/BinaryTools.cpp tests/binary_tools_test.cpp \
    -o .cache/tests/binary-tools
.cache/tests/binary-tools

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/LaunchPolicy.cpp tests/launch_policy_test.cpp \
    -o .cache/tests/launch-policy
.cache/tests/launch-policy

gcc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Idevkit/include -c devkit/src/storage.c -o .cache/tests/launch-storage.o
g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude -Itests/stubs -Idevkit/include \
    src/commands/launch.cpp src/FileCopy.cpp src/GbaPolicy.cpp src/LaunchPolicy.cpp src/GameCatalog.cpp src/FileHash.cpp \
    .cache/tests/shared-crypto.o .cache/tests/launch-storage.o tests/launch_commands_test.cpp \
    -o .cache/tests/launch-commands
.cache/tests/launch-commands

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/HashArt.cpp tests/hash_art_test.cpp \
    -o .cache/tests/hash-art
.cache/tests/hash-art

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/GameCatalog.cpp src/GbaPolicy.cpp src/LaunchPolicy.cpp tests/game_catalog_test.cpp \
    -o .cache/tests/game-catalog
.cache/tests/game-catalog

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/NetworkProbe.cpp tests/network_probe_test.cpp \
    -Wl,--wrap=connect,--wrap=select -o .cache/tests/network-probe
.cache/tests/network-probe

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude -Itests/stubs src/commands/netcheck.cpp \
    src/NetworkProbe.cpp tests/netcheck_commands_test.cpp -o .cache/tests/netcheck-commands
.cache/tests/netcheck-commands

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/Lexer.cpp tests/lexer_bounds_test.cpp \
    -o .cache/tests/lexer-bounds
.cache/tests/lexer-bounds

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -ffunction-sections -fdata-sections -g -Iinclude -Itests/stubs \
    src/Shell.cpp src/Lexer.cpp src/Parser.cpp tests/shell_input_test.cpp \
    -Wl,--gc-sections -o .cache/tests/shell-input
.cache/tests/shell-input

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -ffunction-sections -fdata-sections -g -Iinclude -Itests/stubs \
    src/Shell.cpp src/Lexer.cpp src/Parser.cpp tests/shell_redirection_test.cpp \
    -Wl,--gc-sections -o .cache/tests/shell-redirection
.cache/tests/shell-redirection

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/GbaPolicy.cpp src/LaunchPolicy.cpp \
    tests/gba_policy_test.cpp -o .cache/tests/gba-policy
.cache/tests/gba-policy

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/FileTree.cpp tests/file_tree_test.cpp \
    -o .cache/tests/file-tree
.cache/tests/file-tree

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/TextFilter.cpp tests/text_filter_test.cpp \
    -o .cache/tests/text-filter
.cache/tests/text-filter

g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/FileCopy.cpp tests/file_copy_test.cpp \
    -o .cache/tests/file-copy
.cache/tests/file-copy
g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -DNDSH_TEST_IGNORED_EXCL -Iinclude \
    src/FileCopy.cpp tests/file_copy_test.cpp -Wl,--wrap=open -o .cache/tests/file-copy-sdk
.cache/tests/file-copy-sdk
g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude -Idevkit/include src/WorkbenchRelease.cpp \
    src/FileCopy.cpp src/FileHash.cpp src/LaunchPolicy.cpp .cache/tests/shared-crypto.o \
    .cache/tests/publish-storage.o tests/workbench_release_test.cpp -o .cache/tests/workbench-release
.cache/tests/workbench-release
g++ -std=c++23 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -g -Iinclude src/ChecksumManifest.cpp \
    tests/checksum_manifest_test.cpp -o .cache/tests/checksum-manifest
.cache/tests/checksum-manifest
