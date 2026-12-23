
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>
#include <sys/mount.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <signal.h>
#include <setjmp.h>
#include <linux/fb.h>
#include <dirent.h>
#include "../include/HAL/io.h"
#include "../include/sigf.h"
#include "../include/devscan.h"

void sys_mnt(void)
{
    if (mount("proc", "/proc", "proc", 0, NULL) < 0 &&
        errno != EBUSY)
        perror("init: Couldn't mount proc");

    if (mount("sysfs", "/sys", "sysfs", 0, NULL) < 0 &&
        errno != EBUSY)
        perror("init: Couldn't mount sysfs");

    if (mount("devtmpfs", "/dev", "devtmpfs", 0, NULL) < 0 &&
        errno != EBUSY) {
        perror("init: devtmpfs");
    } else {
        printf("init: devtmpfs mounted successfully!\n");
    }

    if (mount("tmpfs", "/tmp", "tmpfs", 0, NULL) < 0 &&
        errno != EBUSY) {
        perror("init: Couldn't mount tmpfs");
    } else {
        printf("init: tmpfs mounted successfully!\n");
    }

    mkdir("/dev/shm", 0755);

    if (mount("tmpfs", "/dev/shm", "tmpfs", 0, NULL) < 0 &&
        errno != EBUSY) {
        perror("init: Couldn't mount /dev/shm");
    } else {
        printf("init: '/dev/shm' mounted successfully!\n");
    }

    mkdir("/dev/pts", 0755);
    if (mount("devpts", "/dev/pts", "devpts", 0, "gid=5,mode=620") < 0 &&
        errno != EBUSY)
        perror("init: Couldn't mount /dev/pts");

    mkdir("/sys/kernel/config", 0755);
    if (mount("configfs", "/sys/kernel/config", "configfs", 0, NULL) < 0 &&
        errno != EBUSY)
        perror("init: Couldn't mount /sys/kernel/config");

    if (mount(NULL, "/", NULL, MS_REMOUNT | MS_RELATIME, NULL) < 0) {
        perror("init: root remount rw");

    }
}



static void session_supervisor(const char *netint,const char *sndev) {
    int waiting_logged = 0;
    int attempts = 0;
    const int max_attempts = 5;

    while (attempts < max_attempts) {

        char drm_targ[64] = {0};
        char connector_targ[128] = {0};

        if (!chkdrm(
                drm_targ,
                sizeof(drm_targ),
                connector_targ,
                sizeof(connector_targ),
                NULL
            )) {

            if (!waiting_logged) {
                printf("init: no connected HDMI connector; waiting.\n");
                waiting_logged = 1;
            }

            sleep(2);
            continue;
        }

        waiting_logged = 0;

        unlink("/tmp/sysui-strace.log");
        unlink("/tmp/sysui-crash.txt");

        attempts++;

        printf(
            "init: starting session (%d/%d) on %s (%s).\n",
            attempts,
            max_attempts,
            drm_targ,
            connector_targ
        );

        pid_t session_pid = fork();

        if (session_pid < 0) {
            perror("init: fork session");
            sleep(2);
            continue;
        }

        if (session_pid == 0) {

            setsid();

            int con = open("/dev/console", O_RDWR);

            if (con >= 0) {
                dup2(con, STDIN_FILENO);
                dup2(con, STDOUT_FILENO);
                dup2(con, STDERR_FILENO);

                if (con > STDERR_FILENO)
                    close(con);
            }

            execl(
                "/usr/bin/session",
                "session",
                drm_targ,
                connector_targ,
                netint,
                sndev,
                (char *)NULL
            );

            perror("init: session exec");
            _exit(127);
        }

        int status = 0;
        pid_t waited;

        do {
            waited = waitpid(session_pid, &status, 0);
        } while (waited < 0 && errno == EINTR);

        if (waited < 0) {
            perror("init: waitpid session");
        }
        else if (WIFEXITED(status)) {
            printf(
                "init: session exited with status %d.\n",
                WEXITSTATUS(status)
            );
        }
        else if (WIFSIGNALED(status)) {
            printf(
                "init: session terminated by signal %d.\n",
                WTERMSIG(status)
            );
        }

        if (attempts < max_attempts)
            sleep(2);
    }

    printf(
        "init: session failed %d times; returning to mksh.\n",
        max_attempts
    );

    unlink("/tmp/sysui-strace.log");
    unlink("/tmp/sysui-crash.txt");
}


int main(void)
{
    sys_mnt();


    set_sig();

    pid_t rec_pid = fork();

    if (rec_pid < 0) {
        perror("init: Recovery verification fork");
        while (1)
            pause();
    }

    if (rec_pid == 0) {
        execl("/usr/bin/RecVerify", "RecVerify", (char *)NULL);
        perror("init: RecVerify exec");
        _exit(127);
    }

    int rec_stat;
    pid_t rec_wait;

    do {
        rec_wait = waitpid(rec_pid, &rec_stat, 0);
    } while (rec_wait < 0 && errno == EINTR);

    if (rec_wait < 0 || !WIFEXITED(rec_stat) || WEXITSTATUS(rec_stat) != 0) {
        printf("init: Recovery verification failed; halting.\n");
        while (1)
            pause();
    }


    if (access("/boot/rsod-Image", F_OK) == 0) {
        system(
            "kexec -l /boot/rsod-Image "
            "--command-line=\"root=/dev/mmcblk0p2 console=ttyS0,115200\""
        );
    }

    char netint_targ[32] = {0};
    char snd_targ[64] = {0};

    if (!chk_ethint(netint_targ, sizeof(netint_targ))) {
        snprintf(netint_targ, sizeof(netint_targ), "eth0");
    }

    if (!chk_sndev(snd_targ, sizeof(snd_targ))) {
        snprintf(
            snd_targ,
            sizeof(snd_targ),
            "/dev/snd/pcmC0D0p"
        );
    }

    char drm_probe[64] = {0};
    char connector_probe[128] = {0};
    int gpu_available = 0;

    chkdrm(
        drm_probe,
        sizeof(drm_probe),
        connector_probe,
        sizeof(connector_probe),
        &gpu_available
    );

    if (gpu_available) {
        session_supervisor(netint_targ, snd_targ);
    } else {
        printf("init: no DRM GPU found; starting mksh only.\n");
    }

    int tty = open("/dev/console", O_RDWR);

    pid_t shell_pid = fork();

    if (shell_pid == 0) {

        setsid();

        if (tty >= 0) {
            ioctl(tty, TIOCSCTTY, 1);

            dup2(tty, STDIN_FILENO);
            dup2(tty, STDOUT_FILENO);
            dup2(tty, STDERR_FILENO);

            if (tty > STDERR_FILENO)
                close(tty);
        }

        execl("/bin/mksh", "Terminal", (char *)NULL);

        perror("init: mksh");
        _exit(1);
    }

    if (tty >= 0)
        close(tty);

    while (1) {

        int status;
        pid_t wpid = wait(&status);

        if (wpid < 0) {
            if (errno == EINTR)
                continue;

            perror("init: wait");
            continue;
        }

        if (WIFSIGNALED(status)) {
            printf(
                "Process %d crashed with signal %d\n",
                wpid,
                WTERMSIG(status)
            );
        }
    }

    return 0;
}
