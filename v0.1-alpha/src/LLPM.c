#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include "../include/SymbolTable/table.h"
#include "../include/HAL/AutixSurf.h"
#include "../include/libfbdev.h"
#include "../include/item_ui/window.h"
#include "../include/LLPM.h"

extern SYM_TAB *symb;
extern void ldinit(void);

#define LLPM_FONT "/usr/share/fonts/truetype/autumnos/DroidSans.ttf"
#define LLPM_POLL_US 10000

static ChatTunnel *tunnel;

static int screen_w;
static int screen_h;

static int layer_id = -1;
static int layer_memfd = -1;

static uint32_t *pixels;

static FT_Library ft_library;
static FT_Face ft_face;

static FbDev screen;

static char btn_lbl[MAX_BTN][BTN_SIZE];

static int _LLPM_Init(void) {
	ldinit();
	
	if (!symb || !symb->tun || !symb->asf || !symb->uiw)
		return -1;

	if (!symb->tun->Create || !symb->tun->Receive || !symb->asf->SpawnLayer || !symb->uiw->MessageBox)
        	return -1;

	int fd = -1;
	AS_IPC_Control *control = MAP_FAILED;

	while (fd < 0) {
		fd = shm_open(AUTIXSURF_SHM, O_RDONLY, 0);
		if (fd < 0)
			usleep(LLPM_POLL_US);
	}

	control = mmap (NULL, sizeof(AS_IPC_Control), PROT_READ, MAP_SHARED, fd, 0);

	close(fd);

	if (control == MAP_FAILED)
		return -1;

	while (control->screen_width <= 0 || control->screen_height <= 0)
		usleep(LLPM_POLL_US);

	screen_w = control->screen_width;
	screen_h = control->screen_height;

	munmap(control, sizeof(AS_IPC_Control));

	layer_id = symb->asf->SpawnLayer(&layer_memfd, &pixels, 0, 0, screen_w, screen_h, INT_MAX - 1, PRIORITY);

	if (layer_id < 0 || !pixels)
		return -1;

	memset(pixels, 0, (size_t)screen_w * screen_h * sizeof(uint32_t));
	
	screen = (FbDev) {
		.fd = -1,
        	.bk_bf = pixels,
        	.fb_ptr = NULL,
        	.w = screen_w,
        	.h = screen_h,
        	.stride = screen_w * sizeof(uint32_t),
        	.r_off = 16,
        	.g_off = 8,
        	.b_off = 0,
        	.hal_ctx = NULL
    	};

	if (FT_Init_FreeType(&ft_library)) return -1;

	if (FT_New_Face(ft_library, LLPM_FONT, 0, &ft_face)) {
        	FT_Done_FreeType(ft_library);
        	return -1;
    	}

	tunnel = symb->tun->Create("llpm");

    	if (!tunnel)
        return -1;

    	return 0;
}


static void _LLPM_ShowError(const char *title,const char *message,int status, const char *buttons[], int button_count) {
    if (!pixels || !ft_face || !symb ||
        !symb->uiw || !symb->uiw->MessageBox)
        return;

    if (button_count < 1)
        button_count = 1;

    if (button_count > MAX_BTN)
        button_count = MAX_BTN;

    memset(pixels,0,(size_t)screen_w * screen_h * sizeof(uint32_t));

    Window window = {0};

    window.w = screen_w - 32;

    if (window.w > 480)
        window.w = 480;

    window.h = 320;

    if (window.h > screen_h - 32)
        window.h = screen_h - 32;

    window.x = (screen_w - window.w) / 2;
    window.y = (screen_h - window.h) / 2;

    window.r = 16;
    window.bg_color = 0xFF1B4D3E;
    window.border_color = 0xFF808080;
    window.alpha = 255;
    window.step = 0;

    snprintf(
        window.title,
        sizeof(window.title),
        "%s",
        title ? title : "SystemUI"
    );

    snprintf(
        window.message,
        sizeof(window.message),
        "%s",
        message ? message : "Unknown error."
    );

    window.btn_count = button_count;

    for (int i = 0; i < button_count; i++) {
        snprintf(
            btn_lbl[i],
            BTN_SIZE,
            "%s",
            buttons && buttons[i] ? buttons[i] : "OK"
        );

        window.labels[i] = btn_lbl[i];
    }

    symb->uiw->MessageBox(&screen,&window,ft_face,0);

    (void)status;
}

static void _LLPM_ProcessMsg(char *msg) {
	if (!msg) return;

	if (strncmp(msg, "ERROR|", 6) == 0) {
		int status = ERR_INF;

		sscanf(msg + 6, "%d", &status);
		const char *buttons[] = { "OK" };

		_LLPM_ShowError("SystemUI", "An error occurred.", status, buttons, 1);
	}
}

int main(void)
{
    if (_LLPM_Init() != 0)
        return EXIT_FAILURE;

    char msg[64];

    while (1) {
        memset(msg, 0, sizeof(msg));

        if (symb->tun->Receive(tunnel, msg)) {
            msg[sizeof(msg) - 1] = '\0';
            _LLPM_ProcessMsg(msg);
        }

        usleep(LLPM_POLL_US);
    }

    return EXIT_SUCCESS;
}
