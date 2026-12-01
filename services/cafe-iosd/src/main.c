#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define MCP_SOCKET_DIR "/run/cafeos/dev"
#define MCP_SOCKET_PATH "/run/cafeos/dev/mcp"
#define MAX_TITLE_LIMIT 8000
#define CAFE_EPOCH_UNIX_OFFSET 946684800LL /* 2000-01-01 00:00:00 UTC */

typedef struct {
    int rampid;
    const char *ios_name;
    const char *mem_range;
    int bound_pfid;
    const char *desc;
    bool active;
} RampidSlot;

typedef struct {
    const char *name;
    const char *category;
    const char *backing;
} RplModule;

static volatile sig_atomic_t g_running = 1;
static unsigned long g_heartbeat = 0;
static int g_fg_pfid = 2; /* PFID 2 = System Menu */
static char g_active_title[128] = "CafeOS System Menu (PFID 2)";

static RampidSlot g_rampids[8] = {
    {0, "COS-KERNEL",  "0x08000000-0x0811FFFF (MEM0)",       0,  "Cafe OS Kernel / cafe-iosd", true},
    {1, "COS-ROOT",    "0x30000000-0x31FFFFFF (32 MiB)",     1,  "root.rpx Session Supervisor", true},
    {2, "COS-02",      "Reserved",                          -1,  "Reserved Slot 2", false},
    {3, "COS-03",      "Reserved",                          -1,  "Reserved Slot 3", false},
    {4, "COS-OVERLAY", "0x34000000-0x4FFFFFFF (448 MiB)",    8,  "Overlay / Background App", false},
    {5, "COS-HBM",     "0x28000000-0x2FFFFFFF (128 MiB)",    5,  "HOME Menu (HBM)", false},
    {6, "COS-ERROR",   "0x33000000-0x33FFFFFF (16 MiB)",     6,  "Error Display (erreula/OSFatal)", false},
    {7, "COS-MASTER",  "0x50000000-0x8FFFFFFF (1 GiB)",      2,  "Foreground Application", true}
};

static const RplModule g_modules[] = {
    {"coreinit.rpl",  "Kernel/IPC",    "cafe_ipc + Linux syscalls"},
    {"proc_ui.rpl",   "Lifecycle",     "Process foreground/overlay transitions"},
    {"sysapp.rpl",    "App Jump",      "Title launch & menu return"},
    {"erreula.rpl",   "Diagnostics",   "PFID 6 OSFatal / Error Display"},
    {"gx2.rpl",       "Graphics",      "Wayland/Cage + SDL2 + DRM/KMS"},
    {"vpad.rpl",      "Input",         "Pointer / GamePad abstraction"},
    {"padscore.rpl",  "Wiimote",       "hid-wiimote + BlueZ + IR"},
    {"sndcore2.rpl",  "Audio",         "PipeWire + WirePlumber PCM"},
    {"nn_cmpt.rpl",   "vWii Mode",     "Dolphin runtime + BYO-NAND"},
    {"nn_act.rpl",    "Accounts",      "Avatar Plaza local profiles"},
    {"nn_pdm.rpl",    "Play Log",      "Message Board event telemetry"},
    {"nsysnet.rpl",   "Network",       "NetworkManager / BSD sockets"},
    {"nsyskbd.rpl",   "Keyboard",      "USB HID keyboard events"}
};

static void on_sig(int sig) {
    (void)sig;
    g_running = 0;
}

static void mkdir_p(const char *path) {
    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    mkdir(tmp, 0755);
}

static void write_str(int fd, const char *s) {
    size_t len = strlen(s);
    size_t off = 0;
    while (off < len) {
        ssize_t n = write(fd, s + off, len - off);
        if (n <= 0) break;
        off += (size_t)n;
    }
}

static void handle_command(int cfd, char *line) {
    char *nl = strpbrk(line, "\r\n");
    if (nl) *nl = '\0';

    if (strcmp(line, "PING") == 0) {
        write_str(cfd, "PONG\n");
    } else if (strcmp(line, "HEARTBEAT") == 0) {
        g_heartbeat++;
        char resp[96];
        snprintf(resp, sizeof(resp), "OK HEARTBEAT %lu MAX_TITLES=%d\n", g_heartbeat, MAX_TITLE_LIMIT);
        write_str(cfd, resp);
    } else if (strcmp(line, "GET_RAMPID_TABLE") == 0) {
        for (int i = 0; i < 8; i++) {
            char row[256];
            const char *desc = g_rampids[i].desc;
            if (i == 7) desc = g_active_title;
            snprintf(row, sizeof(row), "RAMPID %d|%s|%d|%s|%s|%s\n",
                     g_rampids[i].rampid,
                     g_rampids[i].ios_name,
                     g_rampids[i].bound_pfid,
                     g_rampids[i].mem_range,
                     g_rampids[i].active ? "ACTIVE" : "STANDBY",
                     desc);
            write_str(cfd, row);
        }
        write_str(cfd, "END\n");
    } else if (strncmp(line, "SWITCH_FG ", 10) == 0) {
        int pfid = atoi(line + 10);
        g_fg_pfid = pfid;
        g_rampids[5].active = (pfid == 5);
        g_rampids[6].active = (pfid == 6);
        if (pfid == 2) {
            g_rampids[7].bound_pfid = 2;
            g_rampids[7].active = true;
            snprintf(g_active_title, sizeof(g_active_title), "CafeOS System Menu (PFID 2)");
        } else if (pfid == 15) {
            g_rampids[7].bound_pfid = 15;
            g_rampids[7].active = true;
        }
        char resp[128];
        snprintf(resp, sizeof(resp), "OK FG=%d RAMPID=%d\n",
                 g_fg_pfid, (pfid == 5) ? 5 : (pfid == 6 ? 6 : 7));
        write_str(cfd, resp);
    } else if (strncmp(line, "PREPARE_TITLE ", 14) == 0) {
        snprintf(g_active_title, sizeof(g_active_title), "%s", line + 14);
        g_fg_pfid = 15;
        g_rampids[7].bound_pfid = 15;
        g_rampids[7].active = true;
        char resp[192];
        snprintf(resp, sizeof(resp), "OK PREPARED PFID=15 RAMPID=7 TITLE=%s\n", g_active_title);
        write_str(cfd, resp);
    } else if (strcmp(line, "CLOSE_TITLE") == 0) {
        g_fg_pfid = 2;
        g_rampids[7].bound_pfid = 2;
        g_rampids[5].active = false;
        g_rampids[6].active = false;
        snprintf(g_active_title, sizeof(g_active_title), "CafeOS System Menu (PFID 2)");
        write_str(cfd, "OK CLOSED PFID=2 RAMPID=7\n");
    } else if (strcmp(line, "GET_SYS_TIME") == 0) {
        time_t now = time(NULL);
        long long cafe_sec = (long long)now - CAFE_EPOCH_UNIX_OFFSET;
        if (cafe_sec < 0) cafe_sec = 0;
        struct tm tm_now;
        gmtime_r(&now, &tm_now);
        char iso[32];
        strftime(iso, sizeof(iso), "%Y-%m-%dT%H:%M:%SZ", &tm_now);
        char resp[96];
        snprintf(resp, sizeof(resp), "OK TIME=%lld %s\n", cafe_sec, iso);
        write_str(cfd, resp);
    } else if (strcmp(line, "LIST_MODULES") == 0) {
        size_t n = sizeof(g_modules) / sizeof(g_modules[0]);
        for (size_t i = 0; i < n; i++) {
            char row[192];
            snprintf(row, sizeof(row), "MOD %s|%s|%s\n",
                     g_modules[i].name, g_modules[i].category, g_modules[i].backing);
            write_str(cfd, row);
        }
        write_str(cfd, "END\n");
    } else {
        write_str(cfd, "ERR UNKNOWN_CMD\n");
    }
}

int main(void) {
    signal(SIGINT, on_sig);
    signal(SIGTERM, on_sig);
    signal(SIGPIPE, SIG_IGN);

    mkdir_p(MCP_SOCKET_DIR);
    unlink(MCP_SOCKET_PATH);

    int srv = socket(AF_UNIX, SOCK_STREAM, 0);
    if (srv < 0) {
        perror("cafe-iosd: socket");
        return 1;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", MCP_SOCKET_PATH);

    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("cafe-iosd: bind");
        close(srv);
        return 1;
    }

    chmod(MCP_SOCKET_DIR, 0755);
    chmod(MCP_SOCKET_PATH, 0666);

    if (listen(srv, 16) < 0) {
        perror("cafe-iosd: listen");
        close(srv);
        return 1;
    }

    fprintf(stdout, "CAFE_IOSD_READY socket=%s\n", MCP_SOCKET_PATH);
    fflush(stdout);
    fprintf(stderr, "CAFE_IOSD_READY socket=%s\n", MCP_SOCKET_PATH);
    fflush(stderr);

    while (g_running) {
        int cfd = accept(srv, NULL, NULL);
        if (cfd < 0) {
            if (errno == EINTR) continue;
            break;
        }
        char buf[512];
        ssize_t n = read(cfd, buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            handle_command(cfd, buf);
        }
        close(cfd);
    }

    close(srv);
    unlink(MCP_SOCKET_PATH);
    return 0;
}
