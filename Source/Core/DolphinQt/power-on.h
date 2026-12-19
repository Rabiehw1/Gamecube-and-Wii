// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-18 for Windows-only Gekko and Broadway builds.
#pragma once
// Modified 2026-12-19 for same-window playback during host initialization.
#ifdef __cplusplus
extern "C" {
#endif
void power_on_args(int *count, char **args);
int power_on_active(void);
void power_on_begin_window(void* window, int volume);
void power_on_end_window(void);
int power_on_tick(int volume);
unsigned power_on_serial(void);
void power_on_cancel(void);
#ifdef __cplusplus
}
#endif
