#include "sys_backend.h"
#include "audio.h"
#include <SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *SYSCTL_BIN = "/usr/local/bin/cafeos-sysctl.sh";

static bool file_exists(const char *p) {
    struct stat st;
    return stat(p, &st) == 0;
}

static bool run_cmd_capture(const char *cmd, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    FILE *fp = popen(cmd, "r");
    if (!fp) return false;
    size_t total = 0;
    while (total + 1 < out_sz) {
        size_t n = fread(out + total, 1, out_sz - 1 - total, fp);
        if (n == 0) break;
        total += n;
    }
    out[total] = '\0';
    int rc = pclose(fp);
    while (total > 0 && (out[total - 1] == '\n' || out[total - 1] == '\r')) {
        out[--total] = '\0';
    }
    return rc == 0;
}

static bool has_game_ext(const char *name, char *ext_out, size_t ext_sz) {
    const char *dot = strrchr(name, '.');
    if (!dot) return false;
    const char *exts[] = {".iso", ".wbfs", ".rvz", ".gcm", ".dol", ".elf", ".wad"};
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); i++) {
        if (strcasecmp(dot, exts[i]) == 0) {
            snprintf(ext_out, ext_sz, "%s", dot + 1);
            for (char *c = ext_out; *c; c++) *c = (char)toupper((unsigned char)*c);
            return true;
        }
    }
    return false;
}

static void scan_dir_games(AppState *app, const char *dir_path, int depth) {
    if (depth > 2 || app->game_count >= MAX_GAMES) return;
    DIR *d = opendir(dir_path);
    if (!d) return;

    struct dirent *ent;
    while ((ent = readdir(d)) != NULL && app->game_count < MAX_GAMES) {
        if (ent->d_name[0] == '.') continue;
        char full[512];
        snprintf(full, sizeof(full), "%s/%s", dir_path, ent->d_name);
        struct stat st;
        if (stat(full, &st) != 0) continue;

        if (S_ISDIR(st.st_mode)) {
            scan_dir_games(app, full, depth + 1);
        } else if (S_ISREG(st.st_mode)) {
            char ext[16];
            if (has_game_ext(ent->d_name, ext, sizeof(ext))) {
                GameEntry *g = &app->games[app->game_count++];
                snprintf(g->path, sizeof(g->path), "%s", full);
                snprintf(g->ext, sizeof(g->ext), "%s", ext);
                g->size_mb = (uint32_t)(st.st_size / (1024ULL * 1024ULL));
                snprintf(g->title, sizeof(g->title), "%s", ent->d_name);
                char *dot = strrchr(g->title, '.');
                if (dot) *dot = '\0';
            }
        }
    }
    closedir(d);
}

void sys_scan_games(AppState *app) {
    app->game_count = 0;
    char local_games[300];
    snprintf(local_games, sizeof(local_games), "%s/games", app->data_dir);
    scan_dir_games(app, local_games, 0);
    scan_dir_games(app, "/media", 0);
    scan_dir_games(app, "/mnt", 0);
    state_rebuild_channels(app);
}

void sys_refresh_status(AppState *app) {
    struct utsname u;
    if (uname(&u) == 0) {
        snprintf(app->sys.kernel, sizeof(app->sys.kernel), "%s %s", u.sysname, u.release);
        snprintf(app->sys.arch, sizeof(app->sys.arch), "%s", u.machine);
    } else {
        snprintf(app->sys.kernel, sizeof(app->sys.kernel), "Linux");
        snprintf(app->sys.arch, sizeof(app->sys.arch), "unknown");
    }

    /* Memory info */
    FILE *mf = fopen("/proc/meminfo", "r");
    if (mf) {
        char line[128];
        long mem_total_kb = 0, mem_avail_kb = 0;
        while (fgets(line, sizeof(line), mf)) {
            if (sscanf(line, "MemTotal: %ld kB", &mem_total_kb) == 1) continue;
            if (sscanf(line, "MemAvailable: %ld kB", &mem_avail_kb) == 1) continue;
        }
        fclose(mf);
        snprintf(app->sys.mem_str, sizeof(app->sys.mem_str), "%ld MB free / %ld MB total",
                 mem_avail_kb / 1024, mem_total_kb / 1024);
    } else {
        snprintf(app->sys.mem_str, sizeof(app->sys.mem_str), "N/A");
    }

    /* Storage info */
    struct statvfs vfs;
    if (statvfs("/", &vfs) == 0) {
        unsigned long long free_mb = ((unsigned long long)vfs.f_bavail * vfs.f_frsize) / (1024ULL * 1024ULL);
        unsigned long long total_mb = ((unsigned long long)vfs.f_blocks * vfs.f_frsize) / (1024ULL * 1024ULL);
        snprintf(app->sys.storage_str, sizeof(app->sys.storage_str), "%llu MB free / %llu MB total",
                 free_mb, total_mb);
    } else {
        snprintf(app->sys.storage_str, sizeof(app->sys.storage_str), "N/A");
    }

    /* Dolphin availability */
    app->sys.dolphin_available = (access("/usr/games/dolphin-emu", X_OK) == 0 ||
                                  access("/usr/bin/dolphin-emu", X_OK) == 0 ||
                                  access("/usr/bin/dolphin-emu-nogui", X_OK) == 0);

    /* User NAND check */
    char nand_marker[560];
    snprintf(nand_marker, sizeof(nand_marker), "%s/sys/uid.sys", app->nand_path);
    app->sys.nand_present = file_exists(nand_marker);

    /* Helper-backed queries */
    cafe_ipc_refresh(&app->cafe_ipc);
    if (access(SYSCTL_BIN, X_OK) == 0) {
        char buf[256];
        if (run_cmd_capture("/usr/local/bin/cafeos-sysctl.sh net-status", buf, sizeof(buf)) && buf[0]) {
            snprintf(app->sys.wifi_status, sizeof(app->sys.wifi_status), "%s", buf);
        } else {
            snprintf(app->sys.wifi_status, sizeof(app->sys.wifi_status), "No Wi-Fi adapter / Ethernet");
        }
        if (run_cmd_capture("/usr/local/bin/cafeos-sysctl.sh bt-status", buf, sizeof(buf)) && buf[0]) {
            snprintf(app->sys.bt_status, sizeof(app->sys.bt_status), "%s", buf);
        } else {
            snprintf(app->sys.bt_status, sizeof(app->sys.bt_status), "No Bluetooth adapter");
        }
        if (run_cmd_capture("/usr/local/bin/cafeos-sysctl.sh vol-get", buf, sizeof(buf)) && buf[0]) {
            int v = atoi(buf);
            if (v >= 0 && v <= 100) app->sys.volume_pct = v;
        }
        if (run_cmd_capture("/usr/local/bin/cafeos-sysctl.sh ip-addr", buf, sizeof(buf)) && buf[0]) {
            snprintf(app->sys.ip_str, sizeof(app->sys.ip_str), "%s", buf);
        } else {
            snprintf(app->sys.ip_str, sizeof(app->sys.ip_str), "127.0.0.1");
        }
    } else {
        snprintf(app->sys.wifi_status, sizeof(app->sys.wifi_status), "Host preview mode");
        snprintf(app->sys.bt_status, sizeof(app->sys.bt_status), "Host preview mode");
        snprintf(app->sys.ip_str, sizeof(app->sys.ip_str), "N/A");
    }
}

void sys_scan_wifi(AppState *app) {
    app->wifi_count = 0;
    if (access(SYSCTL_BIN, X_OK) != 0) {
        state_set_toast(app, "Wi-Fi scan requires CafeOS Linux runtime", 2500);
        return;
    }
    char out[2048];
    if (!run_cmd_capture("/usr/local/bin/cafeos-sysctl.sh wifi-scan", out, sizeof(out))) {
        state_set_toast(app, "No Wi-Fi hardware detected", 2500);
        return;
    }
    char *saveptr = NULL;
    char *line = strtok_r(out, "\n", &saveptr);
    while (line && app->wifi_count < MAX_WIFI_NETS) {
        char *c1 = strchr(line, ':');
        char *c2 = c1 ? strchr(c1 + 1, ':') : NULL;
        if (c1 && c2) {
            *c1 = '\0';
            *c2 = '\0';
            if (line[0] != '\0') {
                WifiNet *w = &app->wifi_nets[app->wifi_count++];
                snprintf(w->ssid, sizeof(w->ssid), "%s", line);
                snprintf(w->signal, sizeof(w->signal), "%s%%", c1 + 1);
                snprintf(w->security, sizeof(w->security), "%s", c2 + 1);
            }
        }
        line = strtok_r(NULL, "\n", &saveptr);
    }
    if (app->wifi_count == 0) {
        state_set_toast(app, "No Wi-Fi networks found", 2200);
    }
}

void sys_connect_wifi(AppState *app, const char *ssid, const char *psk) {
    if (access(SYSCTL_BIN, X_OK) != 0) return;
    pid_t pid = fork();
    if (pid == 0) {
        execl(SYSCTL_BIN, "cafeos-sysctl.sh", "wifi-connect", ssid, psk ? psk : "", (char *)NULL);
        _exit(1);
    } else if (pid > 0) {
        int st = 0;
        waitpid(pid, &st, 0);
        if (WIFEXITED(st) && WEXITSTATUS(st) == 0) {
            state_set_toast(app, "Wi-Fi connected", 2500);
        } else {
            state_set_toast(app, "Wi-Fi connection failed", 2500);
        }
        sys_refresh_status(app);
    }
}

void sys_bt_scan_pair(AppState *app) {
    if (access(SYSCTL_BIN, X_OK) != 0) {
        state_set_toast(app, "Bluetooth pairing requires CafeOS Linux runtime", 2500);
        return;
    }
    char buf[256];
    if (run_cmd_capture("/usr/local/bin/cafeos-sysctl.sh bt-scan", buf, sizeof(buf))) {
        state_set_toast(app, buf[0] ? buf : "Bluetooth scan started (10s)", 3000);
        state_add_message(app, "Bluetooth Wiimote discovery scan triggered.");
    } else {
        state_set_toast(app, "No Bluetooth adapter found", 2500);
    }
    sys_refresh_status(app);
}

void sys_set_volume(AppState *app, int delta) {
    int target = app->sys.volume_pct + delta;
    if (target < 0) target = 0;
    if (target > 100) target = 100;
    app->sys.volume_pct = target;
    if (access(SYSCTL_BIN, X_OK) == 0) {
        char cmd[128];
        snprintf(cmd, sizeof(cmd), "/usr/local/bin/cafeos-sysctl.sh vol-set %d", target);
        char buf[64];
        run_cmd_capture(cmd, buf, sizeof(buf));
    }
}

static const char *find_dolphin_bin(void) {
    const char *candidates[] = {
        "/usr/games/dolphin-emu",
        "/usr/bin/dolphin-emu",
        "/usr/bin/dolphin-emu-nogui"
    };
    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        if (access(candidates[i], X_OK) == 0) return candidates[i];
    }
    return NULL;
}

void sys_launch_game(AppState *app, const GameEntry *game) {
    const char *dolphin = find_dolphin_bin();
    if (!dolphin) {
        audio_play_sfx(SFX_ERROR);
        state_show_error(app, "150-3031", "nn_cmpt / vWii Runtime Unavailable",
                         "Dolphin core (dolphin-emu) is not installed in this OS image.\n"
                         "Install dolphin-emu or build with amd64/trixie support.");
        return;
    }

    char msg[220];
    snprintf(msg, sizeof(msg), "Launched title (PFID 15): %s", game->title);
    state_add_message(app, msg);

    cafe_ipc_prepare_title(game->title);
    audio_pause(true);
    pid_t pid = fork();
    if (pid == 0) {
        execl(dolphin, "dolphin-emu", "-b", "-e", game->path, (char *)NULL);
        _exit(127);
    } else if (pid > 0) {
        int st = 0;
        waitpid(pid, &st, 0);
    }
    audio_pause(false);
    cafe_ipc_close_title();
    sys_refresh_status(app);
}

void sys_launch_nand(AppState *app) {
    const char *dolphin = find_dolphin_bin();
    if (!dolphin) {
        audio_play_sfx(SFX_ERROR);
        state_show_error(app, "150-3032", "nn_cmpt / vWii Runtime Unavailable",
                         "Dolphin core (dolphin-emu) is not installed in this OS image.");
        return;
    }
    if (!app->sys.nand_present) {
        audio_play_sfx(SFX_ERROR);
        state_show_error(app, "160-0103", "User NAND Not Found",
                         "No user-supplied NAND dump was found in /var/lib/cafeos/nand.\n"
                         "Copy your legal BootMii/Dolphin NAND dump (sys/uid.sys) first.");
        return;
    }
    state_add_message(app, "Booted user-supplied NAND System Menu (nn_cmpt).");
    cafe_ipc_prepare_title("User NAND System Menu");
    audio_pause(true);
    pid_t pid = fork();
    if (pid == 0) {
        execl(dolphin, "dolphin-emu", "-b", "-u", app->nand_path, (char *)NULL);
        _exit(127);
    } else if (pid > 0) {
        int st = 0;
        waitpid(pid, &st, 0);
    }
    audio_pause(false);
    cafe_ipc_close_title();
}

void sys_power_action(const char *action) {
    if (access(SYSCTL_BIN, X_OK) != 0) return;
    pid_t pid = fork();
    if (pid == 0) {
        execl(SYSCTL_BIN, "cafeos-sysctl.sh", action, (char *)NULL);
        _exit(1);
    }
}
