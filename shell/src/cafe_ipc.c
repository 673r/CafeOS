#include "cafe_ipc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define MCP_SOCKET_PATH "/run/cafeos/dev/mcp"

static bool mcp_exchange(const char *req, char *resp, size_t resp_sz) {
    if (!resp || resp_sz == 0) return false;
    resp[0] = '\0';

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return false;

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", MCP_SOCKET_PATH);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(fd);
        return false;
    }

    size_t rlen = strlen(req);
    size_t off = 0;
    while (off < rlen) {
        ssize_t n = write(fd, req + off, rlen - off);
        if (n <= 0) break;
        off += (size_t)n;
    }

    size_t total = 0;
    while (total + 1 < resp_sz) {
        ssize_t n = read(fd, resp + total, resp_sz - 1 - total);
        if (n <= 0) break;
        total += (size_t)n;
    }
    resp[total] = '\0';
    close(fd);
    return total > 0;
}

bool cafe_ipc_ping(void) {
    char resp[64];
    return mcp_exchange("PING\n", resp, sizeof(resp)) && strncmp(resp, "PONG", 4) == 0;
}

bool cafe_ipc_switch_fg(int pfid) {
    char req[64], resp[128];
    snprintf(req, sizeof(req), "SWITCH_FG %d\n", pfid);
    return mcp_exchange(req, resp, sizeof(resp)) && strncmp(resp, "OK", 2) == 0;
}

bool cafe_ipc_prepare_title(const char *title) {
    char req[256], resp[256];
    snprintf(req, sizeof(req), "PREPARE_TITLE %.180s\n", title ? title : "Unknown");
    return mcp_exchange(req, resp, sizeof(resp)) && strncmp(resp, "OK", 2) == 0;
}

bool cafe_ipc_close_title(void) {
    char resp[128];
    return mcp_exchange("CLOSE_TITLE\n", resp, sizeof(resp)) && strncmp(resp, "OK", 2) == 0;
}

static void populate_fallback(CafeIpcSnapshot *snap) {
    snap->connected = false;
    snap->active_pfid = 2;
    time_t now = time(NULL);
    snap->cafe_epoch_sec = (long long)now - 946684800LL;
    if (snap->cafe_epoch_sec < 0) snap->cafe_epoch_sec = 0;
    struct tm tm_now;
    gmtime_r(&now, &tm_now);
    strftime(snap->epoch_iso, sizeof(snap->epoch_iso), "%Y-%m-%dT%H:%M:%SZ", &tm_now);

    static const CafeRampidRow def_rows[8] = {
        {0, "COS-KERNEL",  0,  "0x08000000-0x0811FFFF", "ACTIVE",  "Cafe OS Kernel"},
        {1, "COS-ROOT",    1,  "0x30000000-0x31FFFFFF", "ACTIVE",  "root.rpx Supervisor"},
        {2, "COS-02",     -1,  "Reserved",              "STANDBY", "Reserved"},
        {3, "COS-03",     -1,  "Reserved",              "STANDBY", "Reserved"},
        {4, "COS-OVERLAY", 8,  "0x34000000-0x4FFFFFFF", "STANDBY", "Overlay App"},
        {5, "COS-HBM",     5,  "0x28000000-0x2FFFFFFF", "STANDBY", "HOME Menu"},
        {6, "COS-ERROR",   6,  "0x33000000-0x33FFFFFF", "STANDBY", "Error Display"},
        {7, "COS-MASTER",  2,  "0x50000000-0x8FFFFFFF", "ACTIVE",  "CafeOS System Menu"}
    };
    memcpy(snap->rampids, def_rows, sizeof(def_rows));
    snap->rampid_count = 8;

    static const CafeModuleRow def_mods[6] = {
        {"coreinit.rpl", "Kernel/IPC", "Built-in fallback"},
        {"proc_ui.rpl",  "Lifecycle",  "Built-in fallback"},
        {"erreula.rpl",  "Error UI",   "Built-in fallback"},
        {"gx2.rpl",      "Graphics",   "SDL2/Wayland"},
        {"padscore.rpl", "Wiimote",    "BlueZ/HID"},
        {"nn_cmpt.rpl",  "vWii Mode",  "Dolphin runtime"}
    };
    memcpy(snap->modules, def_mods, sizeof(def_mods));
    snap->module_count = 6;
}

void cafe_ipc_refresh(CafeIpcSnapshot *snap) {
    memset(snap, 0, sizeof(*snap));
    if (!cafe_ipc_ping()) {
        populate_fallback(snap);
        return;
    }
    snap->connected = true;

    char resp[4096];
    if (mcp_exchange("GET_SYS_TIME\n", resp, sizeof(resp))) {
        sscanf(resp, "OK TIME=%lld %31s", &snap->cafe_epoch_sec, snap->epoch_iso);
    }

    if (mcp_exchange("GET_RAMPID_TABLE\n", resp, sizeof(resp))) {
        char *saveptr = NULL;
        char *line = strtok_r(resp, "\n", &saveptr);
        while (line && snap->rampid_count < 8) {
            if (strncmp(line, "RAMPID ", 7) == 0) {
                char *p = line + 7;
                char *f1 = strchr(p, '|');
                char *f2 = f1 ? strchr(f1 + 1, '|') : NULL;
                char *f3 = f2 ? strchr(f2 + 1, '|') : NULL;
                char *f4 = f3 ? strchr(f3 + 1, '|') : NULL;
                char *f5 = f4 ? strchr(f4 + 1, '|') : NULL;
                if (f1 && f2 && f3 && f4 && f5) {
                    *f1 = *f2 = *f3 = *f4 = *f5 = '\0';
                    CafeRampidRow *r = &snap->rampids[snap->rampid_count++];
                    r->rampid = atoi(p);
                    snprintf(r->ios_name, sizeof(r->ios_name), "%s", f1 + 1);
                    r->bound_pfid = atoi(f2 + 1);
                    snprintf(r->mem_range, sizeof(r->mem_range), "%s", f3 + 1);
                    snprintf(r->status, sizeof(r->status), "%s", f4 + 1);
                    snprintf(r->desc, sizeof(r->desc), "%s", f5 + 1);
                    if (r->rampid == 7) snap->active_pfid = r->bound_pfid;
                }
            }
            line = strtok_r(NULL, "\n", &saveptr);
        }
    }

    if (mcp_exchange("LIST_MODULES\n", resp, sizeof(resp))) {
        char *saveptr = NULL;
        char *line = strtok_r(resp, "\n", &saveptr);
        while (line && snap->module_count < 16) {
            if (strncmp(line, "MOD ", 4) == 0) {
                char *p = line + 4;
                char *f1 = strchr(p, '|');
                char *f2 = f1 ? strchr(f1 + 1, '|') : NULL;
                if (f1 && f2) {
                    *f1 = *f2 = '\0';
                    CafeModuleRow *m = &snap->modules[snap->module_count++];
                    snprintf(m->name, sizeof(m->name), "%s", p);
                    snprintf(m->category, sizeof(m->category), "%s", f1 + 1);
                    snprintf(m->backing, sizeof(m->backing), "%s", f2 + 1);
                }
            }
            line = strtok_r(NULL, "\n", &saveptr);
        }
    }
}
