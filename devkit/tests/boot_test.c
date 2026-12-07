/* SPDX-License-Identifier: MIT */
#include "ddev_boot.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int main(void) {
    char temporary[] = "/tmp/ddev-boot-XXXXXX";
    assert(mkdtemp(temporary));
    assert(!chdir(temporary));
    assert(!mkdir("sd:", 0700));
    assert(!mkdir("sd:/DSiDev", 0700));
    uint8_t key[32] = {7}, first[16], second[16];
    assert(!ddev_boot_nonce(key, first));
    assert(!ddev_boot_nonce(key, second));
    assert(memcmp(first, second, 16));
    const char *good = "sd:/DSiDev/work/apps/good/main.nds",
               *bad = "sd:/DSiDev/work/apps/bad/main.nds";
    char recovered[240];
    assert(ddev_boot_recover(recovered, sizeof recovered) == ENOENT);
    assert(!ddev_boot_ready(good));
    assert(!ddev_boot_pending(bad));
    assert(!ddev_boot_recover(recovered, sizeof recovered));
    assert(!strcmp(recovered, good));
    assert(!ddev_boot_pending(good)); /* Fallback attempt must not start a boot loop. */
    assert(ddev_boot_recover(recovered, sizeof recovered) == ENOENT);
    assert(!ddev_boot_pending(bad));
    assert(!ddev_boot_ready(bad));
    assert(ddev_boot_recover(recovered, sizeof recovered) == ENOENT);
    FILE *damaged = fopen("sd:/DSiDev/session", "wb");
    assert(damaged);
    fputs("damaged", damaged);
    fclose(damaged);
    assert(ddev_boot_nonce(key, first) == EBADMSG);
    remove("sd:/DSiDev/session");
    remove("sd:/DSiDev/good");
    rmdir("sd:/DSiDev");
    rmdir("sd:");
    assert(!chdir("/tmp"));
    assert(!rmdir(temporary));
    puts("Boot recovery checks passed");
}
