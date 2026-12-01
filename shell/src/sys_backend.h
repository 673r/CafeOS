#ifndef CAFEOS_SYS_BACKEND_H
#define CAFEOS_SYS_BACKEND_H

#include "state.h"

void sys_refresh_status(AppState *app);
void sys_scan_games(AppState *app);
void sys_scan_wifi(AppState *app);
void sys_connect_wifi(AppState *app, const char *ssid, const char *psk);
void sys_bt_scan_pair(AppState *app);
void sys_set_volume(AppState *app, int delta);
void sys_launch_game(AppState *app, const GameEntry *game);
void sys_launch_nand(AppState *app);
void sys_power_action(const char *action); /* "reboot" or "poweroff" */

#endif
