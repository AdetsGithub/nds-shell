/* SPDX-License-Identifier: MIT */
#include "ddev.h"
#include <assert.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static int idle_state = 1;
static int idle(void) { return idle_state; }
static int test_fixture(const char *name, char *result, size_t capacity) {
    (void)name;
    (void)capacity;
    strcpy(result, "pass");
    return 0;
}
static Ddev dev;
static uint8_t output[DDEV_MAX];
static size_t length;
static int run(const uint8_t *p, size_t n) { return ddev_execute(&dev, p, n, output, &length); }
int main(void) {
    uint8_t digest[32];
    DdevSha sha;
    const uint8_t abc[32] = {0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40,
                             0xde, 0x5d, 0xae, 0x22, 0x23, 0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17,
                             0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad};
    ddev_sha_init(&sha);
    ddev_sha_update(&sha, "abc", 3);
    ddev_sha_final(&sha, digest);
    assert(!memcmp(digest, abc, 32));
    char root[] = "/tmp/ddev-test-XXXXXX";
    assert(mkdtemp(root));
    assert(!ddev_init(&dev, root, NULL));
    const char *bad[] = {"../x",   "/etc/passwd", "a/../b",  "a//b",  "a/",   "a:b", "a\\b",
                         "a.ddev", "a.DDEV",      ".hidden", "a/./b", "a./b", ""};
    char path[DDEV_PATH];
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++)
        assert(ddev_path(&dev, bad[i], path));
    assert(!ddev_path(&dev, "data/a.txt", path));
    const uint8_t mkdir[] = {DDEV_MKDIR, 'd', 'a', 't', 'a', 0};
    assert(!run(mkdir, sizeof mkdir));
    uint8_t begin[64] = {DDEV_BEGIN};
    strcpy((char *)begin + 1, "data/a.txt");
    size_t at = 1 + strlen((char *)begin + 1) + 1;
    ddev_put32(begin + at, 3);
    memcpy(begin + at + 4, abc, 32);
    assert(!run(begin, at + 36));
    uint8_t write[] = {DDEV_CHUNK_WRITE, 0, 0, 0, 0, 'a', 'b', 'c'};
    assert(!run(write, sizeof write));
    assert(run(write, sizeof write) == EINVAL);
    uint8_t finish[] = {DDEV_FINISH};
    assert(!run(finish, 1));
    uint8_t read[40] = {DDEV_READ};
    strcpy((char *)read + 1, "data/a.txt");
    size_t count = 1 + strlen((char *)read + 1) + 1;
    ddev_put32(read + count, 0);
    assert(!run(read, count + 4));
    assert(length == 3 && !memcmp(output, "abc", 3));
    /* Partial and bad-hash replacements preserve the installed file. */
    assert(!run(begin, at + 36));
    assert(run(finish, 1) == EINVAL);
    ddev_close(&dev);
    assert(!run(read, count + 4) && length == 3);
    begin[at + 4] ^= 1;
    assert(!run(begin, at + 36));
    assert(!run(write, sizeof write));
    assert(run(finish, 1) == EBADMSG);
    assert(!run(read, count + 4) && length == 3 && !memcmp(output, "abc", 3));
    snprintf(path, sizeof path, "%s/link", root);
    assert(!symlink("/tmp", path));
    assert(ddev_path(&dev, "link/escape", path) == EACCES);
    uint8_t input[17] = {DDEV_INPUT};
    assert(run(input, sizeof input) == EACCES);
    for (size_t n = 0; n < sizeof begin; n++) {
        uint8_t fuzz[64];
        memcpy(fuzz, begin, sizeof fuzz);
        fuzz[0] = 255;
        assert(run(fuzz, n));
    }
    dev.hooks.idle = idle;
    dev.hooks.test = test_fixture;
    uint8_t test[] = {DDEV_TEST, 's', 'm', 'o', 'k', 'e', 0};
    idle_state = 0;
    assert(run(test, sizeof test) == EBUSY);
    idle_state = 1;
    assert(!run(test, sizeof test));
    ddev_put32(input + 1, 1);
    ddev_put32(input + 5, 2);
    assert(!run(input, sizeof input));
    unsigned held = 0, pressed = 0, x = 0, y = 0;
    ddev_input_frame(&dev, &held, &pressed, &x, &y);
    assert(held == 1 && pressed == 1);
    held = pressed = 0;
    ddev_input_frame(&dev, &held, &pressed, &x, &y);
    assert(held == 1 && pressed == 0);
    uint8_t end[] = {DDEV_RETURN};
    assert(!run(end, 1));
    assert(run(input, sizeof input) == EACCES);
    ddev_close(&dev);
    char file[DDEV_PATH];
    snprintf(file, sizeof file, "%s/data/a.txt", root);
    unlink(file);
    snprintf(file, sizeof file, "%s/data", root);
    rmdir(file);
    snprintf(file, sizeof file, "%s/link", root);
    unlink(file);
    rmdir(root);
    puts("DSiDev core checks passed");
}
