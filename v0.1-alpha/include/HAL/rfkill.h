#ifndef ATMRFK_H
#define ATMRFK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    AUTUMN_RFKILL_TYPE_ALL = 0,
    AUTUMN_RFKILL_TYPE_WLAN,
    AUTUMN_RFKILL_TYPE_BLUETOOTH,
    AUTUMN_RFKILL_TYPE_UWB,
    AUTUMN_RFKILL_TYPE_WIMAX,
    AUTUMN_RFKILL_TYPE_WWAN,
    AUTUMN_RFKILL_TYPE_GPS,
    AUTUMN_RFKILL_TYPE_FM,
    AUTUMN_RFKILL_TYPE_NFC
} rfkillType;

typedef struct {
    uint32_t index;
    rfkillType type;
    bool soft_blocked;
    bool hard_blocked;
    char name[64];
} rfkillDev;

#ifdef __cplusplus
extern "C" {
#endif

int _AutumnSys_rfkilldevlist(rfkillDev *devs, size_t capacity, size_t *count);
int _AutumnSys_rfkillsetblk(uint32_t index, int blocked);

#ifdef __cplusplus
}
#endif

#endif
