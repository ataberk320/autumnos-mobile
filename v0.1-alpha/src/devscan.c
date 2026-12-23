#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/mount.h>

static int chk_drm_connector(const char *drm_device, char *buf, size_t max_l) {
    if (!drm_device || !buf || max_l == 0)
        return 0;

    buf[0] = '\0';

    const char *card_name = strrchr(drm_device, '/');

    if (!card_name)
        return 0;

    card_name++;

    size_t card_len = strlen(card_name);

    DIR *dir = opendir("/sys/class/drm");

    if (!dir)
        return 0;

    struct dirent *entry;

    while ((entry = readdir(dir)) != NULL) {

        if (strncmp(entry->d_name, card_name, card_len) != 0 ||
            entry->d_name[card_len] != '-')
            continue;

        const char *connector =
            entry->d_name + card_len + 1;

        char status_path[512];

        snprintf(
            status_path,
            sizeof(status_path),
            "/sys/class/drm/%s/status",
            entry->d_name
        );

        FILE *status_file = fopen(status_path, "r");

        if (!status_file)
            continue;

        char status[32] = {0};

        int connected =
            fgets(status, sizeof(status), status_file) != NULL &&
            strncmp(status, "connected", 9) == 0;

        fclose(status_file);

        if (!connected)
            continue;

        int n = snprintf(buf, max_l, "%s", connector);

        if (n < 0 || (size_t)n >= max_l) {
            buf[0] = '\0';
            closedir(dir);
            return 0;
        }

        closedir(dir);
        return 1;
    }

    closedir(dir);
    return 0;
}


int chkdrm(char *buf,size_t max_l,char *connector_buf,size_t connector_max_l, int *gpu_available) {
    if (gpu_available)
        *gpu_available = 0;

    if (!buf || max_l == 0 ||
        !connector_buf || connector_max_l == 0)
        return 0;

    buf[0] = '\0';
    connector_buf[0] = '\0';

    DIR *dir = opendir("/dev/dri");

    if (!dir)
        return 0;

    struct dirent *entry;

    while ((entry = readdir(dir)) != NULL) {

        if (strncmp(entry->d_name, "card", 4) != 0)
            continue;

        const char *p = entry->d_name + 4;

        if (*p == '\0')
            continue;

        int valid = 1;

        for (; *p; p++) {
            if (*p < '0' || *p > '9') {
                valid = 0;
                break;
            }
        }

        if (!valid)
            continue;

        char drm_device[64];

        int n = snprintf(
            drm_device,
            sizeof(drm_device),
            "/dev/dri/%s",
            entry->d_name
        );

        if (n < 0 || (size_t)n >= sizeof(drm_device))
            continue;

        if (access(drm_device, R_OK | W_OK) != 0)
            continue;

        if (gpu_available)
            *gpu_available = 1;

        if (!chk_drm_connector(
                drm_device,
                connector_buf,
                connector_max_l
            ))
            continue;

        n = snprintf(buf, max_l, "%s", drm_device);

        if (n < 0 || (size_t)n >= max_l) {
            buf[0] = '\0';
            connector_buf[0] = '\0';
            continue;
        }

        closedir(dir);
        return 1;
    }

    closedir(dir);
    return 0;
}



int chk_ethint(char *buf, size_t max_l)
{
    if (!buf || max_l == 0)
        return 0;

    DIR *dir = opendir("/sys/class/net");

    if (!dir)
        return 0;

    struct dirent *entry;
    int found = 0;

    while ((entry = readdir(dir)) != NULL) {

        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0 ||
            strcmp(entry->d_name, "lo") == 0)
            continue;

        int n = snprintf(buf, max_l, "%s", entry->d_name);

        if (n >= 0 && (size_t)n < max_l)
            found = 1;

        break;
    }

    closedir(dir);
    return found;
}

int chk_sndev(char *buf, size_t max_l)
{
    if (!buf || max_l == 0)
        return 0;

    struct stat st;

    if (stat("/dev/dsp", &st) == 0) {
        snprintf(buf, max_l, "/dev/dsp");
        return 1;
    }

    DIR *dir = opendir("/dev/snd");

    if (!dir)
        return 0;

    struct dirent *entry;
    int found = 0;

    while ((entry = readdir(dir)) != NULL) {

        if (strncmp(entry->d_name, "pcm", 3) != 0)
            continue;

        int n = snprintf(
            buf,
            max_l,
            "/dev/snd/%s",
            entry->d_name
        );

        if (n >= 0 && (size_t)n < max_l)
            found = 1;

        break;
    }

    closedir(dir);
    return found;
}

int chk_autumn_storage(void)
{
    char device[512];

    if (!realpath("/dev/disk/by-label/AUTUMN", device)) {
        perror("AUTUMN: device lookup");
        return 0;
    }

    if (mkdir("/asys", 0755) < 0 && errno != EEXIST) {
        perror("AUTUMN: mkdir");
        return 0;
    }

    const char *types[] = {"vfat", "exfat", "ntfs3", "ntfs", "ext4", "ext3", "ext2"};

    for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++) {
        if (mount(device, "/asys", types[i], 0, "rw") == 0) {
            printf("AUTUMN: mounted %s as /asys (%s).\n", device, types[i]);
            if (mkdir("/asys/ctrl", 0755) < 0 && errno != EEXIST) return 0;
            if (mkdir("/asys/ctrl/recovery", 0755) < 0 && errno != EEXIST) return 0;
            int fd = open("/asys/ctrl/recovery/stat", O_WRONLY | O_CREAT | O_EXCL, 0644);
            if (fd >= 0) { write(fd, "0\n", 2); close(fd); }
            else if (errno != EEXIST) { perror("AUTUMN: stat"); return 0; }
            return 1;
        }
    }

    perror("AUTUMN: mount failed");
    return 0;
}
