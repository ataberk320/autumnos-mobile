
#ifndef AS_H
#define AS_H

#include <stdint.h>
#include <stdbool.h>

#define MAX_SURFACES 16
#define SYSUI 0
#define APP 1
#define PRIORITY 2

#define AUTIXSURF_SHM "/autixsurf_control"
#define AUTIXSURF_SURFACE_PREFIX "/autixsurf_surface_"

#define AS_IPC_CREATE  1
#define AS_IPC_DESTROY 2

typedef struct {
    int command;
    int layer_id;
    int x, y, w, h;
    int z_order;
    int type;
    int result;
} AS_IPC_Message;

typedef struct {
    uint32_t request_state;
    uint32_t response_state;
    int screen_width;
    int screen_height;
    AS_IPC_Message request;
    AS_IPC_Message response;
} AS_IPC_Control;

typedef struct {
    int id;
    int shm_fd;
    uint32_t *pixels;
    int x, y, w, h;
    int z_order;
    int type;
    bool active;
} Layer;

typedef struct {
    int width;
    int height;
    Layer layers[MAX_SURFACES];
    uint32_t *comp_buf;
} AS_CTX_t;

int AutumnAPI_DestroyLayer(int layer_id);
#endif
