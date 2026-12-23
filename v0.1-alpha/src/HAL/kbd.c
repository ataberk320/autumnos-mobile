#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <linux/input.h>
#include <libevdev/libevdev.h>

#include "../../include/SymbolTable/table.h"
#include "../../include/HAL/kbd.h"

struct AutumnKbDev {
	int fd;
	struct libevdev *dev;
};

static AutumnKbDev *hal_kbdopen(void) {
	char path[64];
	for (int i = 0; i < 64; i++) {
		snprintf(path, sizeof(path), "/dev/input/event%d", i);

		int fd = open(path, O_RDONLY | O_NONBLOCK);
		if (fd < 0) continue;

		struct libevdev *dev = NULL;

		if (libevdev_new_from_fd(fd, &dev) < 0) {
			close(fd);
			continue;
		}

		if (!libevdev_has_event_type(dev, EV_KEY) || (!libevdev_has_event_code(dev, EV_KEY, KEY_A) && !libevdev_has_event_code(dev, EV_KEY, KEY_ENTER))) {
            		libevdev_free(dev);
            		close(fd);
            		continue;
        	}

		AutumnKbDev *kbd = calloc(1, sizeof(*kbd));
		if (!kbd) {
			libevdev_free(dev);
			close(fd);
			return NULL;
		}

		kbd->fd = fd;
		kbd->dev = dev;

		return kbd;

	}
	return NULL;
}

static ATKBD_Key hal_kbdmap(unsigned int code)
{
    switch (code) {
        case KEY_A: return ATKBD_A;
        case KEY_B: return ATKBD_B;
        case KEY_C: return ATKBD_C;
        case KEY_D: return ATKBD_D;
        case KEY_E: return ATKBD_E;
        case KEY_F: return ATKBD_F;
        case KEY_G: return ATKBD_G;
        case KEY_H: return ATKBD_H;
        case KEY_I: return ATKBD_I;
        case KEY_J: return ATKBD_J;
        case KEY_K: return ATKBD_K;
        case KEY_L: return ATKBD_L;
        case KEY_M: return ATKBD_M;
        case KEY_N: return ATKBD_N;
        case KEY_O: return ATKBD_O;
        case KEY_P: return ATKBD_P;
        case KEY_Q: return ATKBD_Q;
        case KEY_R: return ATKBD_R;
        case KEY_S: return ATKBD_S;
        case KEY_T: return ATKBD_T;
        case KEY_U: return ATKBD_U;
        case KEY_V: return ATKBD_V;
        case KEY_W: return ATKBD_W;
        case KEY_X: return ATKBD_X;
        case KEY_Y: return ATKBD_Y;
        case KEY_Z: return ATKBD_Z;

        case KEY_0: return ATKBD_0;
        case KEY_1: return ATKBD_1;
        case KEY_2: return ATKBD_2;
        case KEY_3: return ATKBD_3;
        case KEY_4: return ATKBD_4;
        case KEY_5: return ATKBD_5;
        case KEY_6: return ATKBD_6;
        case KEY_7: return ATKBD_7;
        case KEY_8: return ATKBD_8;
        case KEY_9: return ATKBD_9;

        case KEY_F1: return ATKBD_F1;
        case KEY_F2: return ATKBD_F2;
        case KEY_F3: return ATKBD_F3;
        case KEY_F4: return ATKBD_F4;
        case KEY_F5: return ATKBD_F5;
        case KEY_F6: return ATKBD_F6;
        case KEY_F7: return ATKBD_F7;
        case KEY_F8: return ATKBD_F8;
        case KEY_F9: return ATKBD_F9;
        case KEY_F10: return ATKBD_F10;
        case KEY_F11: return ATKBD_F11;
        case KEY_F12: return ATKBD_F12;
        case KEY_F13: return ATKBD_F13;
        case KEY_F14: return ATKBD_F14;
        case KEY_F15: return ATKBD_F15;
        case KEY_F16: return ATKBD_F16;
        case KEY_F17: return ATKBD_F17;
        case KEY_F18: return ATKBD_F18;
        case KEY_F19: return ATKBD_F19;
        case KEY_F20: return ATKBD_F20;
        case KEY_F21: return ATKBD_F21;
        case KEY_F22: return ATKBD_F22;
        case KEY_F23: return ATKBD_F23;
        case KEY_F24: return ATKBD_F24;

        case KEY_ENTER: return ATKBD_ENTER;
        case KEY_SPACE: return ATKBD_SPACE;
        case KEY_ESC: return ATKBD_ESCAPE;
        case KEY_BACKSPACE: return ATKBD_BACKSPACE;
        case KEY_TAB: return ATKBD_TAB;
        case KEY_CAPSLOCK: return ATKBD_CAPSLOCK;

        case KEY_LEFTSHIFT: return ATKBD_LSHIFT;
        case KEY_RIGHTSHIFT: return ATKBD_RSHIFT;
        case KEY_LEFTCTRL: return ATKBD_LCTRL;
        case KEY_RIGHTCTRL: return ATKBD_RCTRL;
        case KEY_LEFTALT: return ATKBD_LALT;
        case KEY_RIGHTALT: return ATKBD_RALT;
        case KEY_LEFTMETA: return ATKBD_LMETA;
        case KEY_RIGHTMETA: return ATKBD_RMETA;

        case KEY_UP: return ATKBD_UP;
        case KEY_DOWN: return ATKBD_DOWN;
        case KEY_LEFT: return ATKBD_LEFT;
        case KEY_RIGHT: return ATKBD_RIGHT;
        case KEY_HOME: return ATKBD_HOME;
        case KEY_END: return ATKBD_END;
        case KEY_PAGEUP: return ATKBD_PAGEUP;
        case KEY_PAGEDOWN: return ATKBD_PAGEDOWN;
        case KEY_INSERT: return ATKBD_INSERT;
        case KEY_DELETE: return ATKBD_DELETE;

        case KEY_MINUS: return ATKBD_MINUS;
        case KEY_EQUAL: return ATKBD_EQUAL;
        case KEY_LEFTBRACE: return ATKBD_LEFTBRACE;
        case KEY_RIGHTBRACE: return ATKBD_RIGHTBRACE;
        case KEY_BACKSLASH: return ATKBD_BACKSLASH;
        case KEY_SEMICOLON: return ATKBD_SEMICOLON;
        case KEY_APOSTROPHE: return ATKBD_APOSTROPHE;
        case KEY_GRAVE: return ATKBD_GRAVE;
        case KEY_COMMA: return ATKBD_COMMA;
        case KEY_DOT: return ATKBD_DOT;
        case KEY_SLASH: return ATKBD_SLASH;

        case KEY_NUMLOCK: return ATKBD_NUMLOCK;
        case KEY_KP0: return ATKBD_KP0;
        case KEY_KP1: return ATKBD_KP1;
        case KEY_KP2: return ATKBD_KP2;
        case KEY_KP3: return ATKBD_KP3;
        case KEY_KP4: return ATKBD_KP4;
        case KEY_KP5: return ATKBD_KP5;
        case KEY_KP6: return ATKBD_KP6;
        case KEY_KP7: return ATKBD_KP7;
        case KEY_KP8: return ATKBD_KP8;
        case KEY_KP9: return ATKBD_KP9;
        case KEY_KPDOT: return ATKBD_KPDOT;
        case KEY_KPENTER: return ATKBD_KPENTER;
        case KEY_KPPLUS: return ATKBD_KPPLUS;
        case KEY_KPMINUS: return ATKBD_KPMINUS;
        case KEY_KPASTERISK: return ATKBD_KPASTERISK;
        case KEY_KPSLASH: return ATKBD_KPSLASH;

        case KEY_SYSRQ: return ATKBD_PRINTSCREEN;
        case KEY_SCROLLLOCK: return ATKBD_SCROLLLOCK;
        case KEY_PAUSE: return ATKBD_PAUSE;
        case KEY_MENU: return ATKBD_MENU;

        default: return ATKBD_UNKNOWN;
    }
}

static int hal_kbdread(AutumnKbDev *kbd, ATKBD_Event *event)
{
    if (!kbd || !kbd->dev || !event)
        return -1;

    struct input_event raw;
    int rc;

    do {
        rc = libevdev_next_event(
            kbd->dev,
            LIBEVDEV_READ_FLAG_NORMAL,
            &raw
        );

        if (rc == -EAGAIN)
            return 0;

        if (rc == LIBEVDEV_READ_STATUS_SYNC)
            return 0;

        if (rc < 0)
            return -1;

    } while (rc != LIBEVDEV_READ_STATUS_SUCCESS ||
             raw.type != EV_KEY);

    event->key = hal_kbdmap(raw.code);
    event->state = (ATKBD_State)raw.value;
    event->scancode = raw.code;

    return 1;
}

static const char *hal_kbdgetname(AutumnKbDev *kbd) {
	if (!kbd || !kbd->dev) return NULL;
	return libevdev_get_name(kbd->dev);
}


static void hal_kbdcls(AutumnKbDev *kbd)
{
    if (!kbd)
        return;

    libevdev_free(kbd->dev);
    close(kbd->fd);
    free(kbd);
}

int hal_init(SYM_TAB* target_symb)
{
    static KEYBOARD_HAL keyboard_api = {
        .OpenKeyboard = hal_kbdopen,
        .ReadKeyboard = hal_kbdread,
        .GetKeyboardName = hal_kbdgetname,
        .CloseKeyboard = hal_kbdcls
    };

    if (!target_symb)
        return -1;

    target_symb->kbd = &keyboard_api;
    return 0;
}
