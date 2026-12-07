#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p .cache/tests
cc -std=gnu11 -Wall -Wextra -Werror -Wno-misleading-indentation -fsanitize=address,undefined \
 -g -Idevkit/include devkit/src/crypto.c devkit/src/core.c devkit/tests/core_test.c -o .cache/tests/ddev-core
.cache/tests/ddev-core
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Idevkit/include \
 devkit/src/crypto.c devkit/src/boot.c devkit/tests/boot_test.c -o .cache/tests/ddev-boot
.cache/tests/ddev-boot
cc -std=gnu11 -Wall -Wextra -Werror -fPIC -shared -Idevkit/tests/stubs -Idevkit/include \
 devkit/src/crypto.c devkit/src/core.c devkit/src/boot.c devkit/src/nds.c devkit/tests/transport_fixture.c \
 -o .cache/tests/ddev-transport.so
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s devkit/tests -p 'test_*.py'
