#define _GNU_SOURCE
#include <signal.h>
#include <setjmp.h>
#include <stdint.h>
#include <stddef.h>
#include <fcntl.h>
#include <unistd.h>
#include <ucontext.h>
#include <string.h>
#include "../include/sigf.h"

sigjmp_buf jump_buffer;

static int crash_fd = -1;
static int maps_fd = -1;
static char maps_buffer[65536];

const char *get_sig_name(int sig, char *buffer)
{
    const char *name;

    switch (sig) {
        case SIGSEGV: name = "SEGMENTATION FAULT"; break;
        case SIGFPE:  name = "MATH ERROR"; break;
        case SIGILL:  name = "ILLEGAL INSTRUCTION"; break;
        case SIGBUS:  name = "BUS ERROR"; break;
        case SIGABRT: name = "ABORTED"; break;
        default:      name = "UNKNOWN SIGNAL"; break;
    }

    int i = 0;
    while (name[i]) {
        buffer[i] = name[i];
        i++;
    }

    buffer[i++] = ' ';
    buffer[i++] = '(';

    if (sig >= 10) {
        buffer[i++] = sig / 10 + '0';
        buffer[i++] = sig % 10 + '0';
    } else {
        buffer[i++] = sig + '0';
    }

    buffer[i++] = ')';
    buffer[i] = '\0';

    return buffer;
}

static void report_write(const char *data, size_t size)
{
    while (size) {
        ssize_t n = write(crash_fd, data, size);
        if (n <= 0)
            return;
        data += n;
        size -= (size_t)n;
    }
}

static void report_hex(const char *label, uintptr_t value)
{
    static const char digits[] = "0123456789abcdef";
    char buffer[16];
    int i;

    report_write(label, strlen(label));

    for (i = 15; i >= 0; i--) {
        buffer[i] = digits[value & 15];
        value >>= 4;
    }

    report_write("0x", 2);
    report_write(buffer, sizeof(buffer));
    report_write("\n", 1);
}

static void crash_handler(int sig, siginfo_t *si, void *context)
{
    char name[128];
    uintptr_t pc = 0;
    ssize_t n;

    get_sig_name(sig, name);

    report_write("Signal: ", 8);
    report_write(name, strlen(name));
    report_write("\n", 1);

    report_hex("Fault address: ", (uintptr_t)si->si_addr);

    if (context) {
        ucontext_t *uc = (ucontext_t *)context;
        #if defined(__x86_64__)
        pc = (uintptr_t)uc->uc_mcontext.gregs[REG_RIP];
#elif defined(__riscv)
        pc = (uintptr_t)uc->uc_mcontext.__gregs[REG_PC];
#else
        pc = 0;
#endif
    }

    report_hex("EPC: ", pc);

    report_write("Signal code: ", 13);

    {
        char code[16];
        int i = 0;
        unsigned int value = (unsigned int)si->si_code;

        if (si->si_code < 0) {
            report_write("-", 1);
            value = (unsigned int)(-si->si_code);
        }

        do {
            code[i++] = '0' + value % 10;
            value /= 10;
        } while (value && i < (int)sizeof(code));

        while (i > 0)
            report_write(&code[--i], 1);
    }

    report_write("\n\n===== MEMORY MAPS =====\n", 25);

    if (maps_fd >= 0 && lseek(maps_fd, 0, SEEK_SET) >= 0) {
        while ((n = read(maps_fd, maps_buffer, sizeof(maps_buffer))) > 0)
            report_write(maps_buffer, (size_t)n);
    }

    report_write("\n===== END =====\n", 17);
}

void atmsig_handle(int sig, siginfo_t *si, void *unused)
{
    (void)si;
    (void)unused;

    char buffer[128];
    get_sig_name(sig, buffer);

    const char *prefix = "Critical error handled: ";
    write(STDERR_FILENO, prefix, 24);
    write(STDERR_FILENO, buffer, strlen(buffer));
    write(STDERR_FILENO, "\n", 1);

    sync();
    _exit(128 + sig);
}

int set_sig(void)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = atmsig_handle;
    sa.sa_flags = SA_SIGINFO;

    sigemptyset(&sa.sa_mask);

    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGABRT, &sa, NULL);

    return 0;
}

int set_sig_report(void)
{
    struct sigaction sa;

    crash_fd = open("/tmp/sysui-crash.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    maps_fd = open("/proc/self/maps", O_RDONLY);

    if (crash_fd < 0)
        return -1;

    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = crash_handler;
    sa.sa_flags = SA_SIGINFO | SA_RESETHAND;

    sigemptyset(&sa.sa_mask);

    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGABRT, &sa, NULL);

    return 0;
}
