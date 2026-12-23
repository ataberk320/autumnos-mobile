
#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/fcntl.h>
#include <sys/types.h>
#include <limits.h>

#include "../include/HAL/AutixSurf.h"
#include "../include/HAL/FramebufferStruct.h"
#include "../include/SymbolTable/table.h"

#ifndef MAX_SURFACES
#define MAX_SURFACES 32
#endif

#ifndef AS_LAYER_SYSTEMUI
#define AS_LAYER_SYSTEMUI 0
#endif

#ifndef AS_LAYER_APP
#define AS_LAYER_APP 1
#endif

static AS_CTX_t *g_ctx = NULL;
static int g_width = 1024;
static int g_height = 768;

static AS_CTX_t *AutixSurf_Initialize(int w, int h)
{
    if (w <= 0 || h <= 0)
        return NULL;

    AS_CTX_t *ctx = calloc(1, sizeof(AS_CTX_t));

    if (!ctx)
        return NULL;

    ctx->width = w;
    ctx->height = h;

    for (int i = 0; i < MAX_SURFACES; i++) {
        ctx->layers[i].id = i;
        ctx->layers[i].shm_fd = -1;
    }

    return ctx;
}

static int AutixSurf_IPC(AS_IPC_Message *message)
{
    int fd = shm_open(AUTIXSURF_SHM, O_RDWR, 0600);

    if (fd < 0)
        return -1;

    AS_IPC_Control *ipc = mmap(
        NULL,
        sizeof(AS_IPC_Control),
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        0
    );

    if (ipc == MAP_FAILED) {
        close(fd);
        return -1;
    }

    int ready = 0;

    for (int i = 0; i < 5000; i++) {
        if (__atomic_load_n(&ipc->request_state, __ATOMIC_ACQUIRE) == 0 &&
            __atomic_load_n(&ipc->response_state, __ATOMIC_ACQUIRE) == 0) {
            ready = 1;
            break;
        }

        usleep(1000);
    }

    if (!ready)
        goto fail;

    ipc->request = *message;

    __atomic_store_n(&ipc->request_state, 1, __ATOMIC_RELEASE);

    ready = 0;

    for (int i = 0; i < 5000; i++) {
        if (__atomic_load_n(&ipc->response_state, __ATOMIC_ACQUIRE) == 1) {
            ready = 1;
            break;
        }

        usleep(1000);
    }

    if (!ready)
        goto fail;

    *message = ipc->response;

    __atomic_store_n(&ipc->response_state, 0, __ATOMIC_RELEASE);

    munmap(ipc, sizeof(AS_IPC_Control));
    close(fd);

    return message->result;

fail:
    munmap(ipc, sizeof(AS_IPC_Control));
    close(fd);
    return -1;
}

int AutumnAPI_SpawnLayer(
    int *memfd_out,
    uint32_t **pixels_out,
    int x,
    int y,
    int w,
    int h,
    int z_order,
    int type
)
{
    if (!memfd_out || !pixels_out || w <= 0 || h <= 0)
        return -1;

    *memfd_out = -1;
    *pixels_out = NULL;

    if (z_order < 0 || z_order >= MAX_SURFACES)
        return -1;

    if ((size_t)w > SIZE_MAX / (size_t)h)
        return -1;

    size_t pixels_count = (size_t)w * (size_t)h;

    if (pixels_count > SIZE_MAX / sizeof(uint32_t))
        return -1;

    size_t size = pixels_count * sizeof(uint32_t);

    if ((uintmax_t)size > (uintmax_t)LLONG_MAX)
        return -1;

    if (!g_ctx) {
        g_ctx = AutixSurf_Initialize(g_width, g_height);

        if (!g_ctx)
            return -1;
    }

    AS_IPC_Message request = {0};

    request.command = AS_IPC_CREATE;
    request.layer_id = -1;
    request.x = x;
    request.y = y;
    request.w = w;
    request.h = h;
    request.z_order = z_order;
    request.type = type;

    int layer_id = AutixSurf_IPC(&request);

    if (layer_id < 0 || layer_id >= MAX_SURFACES)
        return -1;

    char name[64];

    snprintf(name, sizeof(name), AUTIXSURF_SURFACE_PREFIX "%d", layer_id);

    int fd = shm_open(name, O_RDWR, 0600);

    if (fd < 0)
        goto rollback;

    uint32_t *mapped = mmap(
        NULL,
        size,
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        0
    );

    if (mapped == MAP_FAILED) {
        close(fd);
        goto rollback;
    }

    Layer *layer = &g_ctx->layers[layer_id];

    layer->id = layer_id;
    layer->shm_fd = fd;
    layer->pixels = mapped;
    layer->x = x;
    layer->y = y;
    layer->w = w;
    layer->h = h;
    layer->z_order = z_order;
    layer->type = type;
    layer->active = true;

    *memfd_out = fd;
    *pixels_out = mapped;

    return layer_id;

rollback:
    {
        AS_IPC_Message destroy = {0};
        destroy.command = AS_IPC_DESTROY;
        destroy.layer_id = layer_id;
        AutixSurf_IPC(&destroy);
    }

    return -1;
}

int AutumnAPI_DestroyLayer(int layer_id)
{
    if (!g_ctx)
        return -1;

    if (layer_id < 0 || layer_id >= MAX_SURFACES)
        return -1;

    Layer *layer = &g_ctx->layers[layer_id];

    if (!layer->active)
        return -1;

    AS_IPC_Message request = {0};
    request.command = AS_IPC_DESTROY;
    request.layer_id = layer_id;

    if (AutixSurf_IPC(&request) != 0)
        return -1;

    size_t size =
        (size_t)layer->w *
        (size_t)layer->h *
        sizeof(uint32_t);

    if (layer->pixels)
        munmap(layer->pixels, size);

    if (layer->shm_fd >= 0)
        close(layer->shm_fd);

    memset(layer, 0, sizeof(Layer));

    layer->id = layer_id;
    layer->shm_fd = -1;

    return 0;
}

uint32_t *AutumnAPI_GetCompositeBuffer(
    int *width,
    int *height
)
{
    if (width)
        *width = g_width;

    if (height)
        *height = g_height;

    return NULL;
}

int AutumnAPI_SetDisplaySize(int w, int h)
{
    if (w <= 0 || h <= 0)
        return -1;

    if (g_ctx)
        return -1;

    g_width = w;
    g_height = h;

    return 0;
}

int AutumnAPI_GetLayerCount(void)
{
    if (!g_ctx)
        return 0;

    int count = 0;

    for (int i = 0; i < MAX_SURFACES; i++) {
        if (g_ctx->layers[i].active)
            count++;
    }

    return count;
}

void api_init(SYM_TAB* target_symb)
{
    static ASURF_API asurf_api = {
        .SpawnLayer = AutumnAPI_SpawnLayer,
        .DestroyLayer = AutumnAPI_DestroyLayer
    };

    if (target_symb)
        target_symb->asf = &asurf_api;
}
