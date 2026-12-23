#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <pwd.h>
#include <grp.h>
#include <shadow.h>

#define AUTUMN_USER "autumnuser0"
#define AUTUMN_UID 1000
#define AUTUMN_GID 1000

#define USER_PATH "/home/autumnuser0"
#define SHELL "/bin/mksh"

static int AutumnUser_Append(const char *path, const char *record, mode_t mode)
{
    int fd = open(path, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, mode);
    if (fd < 0) {
        perror("userlog: append open");
        return -1;
    }

    size_t len = strlen(record);
    size_t written = 0;

    while (written < len) {
        ssize_t n = write(fd, record + written, len - written);

        if (n < 0) {
            if (errno == EINTR)
                continue;

            perror("userlog: append write");
            close(fd);
            return -1;
        }

        if (n == 0) {
            close(fd);
            errno = EIO;
            return -1;
        }

        written += (size_t)n;
    }

    if (fsync(fd) < 0) {
        perror("userlog: append fsync");
        close(fd);
        return -1;
    }

    close(fd);
    return 0;
}

static int AutumnUser_MakeDir(const char *path, mode_t mode,
                              uid_t uid, gid_t gid)
{
    if (mkdir(path, mode) < 0 && errno != EEXIST) {
        perror(path);
        return -1;
    }

    struct stat st;

    if (stat(path, &st) < 0 || !S_ISDIR(st.st_mode)) {
        fprintf(stderr, "userlog: invalid directory: %s\n", path);
        return -1;
    }

    if (chown(path, uid, gid) < 0) {
        perror("userlog: chown");
        return -1;
    }

    if (chmod(path, mode) < 0) {
        perror("userlog: chmod");
        return -1;
    }

    return 0;
}

static int AutumnUser_PrepareDir(uid_t uid, gid_t gid)
{
    if (AutumnUser_MakeDir("/home", 0755, 0, 0) < 0)
        return -1;

    if (AutumnUser_MakeDir(USER_PATH, 0750, uid, gid) < 0)
        return -1;

    if (AutumnUser_MakeDir(USER_PATH "/audio", 0755, uid, gid) < 0)
        return -1;

    if (AutumnUser_MakeDir(USER_PATH "/.cache", 0775, uid, gid) < 0)
        return -1;

    if (AutumnUser_MakeDir(USER_PATH "/.cache/sysui", 0775, uid, gid) < 0)
        return -1;

    if (AutumnUser_MakeDir(USER_PATH "/.cache/sysui/qmlcache", 0775, uid, gid) < 0)
        return -1;

    return 0;
}

int AutumnUser_Create(const char *username, uid_t uid, gid_t gid,
                      const char *home, const char *shell)
{
    if (!username || !home || !shell ||
        username[0] == '\0' ||
        strchr(username, ':') || strchr(username, '\n') ||
        strchr(home, ':') || strchr(shell, ':')) {
        errno = EINVAL;
        return -1;
    }

    if (geteuid() != 0) {
        errno = EPERM;
        return -1;
    }

    if (lckpwdf() != 0) {
        perror("userlog: lckpwdf");
        return -1;
    }

    int result = -1;

    struct passwd *pw_name = getpwnam(username);
    struct passwd *pw_uid = getpwuid(uid);
    struct group *gr_name = getgrnam(username);
    struct group *gr_gid = getgrgid(gid);
    struct spwd *sp = getspnam(username);

    if ((pw_name && (pw_name->pw_uid != uid ||
                     pw_name->pw_gid != gid ||
                     strcmp(pw_name->pw_dir, home) != 0 ||
                     strcmp(pw_name->pw_shell, shell) != 0)) ||
        (pw_uid && strcmp(pw_uid->pw_name, username) != 0) ||
        (gr_name && gr_name->gr_gid != gid) ||
        (gr_gid && strcmp(gr_gid->gr_name, username) != 0)) {
        fprintf(stderr, "userlog: account ID conflict\n");
        goto done;
    }

    char group_record[256];
    char shadow_record[256];
    char passwd_record[512];

    snprintf(group_record, sizeof(group_record),
             "%s:x:%u:\n", username, (unsigned)gid);

    snprintf(shadow_record, sizeof(shadow_record),
             "%s:!:::::::\n", username);

    snprintf(passwd_record, sizeof(passwd_record),
             "%s:x:%u:%u:AutumnOS User:%s:%s\n",
             username, (unsigned)uid, (unsigned)gid, home, shell);

    mode_t old_umask = umask(077);
    int append_result = 0;

    if (!gr_name &&
        AutumnUser_Append("/etc/group", group_record, 0644) < 0)
        append_result = -1;

    if (append_result == 0 && !sp &&
        AutumnUser_Append("/etc/shadow", shadow_record, 0600) < 0)
        append_result = -1;

    if (append_result == 0 && !pw_name &&
        AutumnUser_Append("/etc/passwd", passwd_record, 0644) < 0)
        append_result = -1;

    umask(old_umask);

    if (append_result < 0)
        goto done;

    if (AutumnUser_PrepareDir(uid, gid) < 0)
        goto done;

    result = 0;

done:
    ulckpwdf();
    return result;
}

int AutumnUser_Initialize(void)
{
    return AutumnUser_Create(
        AUTUMN_USER,
        AUTUMN_UID,
        AUTUMN_GID,
        USER_PATH,
        SHELL
    );
}
