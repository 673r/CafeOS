#include "sys_backend.h"
#include "audio.h"
#include <SDL.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <ctype.h>
#include <dirent.h>
#include <poll.h>
#include <signal.h>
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
static const char *DOLPHIN_LAUNCHER = "/usr/local/bin/cafeos-launch-dolphin.sh";
static SDL_Window *g_main_win = NULL;
static pid_t g_game_pid = -1;
static Display *g_x11_dpy = NULL;
static bool g_x11_grabbed = false;
static uint32_t g_last_x11_try = 0;
static SDL_GameController **g_pad_ref = NULL;

void sys_set_window(SDL_Window *win) {
    g_main_win = win;
}

void sys_set_pad_ref(SDL_GameController **pad_ref) {
    g_pad_ref = pad_ref;
}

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
                snprintf(g->title, sizeof(g->title), "%.95s", ent->d_name);
                char *dot = strrchr(g->title, '.');
                if (dot) *dot = '\0';
                size_t tlen = strlen(g->title);
                if (tlen > 5 && strcasecmp(g->title + tlen - 5, ".nkit") == 0) {
                    g->title[tlen - 5] = '\0';
                    snprintf(g->ext, sizeof(g->ext), "NKIT");
                }
                /* Strip region/language parenthetical tags & brackets for clean Wii Channel titles */
                char clean[96];
                size_t ci = 0;
                int paren_depth = 0;
                int brack_depth = 0;
                for (size_t si = 0; g->title[si] && ci + 1 < sizeof(clean); si++) {
                    char c = g->title[si];
                    if (c == '(') { paren_depth++; continue; }
                    if (c == ')' && paren_depth > 0) { paren_depth--; continue; }
                    if (c == '[') { brack_depth++; continue; }
                    if (c == ']' && brack_depth > 0) { brack_depth--; continue; }
                    if (paren_depth > 0 || brack_depth > 0) continue;
                    if (c == '_' ) c = ' ';
                    if (c == ' ' && (ci == 0 || clean[ci - 1] == ' ')) continue;
                    clean[ci++] = c;
                }
                while (ci > 0 && (clean[ci - 1] == ' ' || clean[ci - 1] == '-')) ci--;
                clean[ci] = '\0';
                if (clean[0] != '\0') {
                    snprintf(g->title, sizeof(g->title), "%s", clean);
                }
            }
        }
    }
    closedir(d);
}

static int cmp_game_entry(const void *pa, const void *pb) {
    const GameEntry *a = (const GameEntry *)pa;
    const GameEntry *b = (const GameEntry *)pb;
    int r = strcasecmp(a->title, b->title);
    if (r != 0) return r;
    return strcmp(a->path, b->path);
}

void sys_scan_games(AppState *app) {
    app->game_count = 0;
    char local_games[300];
    snprintf(local_games, sizeof(local_games), "%s/games", app->data_dir);
    scan_dir_games(app, local_games, 0);
    scan_dir_games(app, "/media", 0);
    scan_dir_games(app, "/mnt", 0);
    if (app->game_count > 1) {
        qsort(app->games, (size_t)app->game_count, sizeof(GameEntry), cmp_game_entry);
    }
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

    /* User NAND check: require both uid.sys and System Menu title.tmd */
    char nand_marker[560];
    char nand_tmd[560];
    snprintf(nand_marker, sizeof(nand_marker), "%s/sys/uid.sys", app->nand_path);
    snprintf(nand_tmd, sizeof(nand_tmd), "%s/title/00000001/00000002/content/title.tmd", app->nand_path);
    app->sys.nand_present = file_exists(nand_marker) && file_exists(nand_tmd);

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
        "/usr/games/dolphin-emu-nogui",
        "/usr/bin/dolphin-emu-nogui",
        "/usr/games/dolphin-emu",
        "/usr/bin/dolphin-emu"
    };
    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        if (access(candidates[i], X_OK) == 0) return candidates[i];
    }
    return NULL;
}

static int x11_nonfatal_error(Display *d, XErrorEvent *ev) {
    (void)d;
    (void)ev;
    return 0;
}

static void x11_arm_grab(bool arm) {
    static const KeySym k_syms[2] = {XK_Home, XK_F1};
    static const unsigned int k_mods[4] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};

    if (!arm) {
        if (g_x11_dpy && g_x11_grabbed) {
            Window root = DefaultRootWindow(g_x11_dpy);
            for (int i = 0; i < 2; i++) {
                KeyCode kc = XKeysymToKeycode(g_x11_dpy, k_syms[i]);
                if (!kc) continue;
                for (int m = 0; m < 4; m++) {
                    XUngrabKey(g_x11_dpy, kc, k_mods[m], root);
                }
            }
            for (int m = 0; m < 4; m++) {
                XUngrabButton(g_x11_dpy, Button2, k_mods[m], root);
            }
            XSync(g_x11_dpy, False);
            while (XPending(g_x11_dpy) > 0) {
                XEvent ev;
                XNextEvent(g_x11_dpy, &ev);
            }
        }
        g_x11_grabbed = false;
        return;
    }

    if (!g_x11_dpy) {
        XSetErrorHandler(x11_nonfatal_error);
        const char *disp = getenv("DISPLAY");
        if (!disp || !*disp) disp = ":0";
        g_x11_dpy = XOpenDisplay(disp);
        if (!g_x11_dpy) return;
    }

    if (!g_x11_grabbed) {
        Window root = DefaultRootWindow(g_x11_dpy);
        for (int i = 0; i < 2; i++) {
            KeyCode kc = XKeysymToKeycode(g_x11_dpy, k_syms[i]);
            if (!kc) continue;
            for (int m = 0; m < 4; m++) {
                XGrabKey(g_x11_dpy, kc, k_mods[m], root, False,
                         GrabModeAsync, GrabModeAsync);
            }
        }
        for (int m = 0; m < 4; m++) {
            XGrabButton(g_x11_dpy, Button2, k_mods[m], root, False,
                        ButtonPressMask, GrabModeAsync, GrabModeAsync, None, None);
        }
        XSelectInput(g_x11_dpy, root, KeyPressMask | ButtonPressMask);
        XSync(g_x11_dpy, False);
        while (XPending(g_x11_dpy) > 0) {
            XEvent ev;
            XNextEvent(g_x11_dpy, &ev);
        }
        g_x11_grabbed = true;
        static bool logged_ok = false;
        if (!logged_ok) {
            logged_ok = true;
            fprintf(stderr, "CAFEOS_X11_GRAB_OK\n");
            fflush(stderr);
        }
    }
}

static void x11_close(void) {
    x11_arm_grab(false);
    if (g_x11_dpy) {
        XCloseDisplay(g_x11_dpy);
        g_x11_dpy = NULL;
    }
}

static void restore_shell_window(void) {
    if (g_main_win) {
        SDL_ShowWindow(g_main_win);
        SDL_RaiseWindow(g_main_win);
        SDL_ShowCursor(SDL_DISABLE);
        SDL_PumpEvents();
        SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
    }
    audio_pause(false);
}

static void read_dolphin_log_tail(char *err_tail, size_t err_sz) {
    if (!err_tail || err_sz == 0) return;
    err_tail[0] = '\0';
    FILE *lf = fopen("/tmp/cafeos-dolphin.log", "r");
    if (!lf) return;
    char line[256];
    while (fgets(line, sizeof(line), lf)) {
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = '\0';
        if (l > 0) snprintf(err_tail, err_sz, "%s", line);
    }
    fclose(lf);
}

static bool start_dolphin_process(AppState *app, const char *mode,
                                  const char *target, const char *title) {
    x11_close();
    snprintf(app->active_game_mode, sizeof(app->active_game_mode), "%s", mode);
    snprintf(app->active_game_target, sizeof(app->active_game_target), "%s", target);
    snprintf(app->active_game_title, sizeof(app->active_game_title), "%s", title);

    cafe_ipc_prepare_title(title);
    audio_pause(true);
    if (g_main_win) {
        SDL_HideWindow(g_main_win);
        SDL_PumpEvents();
    }

    pid_t pid = fork();
    if (pid == 0) {
        setpgid(0, 0);
        if (access(DOLPHIN_LAUNCHER, X_OK) == 0) {
            char up_arg[8];
            int um = (app->upscaler_mode >= 0 && app->upscaler_mode <= 2) ? app->upscaler_mode : 1;
            snprintf(up_arg, sizeof(up_arg), "%d", um);
            execl(DOLPHIN_LAUNCHER, "cafeos-launch-dolphin.sh",
                  mode, target, app->widescreen_16_9 ? "1" : "0", up_arg, (char *)NULL);
        } else {
            const char *dolphin = find_dolphin_bin();
            if (dolphin) {
                if (strcmp(mode, "nand") == 0) {
                    execl(dolphin, "dolphin-emu-nogui", "-p", "x11", "-u", target, (char *)NULL);
                } else {
                    execl(dolphin, "dolphin-emu-nogui", "-p", "x11", "-e", target, (char *)NULL);
                }
            }
        }
        _exit(127);
    }

    if (pid < 0) {
        restore_shell_window();
        cafe_ipc_close_title();
        cafe_ipc_switch_fg(2);
        app->game_running = false;
        app->game_paused = false;
        return false;
    }

    g_game_pid = pid;
    g_last_x11_try = 0;
    app->game_running = true;
    app->game_paused = false;
    app->game_want_resume = false;
    x11_arm_grab(true);
    return true;
}

void sys_game_pause(AppState *app) {
    if (!app->game_running || app->game_paused || g_game_pid <= 0) return;
    x11_arm_grab(false);
    kill(-g_game_pid, SIGSTOP);
    app->game_paused = true;

    restore_shell_window();
    audio_play_sfx(SFX_SELECT);

    app->prev_screen = SCREEN_GRID;
    app->screen = SCREEN_HOME_MENU;
    app->home_anim = 0.01f;
    app->home_closing = false;
    cafe_ipc_switch_fg(5);
    cafe_ipc_refresh(&app->cafe_ipc);
}

void sys_game_resume(AppState *app) {
    if (!app->game_running || !app->game_paused || g_game_pid <= 0) return;
    if (g_main_win) {
        SDL_HideWindow(g_main_win);
        SDL_PumpEvents();
    }
    audio_pause(true);
    app->game_paused = false;
    cafe_ipc_switch_fg(15);
    x11_arm_grab(true);
    kill(-g_game_pid, SIGCONT);
    fprintf(stderr, "CAFEOS_GAME_RESUMED\n");
    fflush(stderr);
}

void sys_game_stop(AppState *app) {
    x11_close();
    if (g_game_pid > 0) {
        kill(-g_game_pid, SIGCONT);
        kill(-g_game_pid, SIGTERM);
        int st = 0;
        for (int i = 0; i < 30; i++) {
            pid_t r = waitpid(g_game_pid, &st, WNOHANG);
            if (r == g_game_pid || r < 0) break;
            SDL_Delay(50);
        }
        if (waitpid(g_game_pid, &st, WNOHANG) == 0) {
            kill(-g_game_pid, SIGKILL);
            waitpid(g_game_pid, &st, 0);
        }
        g_game_pid = -1;
    }

    app->game_running = false;
    app->game_paused = false;
    app->game_want_resume = false;
    app->active_game_title[0] = '\0';
    app->home_anim = 0.0f;
    app->home_closing = false;

    restore_shell_window();
    cafe_ipc_close_title();
    cafe_ipc_switch_fg(2);
    sys_refresh_status(app);
    app->screen = SCREEN_GRID;
    {
        FILE *lf = fopen("/tmp/cafeos-dolphin.log", "r");
        if (lf) {
            char lines[25][256];
            int total = 0;
            char buf[256];
            while (fgets(buf, sizeof(buf), lf)) {
                size_t l = strlen(buf);
                while (l > 0 && (buf[l - 1] == '\n' || buf[l - 1] == '\r')) buf[--l] = '\0';
                if (l > 0) {
                    snprintf(lines[total % 25], sizeof(lines[0]), "%s", buf);
                    total++;
                }
            }
            fclose(lf);
            int start = (total > 25) ? (total - 25) : 0;
            for (int i = start; i < total; i++) {
                fprintf(stderr, "CAFEOS_DOLPHIN_LOG: %s\n", lines[i % 25]);
            }
        }
    }
    fprintf(stderr, "CAFEOS_GAME_STOPPED\n");
    fflush(stderr);
}

void sys_game_reset(AppState *app) {
    char mode[16], target[512], title[128];
    snprintf(mode, sizeof(mode), "%s", app->active_game_mode[0] ? app->active_game_mode : "game");
    snprintf(target, sizeof(target), "%s", app->active_game_target);
    snprintf(title, sizeof(title), "%s", app->active_game_title[0] ? app->active_game_title : "CafeOS Title");
    sys_game_stop(app);
    if (target[0]) {
        start_dolphin_process(app, mode, target, title);
    }
}

void sys_game_poll(AppState *app) {
    if (!app->game_running || app->game_paused) return;

    if (g_game_pid > 0) {
        int st = 0;
        pid_t r = waitpid(g_game_pid, &st, WNOHANG);
        if (r == g_game_pid || r < 0) {
            int rc = -1;
            if (r == g_game_pid) {
                if (WIFEXITED(st)) rc = WEXITSTATUS(st);
                else if (WIFSIGNALED(st)) rc = 128 + WTERMSIG(st);
            }
            bool was_nand = (strcmp(app->active_game_mode, "nand") == 0);
            x11_close();
            g_game_pid = -1;
            app->game_running = false;
            app->game_paused = false;
            app->game_want_resume = false;
            app->active_game_title[0] = '\0';

            restore_shell_window();
            cafe_ipc_close_title();
            cafe_ipc_switch_fg(2);
            sys_refresh_status(app);

            if (rc != 0 && rc != 143 && rc != 137) {
                char err_line[220];
                read_dolphin_log_tail(err_line, sizeof(err_line));
                char body[256];
                snprintf(body, sizeof(body),
                         was_nand ? "Dolphin NAND session exited with status %d.\n%s"
                                  : "Dolphin exited with status %d.\n%s",
                         rc, err_line[0] ? err_line : "Check /tmp/cafeos-dolphin.log for details.");
                audio_play_sfx(SFX_ERROR);
                state_show_error(app, was_nand ? "160-0104" : "150-3040",
                                 was_nand ? "NAND Execution Error" : "Title Execution Error", body);
            } else {
                app->screen = SCREEN_GRID;
            }
            return;
        }
    }

    bool pad_home = false;
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            app->should_quit = true;
        } else if (ev.type == SDL_CONTROLLERDEVICEADDED && g_pad_ref && !*g_pad_ref) {
            if (SDL_IsGameController(ev.cdevice.which)) {
                *g_pad_ref = SDL_GameControllerOpen(ev.cdevice.which);
            }
        } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED && g_pad_ref && *g_pad_ref) {
            SDL_Joystick *joy = SDL_GameControllerGetJoystick(*g_pad_ref);
            if (!joy || SDL_JoystickInstanceID(joy) == ev.cdevice.which) {
                SDL_GameControllerClose(*g_pad_ref);
                *g_pad_ref = NULL;
                int nj = SDL_NumJoysticks();
                for (int i = 0; i < nj; i++) {
                    if (SDL_IsGameController(i)) {
                        *g_pad_ref = SDL_GameControllerOpen(i);
                        break;
                    }
                }
            }
        } else if (ev.type == SDL_CONTROLLERBUTTONDOWN &&
                   ev.cbutton.button == SDL_CONTROLLER_BUTTON_GUIDE) {
            pad_home = true;
        }
    }
    if (pad_home) {
        fprintf(stderr, "CAFEOS_GAME_HOME_TRIGGERED (PS Guide)\n");
        fflush(stderr);
        sys_game_pause(app);
        return;
    }

    uint32_t now = SDL_GetTicks();
    if (!g_x11_dpy && (now - g_last_x11_try) >= 200) {
        g_last_x11_try = now;
        x11_arm_grab(true);
    }

    if (g_x11_dpy) {
        struct pollfd pfd = { .fd = ConnectionNumber(g_x11_dpy), .events = POLLIN, .revents = 0 };
        int pr = (XPending(g_x11_dpy) > 0) ? 1 : poll(&pfd, 1, 20);
        if (pr > 0) {
            bool trigger = false;
            while (XPending(g_x11_dpy) > 0) {
                XEvent xev;
                XNextEvent(g_x11_dpy, &xev);
                if (xev.type == KeyPress ||
                    (xev.type == ButtonPress && xev.xbutton.button == Button2)) {
                    trigger = true;
                }
            }
            if (trigger) {
                fprintf(stderr, "CAFEOS_GAME_HOME_TRIGGERED\n");
                fflush(stderr);
                sys_game_pause(app);
            }
        }
    } else {
        SDL_Delay(20);
    }
}

void sys_launch_game(AppState *app, const GameEntry *game) {
    const char *dolphin = find_dolphin_bin();
    if (!dolphin && access(DOLPHIN_LAUNCHER, X_OK) != 0) {
        audio_play_sfx(SFX_ERROR);
        state_show_error(app, "150-3031", "nn_cmpt / vWii Runtime Unavailable",
                         "Dolphin core (dolphin-emu) is not installed in this OS image.");
        return;
    }

    char msg[220];
    snprintf(msg, sizeof(msg), "Launched title (PFID 15): %s", game->title);
    state_add_message(app, msg);

    if (!start_dolphin_process(app, "game", game->path, game->title)) {
        audio_play_sfx(SFX_ERROR);
        state_show_error(app, "150-3040", "Title Execution Error",
                         "Failed to fork Dolphin child process.");
    }
}

void sys_launch_nand(AppState *app) {
    const char *dolphin = find_dolphin_bin();
    if (!dolphin && access(DOLPHIN_LAUNCHER, X_OK) != 0) {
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
    if (!start_dolphin_process(app, "nand", app->nand_path, "User NAND System Menu")) {
        audio_play_sfx(SFX_ERROR);
        state_show_error(app, "160-0104", "NAND Execution Error",
                         "Failed to fork Dolphin NAND child process.");
    }
}

void sys_power_action(const char *action) {
    if (access(SYSCTL_BIN, X_OK) != 0) return;
    pid_t pid = fork();
    if (pid == 0) {
        execl(SYSCTL_BIN, "cafeos-sysctl.sh", action, (char *)NULL);
        _exit(1);
    }
}
