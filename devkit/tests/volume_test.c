/* SPDX-License-Identifier: MIT */
#include "ddev.h"
#include <assert.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int __real_mkdir(const char *, mode_t);
static unsigned bare_volume_attempts;
int __wrap_mkdir(const char *path, mode_t mode) {
    if (!strcmp(path, "sd:")) {
        ++bare_volume_attempts;
        errno = EINVAL; /* FatFs rejects creating a volume root. */
        return -1;
    }
    return __real_mkdir(path, mode);
}
int main(void) {
    char root[] = "/tmp/ddev-volume-XXXXXX";
    assert(mkdtemp(root));
    assert(!chdir(root));
    assert(!__real_mkdir("sd:", 0700));
    Ddev d;
    assert(!ddev_init(&d, "sd:/DSiDev/work", NULL));
    assert(bare_volume_attempts == 0);
    assert(!ddev_init(&d, "sd:/DSiDev/work", NULL));
    assert(bare_volume_attempts == 0);
    assert(ddev_init(&d, "", NULL) == EINVAL);
    rmdir("sd:/DSiDev/work");
    rmdir("sd:/DSiDev");
    rmdir("sd:");
    assert(!chdir("/tmp"));
    assert(!rmdir(root));
    puts("Native SD volume-prefix checks passed");
}
