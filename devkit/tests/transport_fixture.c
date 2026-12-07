/* SPDX-License-Identifier: MIT */
#include "ddev_nds.h"
#include <nds.h>
struct StubArgv stub_argv;
#include <stdint.h>
#include <time.h>
uint32_t Wifi_GetIP(void) { return 1; }
void Wifi_AutoConnect(void) {}
int Wifi_AssocStatus(void) { return 0; }
uint32_t Wifi_Random(void) {
    static uint32_t next = 12345;
    next = next * 1664525 + 1013904223;
    return next;
}
uint64_t systemCounterGetTicks(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ((uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec) * (33513982 / 64) / 1000000000;
}
