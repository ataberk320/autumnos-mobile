#ifndef LLPM_H
#define LLPM_H

#include <stdint.h>

#define MAX_BTN 3
#define TIT_SIZE 64
#define MSG_SIZE 2048
#define BTN_SIZE 64

typedef struct {
	uint32_t status;
	uint32_t btn_count;
	
	char title[TIT_SIZE];
	char message[MSG_SIZE];

	char buttons[MAX_BTN][BTN_SIZE];
} LLPM_Err_t;

enum {
	BTN_OK = 0,
	BTN_RST,
	BTN_IGN
};

enum {
	ERR_INF = 1,
	ERR_WARN,
	ERR_CRIT
};

int _LLPM_ReportError(const char *title, const char *msg, int status, const char *buttons[], int btn_count);

#endif
