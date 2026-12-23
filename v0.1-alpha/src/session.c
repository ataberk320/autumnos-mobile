extern int AutumnUser_Initialize(void);
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <unistd.h>
#include <gif_lib.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <pthread.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/mman.h>
#include "../include/HAL/AutixSurf.h"

#if defined(__riscv)
#define AUTUMN_QPA_PLATFORM "autixcard"
#else
#define AUTUMN_QPA_PLATFORM "offscreen"
#define QT_OFFSCREEN_CFG "/tmp/qt-offscreen.json"
#endif
#include "../include/libfbdev.h"
#include "../include/item_ui/AutumnImage.h"
#include "../include/SymbolTable/table.h"
#include "../include/libatmchtn.h"
#include "../include/item_ui/button.h"
#include "../include/item_ui/timer.h"
#include "../include/sigf.h"

#define STRACE_PATH "/usr/bin/strace"
#define STRACE_LOG "/var/log/sysui-strace.log"

bool is_alsa;
bool is_ui = false;


FbDev screen;
GifFileType *load;
ChatTunnel *tunn = NULL;
ChatTunnel *pwrconn = NULL;
ChatTunnel *pwrresp = NULL;
pid_t action_pid = -1;
int mouse_x = 100;
int mouse_y = 100;
int mouse_btn1 = 0;

extern SYM_TAB *symb;
extern void *inputd_main(void *arg);

pthread_mutex_t mouse_mutex = PTHREAD_MUTEX_INITIALIZER;

static void _read_StraceOutput(char *out, size_t out_size)
{
    if (!out || out_size == 0)
        return;

    out[0] = '\0';

    FILE *fp = fopen(STRACE_LOG, "r");
    if (!fp) {
        snprintf(out, out_size, "Strace log unavailable: %s",
                 strerror(errno));
        return;
    }

    enum { MAX_LINES = 20, LINE_SIZE = 768 };

    char lines[MAX_LINES][LINE_SIZE] = {{0}};
    char line[LINE_SIZE];

    int count = 0;

    while (fgets(line, sizeof(line), fp)) {
        bool important = false;

        /* Signal ve process termination */
        if (strstr(line, "SIGSEGV") ||
            strstr(line, "SIGBUS") ||
            strstr(line, "SIGABRT") ||
            strstr(line, "SIGILL") ||
            strstr(line, "SIGFPE") ||
            strstr(line, "+++ killed by") ||
            strstr(line, "+++ exited with")) {
            important = true;
        }

        /* Memory ve mapping */
        if (strstr(line, "mmap(") ||
            strstr(line, "munmap(") ||
            strstr(line, "mprotect(") ||
            strstr(line, "MAP_FAILED") ||
            strstr(line, "SEGV_MAPERR")) {
            important = true;
        }

        /* Failed system calls */
        if (strstr(line, " = -1 ")) {
            if (strstr(line, "ENOENT") ||
                strstr(line, "EACCES") ||
                strstr(line, "EPERM") ||
                strstr(line, "EFAULT") ||
                strstr(line, "ENOMEM") ||
                strstr(line, "EIO") ||
                strstr(line, "ENODEV") ||
                strstr(line, "ENOSYS") ||
                strstr(line, "ETIMEDOUT") ||
                strstr(line, "EINVAL")) {
                important = true;
            }
        }

        /* Qt, QML ve DRM diagnostics */
        if (strstr(line, "write(2,") ||
            strstr(line, "AutixCard") ||
            strstr(line, "QtQuick") ||
            strstr(line, "QQml") ||
            strstr(line, "QML") ||
            strstr(line, "DRM_IOCTL") ||
            strstr(line, "libQt6")) {
            important = true;
        }

        if (!important)
            continue;

        snprintf(lines[count % MAX_LINES],
                 LINE_SIZE, "%s", line);
        count++;
    }

    fclose(fp);

    int shown = count < MAX_LINES ? count : MAX_LINES;
    size_t used = 0;

    for (int i = 0; i < shown; i++) {
        int index = (count - shown + i) % MAX_LINES;
        size_t len = strlen(lines[index]);

        if (used + len + 1 >= out_size)
            break;

        memcpy(out + used, lines[index], len);
        used += len;
        out[used] = '\0';
    }

    if (!out[0])
        snprintf(out, out_size,
                 "No important trace events found.");

    if (count > shown && used + 40 < out_size) {
        snprintf(out + used, out_size - used,
                 "\n[Additional important events omitted: %d]",
                 count - shown);
    }
}

void _setup_Dir(void) {
    const char *dirs[] = {
        "/asys",
        "/asys/ctrl",
        "/asys/ctrl/recovery",
        "/var/log",
        "/var/cache",
        "/var/cache/fontconfig"
    };

    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
        if (mkdir(dirs[i], 0775) < 0 && errno != EEXIST)
            perror(dirs[i]);
    }

    int recovery_fd = open(
        "/asys/ctrl/recovery/stat",
        O_WRONLY | O_CREAT | O_EXCL,
        0644
    );

    if (recovery_fd >= 0) {
        write(recovery_fd, "0\n", 2);
        close(recovery_fd);
    } else if (errno != EEXIST) {
        perror("Session: recovery stat");
    }
}

void _userspace_StartSrv(void) {
    pthread_t tid;
    int ret = pthread_create(&tid, NULL, inputd_main, NULL);

    if(ret != 0) {
        fprintf(stderr, "input-daemon: %s\n", strerror(ret));
        return;
    }

    pthread_detach(tid);
}

void _process_Events(void) {
    if(!tunn)
        return;

    char m_buffer[64] = {0};
    int ret = AutumnAPI_Tunnel_ReceiveFromFriend(tunn, m_buffer);

    if(ret > 0 && strncmp(m_buffer, "TOUCH_EVENT", 11) == 0) {
        pthread_mutex_lock(&mouse_mutex);

        sscanf(m_buffer, "TOUCH_EVENT X:%d Y:%d T:%d",
               &mouse_x, &mouse_y, &mouse_btn1);

        if(mouse_x < 0) mouse_x = 0;
        if(mouse_y < 0) mouse_y = 0;

        if(screen.w > 0 && mouse_x >= screen.w)
            mouse_x = screen.w - 1;

        if(screen.h > 0 && mouse_y >= screen.h)
            mouse_y = screen.h - 1;

        pthread_mutex_unlock(&mouse_mutex);
    }
}


static void _read_CrashReport(
    char *signal_info, size_t signal_size,
    char *fault_info, size_t fault_size,
    char *epc_info, size_t epc_size,
    char *module_info, size_t module_size,
    int status)
{
    snprintf(signal_info, signal_size, "Unknown");
    snprintf(fault_info, fault_size, "Unknown");
    snprintf(epc_info, epc_size, "Unknown");
    snprintf(module_info, module_size, "Unknown");

    FILE *fp = fopen("/tmp/sysui-crash.txt", "r");
    if (!fp)
        return;

    char line[1024];
    unsigned long long pc = 0;
    bool have_pc = false;
    bool in_maps = false;

    while (fgets(line, sizeof(line), fp)) {
        if (strncmp(line, "Signal: ", 8) == 0) {
            line[strcspn(line, "\r\n")] = '\0';
            snprintf(signal_info, signal_size, "%s", line + 8);
        }
        else if (strncmp(line, "Fault address: ", 15) == 0) {
            unsigned long long address;
            if (sscanf(line + 15, "%llx", &address) == 1)
                snprintf(fault_info, fault_size, "0x%llx", address);
        }
        else if (strncmp(line, "EPC: ", 5) == 0) {
            if (sscanf(line + 5, "%llx", &pc) == 1) {
                have_pc = true;
                snprintf(epc_info, epc_size, "0x%llx", pc);
            }
        }
        else if (strstr(line, "===== MEMORY MAPS =====")) {
            in_maps = true;
        }
        else if (in_maps && strstr(line, "===== END =====")) {
            break;
        }
        else if (in_maps && have_pc) {
            unsigned long long start, end, map_offset, inode;
            char perms[8], device[32], path[512] = {0};

            int fields = sscanf(line,
                "%llx-%llx %7s %llx %31s %llu %511[^\n]",
                &start, &end, perms, &map_offset,
                device, &inode, path);

            if (fields >= 6 && pc >= start && pc < end && fields == 7) {
                char *name = strrchr(path, '/');
                name = name ? name + 1 : path;

                unsigned long long offset = pc - start + map_offset;

                snprintf(module_info, module_size,
                         "%s + 0x%llx", name, offset);
                break;
            }
        }
    }

    fclose(fp);

    if (strcmp(signal_info, "Unknown") == 0 && WIFSIGNALED(status)) {
        int sig = WTERMSIG(status);
        const char *name = strsignal(sig);
        snprintf(signal_info, signal_size, "%s (%d)",
                 name ? name : "Unknown", sig);
    }
}

void _show_Error(const char *message, const char *detail, int status) {
    (void)message;

    if(!symb || !symb->gfx || !symb->gfx->InitFb ||
       !symb->gfx->RefreshScreen || !symb->uiw ||
       !symb->uiw->MessageBox) {
        fprintf(stderr, "Graphics API unavailable.\n");
        return;
    }

const char *drmcard = getenv("AUTIXCARD_DEVICE");
    const char *connector = getenv("AUTIXCARD_CONNECTOR");

    if(!drmcard || !connector) {
        fprintf(stderr, "DRM configuration unavailable.\n");
        return;
    }

    if(symb->gfx->InitFb(&screen, drmcard, connector) != 0) {
        perror("Fallback InitFb");
        return;
    }

    FT_Library library;
    FT_Face face;

    if(FT_Init_FreeType(&library) != 0) {
        fprintf(stderr, "FreeType initialization failed.\n");
        return;
    }

    if(FT_New_Face(library,
                   "/usr/share/fonts/truetype/autumnos/DroidSans.ttf",
                   0, &face) != 0) {
        fprintf(stderr, "UI font unavailable.\n");
        FT_Done_FreeType(library);
        return;
    }

    Window error_window = {
        .w = 480,
        .h = 320,
        .r = 16,
        .bg_color = 0xFF1B4D3E,
        .border_color = 0xFF808080,
        .alpha = 255,
        .step = 0,
        .btn_count = 1,
        .anim = NULL
    };

    snprintf(error_window.title, sizeof(error_window.title), "SystemUI");

    char signal_info[128];
    char fault_info[64];
    char epc_info[64];
    char module_info[512];
    char core_info[32] = "Unknown";

    _read_CrashReport(
        signal_info, sizeof(signal_info),
        fault_info, sizeof(fault_info),
        epc_info, sizeof(epc_info),
        module_info, sizeof(module_info),
        status);


    snprintf(error_window.message, sizeof(error_window.message),
        "%s%sSignal: %.120s\nCore: %.20s\nEPC: %.60s\n"
        "Fault: %.60s\nModule: %.500s",
        (detail && detail[0]) ? detail : "",
        (detail && detail[0]) ? "\n" : "",
        signal_info, core_info, epc_info,
        fault_info, module_info);

    error_window.labels[0] = "OK";
    error_window.labels[1] = NULL;
    error_window.labels[2] = NULL;

    symb->uiw->MessageBox(&screen, &error_window, face, 0);
    symb->gfx->RefreshScreen(&screen);

    while(1)
        sleep(1);
}

pid_t _start_SysUI(int *exec_error) {
    int pipefd[2];
    *exec_error = 0;

    if(pipe(pipefd) < 0) {
        *exec_error = errno;
        return -1;
    }

    if(fcntl(pipefd[1], F_SETFD, FD_CLOEXEC) < 0) {
        *exec_error = errno;
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }

    unlink(STRACE_LOG);

    pid_t pid = fork();

    if(pid < 0) {
        *exec_error = errno;
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }

    if(pid == 0) {
        close(pipefd[0]);

        setenv("HOME", "/home/autumnuser0", 1);
        setenv("XDG_CACHE_HOME", "/home/autumnuser0/.cache", 1);
        setenv("QML_DISABLE_DISK_CACHE", "1", 1);

#if !defined(__riscv)
        const char *qpa_arg = (access(QT_OFFSCREEN_CFG, R_OK) == 0)
            ? "offscreen:configfile=" QT_OFFSCREEN_CFG
            : AUTUMN_QPA_PLATFORM;
#else
        const char *qpa_arg = AUTUMN_QPA_PLATFORM;
#endif

        execl(STRACE_PATH, "strace",
              "-D",
              "-f", "-tt", "-T", "-s", "256",
              "-o", STRACE_LOG,
              "/usr/bin/sysui",
              "-platform", qpa_arg,
              "-plugin", "EvdevMouse",
              "-plugin", "EvdevKeyboard",
              (char *)NULL);

        int err = errno;
        write(pipefd[1], &err, sizeof(err));
        _exit(127);
    }

    close(pipefd[1]);

    int child_error = 0;
    ssize_t n;

    do {
        n = read(pipefd[0], &child_error, sizeof(child_error));
    } while(n < 0 && errno == EINTR);

    close(pipefd[0]);

    if(n > 0) {
        *exec_error = child_error;
        waitpid(pid, NULL, 0);
        return -1;
    }

    if(n < 0) {
        *exec_error = errno;
        waitpid(pid, NULL, 0);
        return -1;
    }

    return pid;
}

int main(int argc, char *argv[]) {
    if(argc != 5) {
        fprintf(stderr,
                "Usage: %s <DRM_device> <connector> <network_interface> <sound_device>\n",
                argv[0]);
        return 1;
    }

    const char *drmcard = argv[1];
    const char *connector = argv[2];
    setenv("AUTIXCARD_DEVICE", drmcard, 1);
    setenv("AUTIXCARD_CONNECTOR", connector, 1);
    const char *netiface = argv[3];
    const char *sndev = argv[4];

    (void)netiface;

    if(access(drmcard, R_OK | W_OK) != 0) {
        perror("DRM device");
        return 1;
    }

    if(access("/usr/bin/sysui", X_OK) != 0) {
        perror("sysui");
        return 1;
    }

    if(access(STRACE_PATH, X_OK) != 0) {
        perror("strace");
        return 1;
    }

    set_sig();

    if(sndev && strncmp(sndev, "/dev/snd/", 9) == 0 &&
       access(sndev, F_OK) == 0)
        is_alsa = true;
    else
        is_alsa = false;
    setenv("LD_LIBRARY_PATH",
       "/usr/lib:/usr/lib64:/lib:/lib64:/usr/lib/api:/usr/lib/hal", 1);

setenv("QT_QPA_PLATFORM_PLUGIN_PATH",
       "/usr/lib/qt6/plugins/platforms", 1);

setenv("QT_PLUGIN_PATH",
       "/usr/lib/qt6/plugins", 1);

setenv("QT_QPA_PLATFORM", AUTUMN_QPA_PLATFORM, 1);

setenv("QT_DEBUG_PLUGINS", "1", 1);
setenv("QT_LOGGING_RULES", "qt.qpa.*=true", 1);

unsetenv("MESA_LOADER_DRIVER_OVERRIDE");
unsetenv("GALLIUM_DRIVER");

setenv("LIBGL_ALWAYS_SOFTWARE", "1", 1);

unsetenv("QSG_RHI_BACKEND");
unsetenv("QT_QUICK_BACKEND");

setenv("QML_IMPORT_PATH", "/usr/lib/qt6/qml", 1);
setenv("QML2_IMPORT_PATH", "/usr/lib/qt6/qml", 1);

setenv("FONTCONFIG_PATH", "/etc/fonts", 1);
setenv("XDG_DATA_DIRS", "/usr/share", 1);
    _setup_Dir();
    if (AutumnUser_Initialize() < 0) {
        perror("Session: user initialization failed");
        return 1;
    }

    ldinit();

    if(!symb || !symb->gfx || !symb->gfx->InitFb ||
       !symb->gfx->Clear || !symb->gfx->Text ||
       !symb->gfx->RefreshScreen) {
        fprintf(stderr, "Graphics API unavailable.\n");
        return 1;
    }

    shm_unlink(AUTIXSURF_SHM);

    pid_t surf_pid = fork();

    if (surf_pid == 0) {
        execl("/usr/bin/asurfd", "asurfd", drmcard, connector, (char *)NULL);
        perror("asurfd exec failed");
        _exit(127);
    }

    bool surf_ready = false;
    int screen_w = 0;
    int screen_h = 0;

    for (int i = 0; i < 5000; i++) {
        int child_stat;
        pid_t child = waitpid(surf_pid, &child_stat, WNOHANG);

        if (child == surf_pid) {
            surf_pid = -1;
            fprintf(stderr, "asurfd exited unexpectedly.\n");
            return 1;
        }

        int shm_fd = shm_open(AUTIXSURF_SHM, O_RDWR, 0600);

        if (shm_fd >= 0) {
            struct stat st;

            if (fstat(shm_fd, &st) == 0 && st.st_size == sizeof(AS_IPC_Control)) {
                AS_IPC_Control *ipc = mmap(NULL, sizeof(AS_IPC_Control),
                                           PROT_READ, MAP_SHARED, shm_fd, 0);
                if (ipc != MAP_FAILED) {
                    int w = __atomic_load_n(&ipc->screen_width, __ATOMIC_ACQUIRE);
                    int h = __atomic_load_n(&ipc->screen_height, __ATOMIC_ACQUIRE);
                    munmap(ipc, sizeof(AS_IPC_Control));
                    if (w > 0 && h > 0) {
                        screen_w = w;
                        screen_h = h;
                        close(shm_fd);
                        usleep(10000);
                        surf_ready = true;
                        break;
                    }
                }
            }

            close(shm_fd);
        }
        usleep(10000);
    }

    if (surf_ready && screen_w > 0 && screen_h > 0) {
        char dim_buf[16];
        snprintf(dim_buf, sizeof(dim_buf), "%d", screen_w);
        setenv("AUTUMN_SCREEN_W", dim_buf, 1);
        snprintf(dim_buf, sizeof(dim_buf), "%d", screen_h);
        setenv("AUTUMN_SCREEN_H", dim_buf, 1);

#if !defined(__riscv)
        FILE *cfg = fopen(QT_OFFSCREEN_CFG, "w");
        if (cfg) {
            fprintf(cfg,
                    "{\n"
                    "  \"synchronousWindowSystemEvents\": false,\n"
                    "  \"windowFrameMargins\": false,\n"
                    "  \"screens\": [\n"
                    "    {\n"
                    "      \"name\": \"AutixScreen\",\n"
                    "      \"x\": 0,\n"
                    "      \"y\": 0,\n"
                    "      \"width\": %d,\n"
                    "      \"height\": %d,\n"
                    "      \"logicalDpi\": 96,\n"
                    "      \"logicalBaseDpi\": 96,\n"
                    "      \"dpr\": 1.0\n"
                    "    }\n"
                    "  ]\n"
                    "}\n",
                    screen_w, screen_h);
            fclose(cfg);
        }
#endif
    }

    if (!surf_ready) {
        fprintf(stderr, "asurfd did not become ready in time.\n");
        if (surf_pid > 0) {
            kill(surf_pid, SIGTERM);
            waitpid(surf_pid, NULL, 0);
        }
        shm_unlink(AUTIXSURF_SHM);
        return 1;
    }   

    if (surf_pid < 0) {
        perror("AutixSurf fork");
        return 1;
    }

    if(symb->img && symb->img->LdGif)
        load = symb->img->LdGif("/usr/share/loading.gif");

    if(!load)
        fprintf(stderr, "Loading animation unavailable.\n");

    tunn = AutumnAPI_Tunnel_Create("mouse_pipe");

    pwrconn = AutumnAPI_Tunnel_Create("action_req");
    pwrresp = AutumnAPI_Tunnel_Create("action_resp");

    if (pwrconn && pwrresp) {
        action_pid = fork();
        if (action_pid == 0) {
            execl("/usr/bin/actionmgrd", "actionmgrd", (char *)NULL);
            perror("actionmgrd exec");
            _exit(127);
        } else if (action_pid < 0) {
            perror("actionmgrd fork");
        }
    } else {
        fprintf(stderr, "actionmgrd: ChatTunnel creation failed.\n");
    }
    
    if(tunn)
        _userspace_StartSrv();
    else
        fprintf(stderr, "inputd: ChatTunnel creation failed.\n");

    fprintf(stderr, "AutumnOS: Starting System UI with strace...\n");

    int exec_error = 0;
    pid_t ui_pid = _start_SysUI(&exec_error);

    if(ui_pid < 0) {
        char detail[256];

        snprintf(detail, sizeof(detail),
                 "strace exec error %d: %s",
                 exec_error, strerror(exec_error));

        return 1;
    }

    is_ui = true;



    fprintf(stderr,
            "AutumnOS: System UI started under strace. PID=%d\n",
            ui_pid);
    fprintf(stderr, "AutumnOS: Trace log: %s\n", STRACE_LOG);

    int status = 0;

    while(1) {
        pid_t result = waitpid(ui_pid, &status, WNOHANG);

        if(result == ui_pid)
            break;

        if(result < 0 && errno != EINTR) {
            perror("waitpid");
            break;
        }

        usleep(1000);
    }

    is_ui = false;

    if (action_pid > 0) {
        kill(action_pid, SIGTERM);
        waitpid(action_pid, NULL, 0);
        action_pid = -1;
    }

    if (surf_pid > 0) {
        kill(surf_pid, SIGTERM);
        waitpid(surf_pid, NULL, 0);
        surf_pid = -1;
    }

    shm_unlink(AUTIXSURF_SHM);

    char detail[256];

    if(WIFEXITED(status)) {
        snprintf(detail, sizeof(detail),
                 "System UI exit code: %d",
                 WEXITSTATUS(status));
    } else if(WIFSIGNALED(status)) {
        int signal_number = WTERMSIG(status);
        const char *signal_name = strsignal(signal_number);
        snprintf(detail, sizeof(detail),
                 "System UI killed by %s (%d)",
                 signal_name ? signal_name : "UNKNOWN",
                 signal_number);

    } else {
        snprintf(detail, sizeof(detail),
                 "System UI stopped unexpectedly");
    }

    fprintf(stderr,
            "AutumnOS: System UI terminated - %s\n",
            detail);


    return 0;
}
