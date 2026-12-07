/* SPDX-License-Identifier: MIT */
#ifndef DDEV_NDS_H
#define DDEV_NDS_H
#include "ddev.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Call after native SD mounting. No configuration means development stays disabled. */
int ddev_nds_init(const char *application, const char *revision, const DdevHooks *hooks);
const char *ddev_nds_startup_stage(void);
/* Workspace ROM path recorded from argv; empty when not launched from workspace. */
const char *ddev_nds_running_path(void);
void ddev_nds_tick(void);
void ddev_nds_input(unsigned *held, unsigned *pressed, unsigned *x, unsigned *y);
int ddev_nds_testing(void);
int ddev_nds_enabled(void);
void ddev_nds_stop(void);
/* Capture the supported bitmap/text backgrounds, excluding sprites, 3D and affine transforms. */
int ddev_nds_capture(const char *directory);
int ddev_nds_launch(const char *path);
/* Local shell only: launch a native-SD program without agent health journaling. */
int ddev_nds_launch_local(const char *path);
#ifdef __cplusplus
}
#endif
#endif
