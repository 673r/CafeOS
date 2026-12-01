#ifndef CAFEOS_CAFE_IPC_H
#define CAFEOS_CAFE_IPC_H

#include <stdbool.h>

typedef struct {
    int rampid;
    char ios_name[24];
    int bound_pfid;
    char mem_range[48];
    char status[16];
    char desc[64];
} CafeRampidRow;

typedef struct {
    char name[24];
    char category[24];
    char backing[64];
} CafeModuleRow;

typedef struct {
    bool connected;
    int active_pfid;
    long long cafe_epoch_sec;
    char epoch_iso[32];
    CafeRampidRow rampids[8];
    int rampid_count;
    CafeModuleRow modules[16];
    int module_count;
} CafeIpcSnapshot;

bool cafe_ipc_ping(void);
void cafe_ipc_refresh(CafeIpcSnapshot *snap);
bool cafe_ipc_switch_fg(int pfid);
bool cafe_ipc_prepare_title(const char *title);
bool cafe_ipc_close_title(void);

#endif
