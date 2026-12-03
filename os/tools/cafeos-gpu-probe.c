#include <dirent.h>
#include <drm/drm.h>
#include <drm/virtgpu_drm.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int check_sysfs_virtio_virgl(int *has_virtio_gpu_drv, int *virgl_feature_bit) {
    *has_virtio_gpu_drv = 0;
    *virgl_feature_bit = -1;

    DIR *dir = opendir("/sys/bus/virtio/drivers/virtio_gpu");
    if (!dir)
        return 0;

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (strncmp(ent->d_name, "virtio", 6) != 0)
            continue;
        *has_virtio_gpu_drv = 1;
        char path[512];
        snprintf(path, sizeof(path), "/sys/bus/virtio/drivers/virtio_gpu/%s/features", ent->d_name);
        FILE *fp = fopen(path, "r");
        if (fp) {
            char buf[256] = {0};
            if (fgets(buf, sizeof(buf), fp)) {
                /* Bit 0 is VIRTIO_GPU_F_VIRGL ('1' when VirGL 3D is negotiated) */
                if (buf[0] == '1')
                    *virgl_feature_bit = 1;
                else if (buf[0] == '0')
                    *virgl_feature_bit = 0;
            }
            fclose(fp);
        }
        break;
    }
    closedir(dir);
    return *has_virtio_gpu_drv;
}

static int probe_drm_device(const char *path, char *driver_out, size_t driver_sz,
                            int *is_virtio_out, uint64_t *param3d_out, int *ioctl_rc_out) {
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0)
        return -1;

    char name[64] = {0};
    char date[32] = {0};
    char desc[128] = {0};
    struct drm_version ver;
    memset(&ver, 0, sizeof(ver));
    ver.name_len = sizeof(name) - 1;
    ver.name = name;
    ver.date_len = sizeof(date) - 1;
    ver.date = date;
    ver.desc_len = sizeof(desc) - 1;
    ver.desc = desc;

    if (ioctl(fd, DRM_IOCTL_VERSION, &ver) == 0 && name[0] != '\0') {
        snprintf(driver_out, driver_sz, "%s", name);
    }

    int is_virtio = (strcmp(driver_out, "virtio_gpu") == 0);
    *is_virtio_out = is_virtio;

    if (is_virtio) {
        uint64_t val = 0;
        struct drm_virtgpu_getparam gp;
        memset(&gp, 0, sizeof(gp));
        gp.param = VIRTGPU_PARAM_3D_FEATURES;
        gp.value = (uint64_t)(uintptr_t)&val;
        int rc = ioctl(fd, DRM_IOCTL_VIRTGPU_GETPARAM, &gp);
        *ioctl_rc_out = (rc == 0) ? 0 : errno;
        *param3d_out = (rc == 0) ? val : 0;
    }

    close(fd);
    return 0;
}

int main(int argc, char **argv) {
    int verbose = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--verbose") == 0 || strcmp(argv[i], "-v") == 0)
            verbose = 1;
    }

    const char *candidates[] = {"/dev/dri/renderD128", "/dev/dri/card0", "/dev/dri/card1"};
    char driver[64] = "unknown";
    int opened = 0;
    int is_virtio = 0;
    uint64_t param3d = 0;
    int ioctl_rc = -1;
    const char *used_dev = "none";

    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        char drv[64] = "unknown";
        int v = 0, rc = -1;
        uint64_t p3d = 0;
        if (probe_drm_device(candidates[i], drv, sizeof(drv), &v, &p3d, &rc) == 0) {
            opened = 1;
            used_dev = candidates[i];
            snprintf(driver, sizeof(driver), "%s", drv);
            is_virtio = v;
            param3d = p3d;
            ioctl_rc = rc;
            if (is_virtio || strncmp(candidates[i], "/dev/dri/renderD", 16) == 0)
                break;
        }
    }

    int sysfs_drv = 0;
    int sysfs_virgl = -1;
    check_sysfs_virtio_virgl(&sysfs_drv, &sysfs_virgl);

    const char *mode = "native";
    int exit_code = 2;

    if (is_virtio || (!opened && sysfs_drv)) {
        if (param3d > 0 || sysfs_virgl == 1) {
            mode = "virgl3d";
            exit_code = 0;
        } else {
            mode = "virtio2d";
            exit_code = 1;
        }
    } else if (!opened && sysfs_drv == 0) {
        mode = "virtio2d";
        exit_code = 1;
    }

    if (verbose) {
        fprintf(stderr,
                "mode=%s dev=%s driver=%s is_virtio=%d param_3d=%llu ioctl_err=%d sysfs_drv=%d sysfs_virgl=%d\n",
                mode, used_dev, driver, is_virtio,
                (unsigned long long)param3d, ioctl_rc, sysfs_drv, sysfs_virgl);
    }

    puts(mode);
    return exit_code;
}
