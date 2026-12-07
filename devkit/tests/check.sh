#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p .cache/tests
cc -std=gnu11 -Wall -Wextra -Werror -Wno-misleading-indentation -fsanitize=address,undefined \
 -g -Idevkit/include devkit/src/crypto.c devkit/src/core.c devkit/tests/core_test.c -o .cache/tests/ddev-core
.cache/tests/ddev-core
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s devkit/tests -p 'test_*.py'
