#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#define PAD_MAGIC 0x43415044U
#define BTN_SOUTH_M (1U << 0)
#define BTN_EAST_M  (1U << 1)
#define BTN_WEST_M  (1U << 2)
#define BTN_NORTH_M (1U << 3)
#define BTN_L1_M    (1U << 4)
#define BTN_R1_M    (1U << 5)
#define BTN_L3_M    (1U << 6)
#define BTN_R3_M    (1U << 7)
#define BTN_SHARE_M (1U << 8)
#define BTN_OPTS_M  (1U << 9)
#define BTN_HOME_M  (1U << 10)
#define BTN_UP_M    (1U << 11)
#define BTN_DOWN_M  (1U << 12)
#define BTN_LEFT_M  (1U << 13)
#define BTN_RIGHT_M (1U << 14)
#define FLAG_CONN_M (1U << 15)

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t seq;
    uint32_t buttons;
    int16_t lx;
    int16_t ly;
    int16_t rx;
    int16_t ry;
    uint8_t l2;
    uint8_t r2;
    uint16_t pad;
} PadPacket;

static volatile sig_atomic_t g_stop = 0;

static void handle_sig(int sig) {
    (void)sig;
    g_stop = 1;
}

static void setup_abs(int fd, int code, int minv, int maxv, int fuzz, int flat) {
    struct uinput_abs_setup abs;
    memset(&abs, 0, sizeof(abs));
    abs.code = (uint16_t)code;
    abs.absinfo.minimum = minv;
    abs.absinfo.maximum = maxv;
    abs.absinfo.fuzz = fuzz;
    abs.absinfo.flat = flat;
    ioctl(fd, UI_ABS_SETUP, &abs);
}

static void emit_ev(int fd, uint16_t type, uint16_t code, int32_t val) {
    struct input_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = type;
    ev.code = code;
    ev.value = val;
    if (write(fd, &ev, sizeof(ev)) < 0) {
        /* ignore transient write errors */
    }
}

static int create_uinput_pad(void) {
    int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        perror("cafeos-pad-bridge: open(/dev/uinput)");
        return -1;
    }

    ioctl(fd, UI_SET_EVBIT, EV_KEY);
    ioctl(fd, UI_SET_EVBIT, EV_ABS);

    static const int keys[] = {
        BTN_SOUTH, BTN_EAST, BTN_WEST, BTN_NORTH,
        BTN_TL, BTN_TR, BTN_TL2, BTN_TR2,
        BTN_SELECT, BTN_START, BTN_MODE,
        BTN_THUMBL, BTN_THUMBR
    };
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        ioctl(fd, UI_SET_KEYBIT, keys[i]);
    }

    static const int abs_codes[] = {
        ABS_X, ABS_Y, ABS_RX, ABS_RY, ABS_Z, ABS_RZ, ABS_HAT0X, ABS_HAT0Y
    };
    for (size_t i = 0; i < sizeof(abs_codes) / sizeof(abs_codes[0]); i++) {
        ioctl(fd, UI_SET_ABSBIT, abs_codes[i]);
    }

    setup_abs(fd, ABS_X, -32767, 32767, 16, 128);
    setup_abs(fd, ABS_Y, -32767, 32767, 16, 128);
    setup_abs(fd, ABS_RX, -32767, 32767, 16, 128);
    setup_abs(fd, ABS_RY, -32767, 32767, 16, 128);
    setup_abs(fd, ABS_Z, 0, 255, 0, 0);
    setup_abs(fd, ABS_RZ, 0, 255, 0, 0);
    setup_abs(fd, ABS_HAT0X, -1, 1, 0, 0);
    setup_abs(fd, ABS_HAT0Y, -1, 1, 0, 0);

    struct uinput_setup usetup;
    memset(&usetup, 0, sizeof(usetup));
    usetup.id.bustype = BUS_VIRTUAL;
    usetup.id.vendor = 0x1209;
    usetup.id.product = 0xCAFE;
    usetup.id.version = 0x0100;
    snprintf(usetup.name, UINPUT_MAX_NAME_SIZE, "CafeOS DualShock 4 Controller");

    if (ioctl(fd, UI_DEV_SETUP, &usetup) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
        perror("cafeos-pad-bridge: UI_DEV_CREATE");
        close(fd);
        return -1;
    }
    fprintf(stderr, "CAFEOS_PAD_BRIDGE uinput_created=CafeOS DualShock 4 Controller\n");
    return fd;
}

static void destroy_uinput_pad(int *fd) {
    if (*fd >= 0) {
        ioctl(*fd, UI_DEV_DESTROY);
        close(*fd);
        *fd = -1;
        fprintf(stderr, "CAFEOS_PAD_BRIDGE uinput_destroyed\n");
    }
}

static int connect_host(const char *host, int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        close(fd);
        return -1;
    }

    int rc = connect(fd, (struct sockaddr *)&addr, sizeof(addr));
    if (rc < 0 && errno != EINPROGRESS) {
        close(fd);
        return -1;
    }
    if (rc < 0) {
        struct pollfd pfd = {.fd = fd, .events = POLLOUT};
        if (poll(&pfd, 1, 1500) <= 0) {
            close(fd);
            return -1;
        }
        int err = 0;
        socklen_t len = sizeof(err);
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) < 0 || err != 0) {
            close(fd);
            return -1;
        }
    }

    fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);
    int nodelay = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));
    return fd;
}

static void apply_packet(int ufd, const PadPacket *p, PadPacket *prev, int has_prev) {
    struct { uint32_t mask; uint16_t code; } map[] = {
        {BTN_SOUTH_M, BTN_SOUTH},
        {BTN_EAST_M,  BTN_EAST},
        {BTN_WEST_M,  BTN_WEST},
        {BTN_NORTH_M, BTN_NORTH},
        {BTN_L1_M,    BTN_TL},
        {BTN_R1_M,    BTN_TR},
        {BTN_L3_M,    BTN_THUMBL},
        {BTN_R3_M,    BTN_THUMBR},
        {BTN_SHARE_M, BTN_SELECT},
        {BTN_OPTS_M,  BTN_START},
        {BTN_HOME_M,  BTN_MODE},
    };

    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        int now_v = (p->buttons & map[i].mask) ? 1 : 0;
        int old_v = has_prev ? ((prev->buttons & map[i].mask) ? 1 : 0) : -1;
        if (now_v != old_v) {
            emit_ev(ufd, EV_KEY, map[i].code, now_v);
        }
    }

    int l2_btn = p->l2 > 64 ? 1 : 0;
    int old_l2_btn = has_prev ? (prev->l2 > 64 ? 1 : 0) : -1;
    if (l2_btn != old_l2_btn) emit_ev(ufd, EV_KEY, BTN_TL2, l2_btn);

    int r2_btn = p->r2 > 64 ? 1 : 0;
    int old_r2_btn = has_prev ? (prev->r2 > 64 ? 1 : 0) : -1;
    if (r2_btn != old_r2_btn) emit_ev(ufd, EV_KEY, BTN_TR2, r2_btn);

    int hx = ((p->buttons & BTN_RIGHT_M) ? 1 : 0) - ((p->buttons & BTN_LEFT_M) ? 1 : 0);
    int hy = ((p->buttons & BTN_DOWN_M) ? 1 : 0) - ((p->buttons & BTN_UP_M) ? 1 : 0);
    int old_hx = has_prev ? (((prev->buttons & BTN_RIGHT_M) ? 1 : 0) - ((prev->buttons & BTN_LEFT_M) ? 1 : 0)) : 99;
    int old_hy = has_prev ? (((prev->buttons & BTN_DOWN_M) ? 1 : 0) - ((prev->buttons & BTN_UP_M) ? 1 : 0)) : 99;

    if (!has_prev || p->lx != prev->lx) emit_ev(ufd, EV_ABS, ABS_X, p->lx);
    if (!has_prev || p->ly != prev->ly) emit_ev(ufd, EV_ABS, ABS_Y, p->ly);
    if (!has_prev || p->rx != prev->rx) emit_ev(ufd, EV_ABS, ABS_RX, p->rx);
    if (!has_prev || p->ry != prev->ry) emit_ev(ufd, EV_ABS, ABS_RY, p->ry);
    if (!has_prev || p->l2 != prev->l2) emit_ev(ufd, EV_ABS, ABS_Z, p->l2);
    if (!has_prev || p->r2 != prev->r2) emit_ev(ufd, EV_ABS, ABS_RZ, p->r2);
    if (hx != old_hx) emit_ev(ufd, EV_ABS, ABS_HAT0X, hx);
    if (hy != old_hy) emit_ev(ufd, EV_ABS, ABS_HAT0Y, hy);

    emit_ev(ufd, EV_SYN, SYN_REPORT, 0);
    *prev = *p;
}

int main(void) {
    signal(SIGINT, handle_sig);
    signal(SIGTERM, handle_sig);
    signal(SIGPIPE, SIG_IGN);

    const char *host = getenv("CAFEOS_PAD_HOST");
    if (!host || !host[0]) host = "10.0.2.2";
    const char *port_s = getenv("CAFEOS_PAD_PORT");
    int port = (port_s && atoi(port_s) > 0) ? atoi(port_s) : 4446;

    int ufd = -1;
    while (!g_stop) {
        int sfd = connect_host(host, port);
        if (sfd < 0) {
            destroy_uinput_pad(&ufd);
            sleep(1);
            continue;
        }
        fprintf(stderr, "CAFEOS_PAD_BRIDGE connected_host=%s:%d\n", host, port);

        uint8_t buf[sizeof(PadPacket)];
        size_t fill = 0;
        PadPacket prev;
        int has_prev = 0;
        memset(&prev, 0, sizeof(prev));

        while (!g_stop) {
            struct pollfd pfd = {.fd = sfd, .events = POLLIN};
            int pr = poll(&pfd, 1, 500);
            if (pr < 0) {
                if (errno == EINTR) continue;
                break;
            }
            if (pr == 0) continue;

            ssize_t n = recv(sfd, buf + fill, sizeof(buf) - fill, 0);
            if (n <= 0) break;
            fill += (size_t)n;
            if (fill < sizeof(PadPacket)) continue;
            fill = 0;

            PadPacket pkt;
            memcpy(&pkt, buf, sizeof(pkt));
            if (pkt.magic != PAD_MAGIC) break;

            if (pkt.buttons & FLAG_CONN_M) {
                if (ufd < 0) {
                    ufd = create_uinput_pad();
                    has_prev = 0;
                }
                if (ufd >= 0) {
                    apply_packet(ufd, &pkt, &prev, has_prev);
                    has_prev = 1;
                }
            } else {
                destroy_uinput_pad(&ufd);
                has_prev = 0;
            }
        }

        close(sfd);
        destroy_uinput_pad(&ufd);
        if (!g_stop) sleep(1);
    }

    destroy_uinput_pad(&ufd);
    return 0;
}
