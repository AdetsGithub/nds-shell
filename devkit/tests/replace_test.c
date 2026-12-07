/* SPDX-License-Identifier: MIT */
#include "ddev_storage.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int __real_rename(const char *, const char *);
static int fail_activate, fail_restore;
int __wrap_rename(const char *from, const char *to) {
    struct stat st;
    if (!stat(to, &st)) {
        errno = EEXIST;
        return -1;
    }
    if ((!strcmp(from, "staged") && fail_activate) ||
        (!strcmp(from, "target.old.ddev") && fail_restore)) {
        errno = EIO;
        return -1;
    }
    return __real_rename(from, to);
}
static void write_file(const char *name, const char *text) {
    FILE *f = fopen(name, "wb");
    assert(f);
    assert(fputs(text, f) >= 0);
    assert(!fclose(f));
}
static void check(const char *expected) {
    char text[16] = {0};
    FILE *f = fopen("target", "rb");
    assert(f);
    fread(text, 1, sizeof text - 1, f);
    fclose(f);
    assert(!strcmp(text, expected));
}
int main(void) {
    char root[] = "/tmp/ddev-replace-XXXXXX";
    assert(mkdtemp(root));
    assert(!chdir(root));
    write_file("target", "old");
    write_file("staged", "new");
    assert(!ddev_replace("staged", "target"));
    check("new");
    write_file("staged", "next");
    fail_activate = 1;
    assert(ddev_replace("staged", "target") == EIO);
    check("new");
    fail_restore = 1;
    assert(ddev_replace("staged", "target") == EIO);
    fail_restore = 0;
    assert(!ddev_restore("target"));
    check("new");
    fail_activate = 0;
    assert(!ddev_replace("staged", "target"));
    check("next");
    unlink("target");
    assert(!chdir("/tmp"));
    assert(!rmdir(root));
    puts("FatFs replacement and interrupted-activation checks passed");
}
