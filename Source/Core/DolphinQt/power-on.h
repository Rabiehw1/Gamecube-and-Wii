// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-18 for Windows-only Gekko and Broadway builds.
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
void power_on_args(int *count, char **args);
int power_on_active(void);
int power_on_tick(int volume);
const unsigned char *power_on_pixels(void);
unsigned power_on_serial(void);
void power_on_cancel(void);
#ifdef __cplusplus
}
#endif
