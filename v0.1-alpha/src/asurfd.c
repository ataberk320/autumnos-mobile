

#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <limits.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include "../include/HAL/FramebufferStruct.h"
#include "../include/libfbdev.h"
#include "../include/SymbolTable/table.h"
#include "../include/HAL/io.h"
#include "../include/HAL/AutixSurf.h"

int _AutixSurf_SpawnLayer(AS_CTX_t *ctx, int x, int y, int w, int h, int z_order, int type);


#ifndef MAX_SURFACES
#define MAX_SURFACES 32
#endif

extern SYM_TAB *symb;

static AS_IPC_Control *_AutixSurf_InitIPC(int *fd_out, int screen_w, int screen_h) {
    int fd = shm_open(AUTIXSURF_SHM, O_CREAT | O_RDWR, 0600);

    if (fd < 0)
        return NULL;

    if (ftruncate(fd, sizeof(AS_IPC_Control)) < 0) {
        close(fd);
        return NULL;
    }

    AS_IPC_Control *ipc = mmap(NULL, sizeof(AS_IPC_Control), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (ipc == MAP_FAILED) {
        close(fd);
        return NULL;
    }

    memset(ipc, 0, sizeof(AS_IPC_Control));
    ipc->screen_width = screen_w;
    ipc->screen_height = screen_h;

    *fd_out = fd;
    return ipc;
}

static void AutixSurf_IPC_Process(AS_CTX_t *ctx, AS_IPC_Control *ipc)
{
    if (__atomic_load_n(&ipc->request_state, __ATOMIC_ACQUIRE) != 1)
        return;

    AS_IPC_Message request = ipc->request;
    AS_IPC_Message response = {0};

    if (request.command == AS_IPC_CREATE) {
        response.result = _AutixSurf_SpawnLayer(ctx,request.x,request.y,request.w,request.h,request.z_order, request.type);
    }
    else if (request.command == AS_IPC_DESTROY) {
        response.result = -1;

        if (request.layer_id >= 0 && request.layer_id < MAX_SURFACES) {
            Layer *layer = &ctx->layers[request.layer_id];

            if (layer->active) {
                char name[64];

                snprintf(name, sizeof(name), AUTIXSURF_SURFACE_PREFIX "%d", request.layer_id);

                size_t size = (size_t)layer->w * layer->h * sizeof(uint32_t);

                munmap(layer->pixels, size);
                close(layer->shm_fd);
                shm_unlink(name);

                memset(layer, 0, sizeof(Layer));
                layer->id = request.layer_id;
                layer->shm_fd = -1;

                response.result = 0;
            }
        }
    }
    else {
        response.result = -1;
    }

    ipc->response = response;

    __atomic_store_n(&ipc->response_state, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&ipc->request_state, 0, __ATOMIC_RELEASE);
}

AS_CTX_t *_AutixSurf_Initialize(int w, int h)
{
    if (w <= 0 || h <= 0)
        return NULL;

    if ((size_t)w > SIZE_MAX / (size_t)h / sizeof(uint32_t))
        return NULL;

    AS_CTX_t *ctx = calloc(1, sizeof(AS_CTX_t));

    if (!ctx)
        return NULL;

    ctx->width = w;
    ctx->height = h;

    ctx->comp_buf = calloc(
        (size_t)w * (size_t)h,
        sizeof(uint32_t)
    );

    if (!ctx->comp_buf) {
        free(ctx);
        return NULL;
    }

    for (int i = 0; i < MAX_SURFACES; i++) {
        ctx->layers[i].id = i;
        ctx->layers[i].active = false;
        ctx->layers[i].pixels = NULL;
        ctx->layers[i].shm_fd = -1;
    }

    return ctx;
}

int _AutixSurf_SpawnLayer(
    AS_CTX_t *ctx,
    int x,
    int y,
    int w,
    int h,
    int z_order,
    int type
)
{
    if (!ctx || w <= 0 || h <= 0 ||
        z_order < 0 || z_order >= MAX_SURFACES)
        return -1;

    if ((size_t)w > SIZE_MAX / (size_t)h / sizeof(uint32_t))
        return -1;

    size_t size = (size_t)w * (size_t)h * sizeof(uint32_t);

    for (int i = 0; i < MAX_SURFACES; i++) {
        if (ctx->layers[i].active)
            continue;

        char name[64];

        snprintf(name, sizeof(name),
                 AUTIXSURF_SURFACE_PREFIX "%d", i);

        shm_unlink(name);

        int fd = shm_open(name, O_CREAT | O_EXCL | O_RDWR, 0600);

        if (fd < 0)
            return -1;

        if (ftruncate(fd, (off_t)size) < 0) {
            close(fd);
            return -1;
        }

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
            return -1;
        }

        memset(mapped, 0, size);

        ctx->layers[i].id = i;
        ctx->layers[i].shm_fd = fd;
        ctx->layers[i].pixels = mapped;
        ctx->layers[i].x = x;
        ctx->layers[i].y = y;
        ctx->layers[i].w = w;
        ctx->layers[i].h = h;
        ctx->layers[i].z_order = z_order;
        ctx->layers[i].type = type;
        ctx->layers[i].active = true;

        return i;
    }

    return -1;
}

void AutumnSys_AutixSurf_Compose(AS_CTX_t *ctx)
{
    if (!ctx || !ctx->comp_buf)
        return;

    memset(
        ctx->comp_buf,
        0,
        (size_t)ctx->width *
        (size_t)ctx->height *
        sizeof(uint32_t)
    );

    for (int z = 0; z < MAX_SURFACES + 2; z++) {
        int target_z = z;
        if (z == MAX_SURFACES) target_z = INT_MAX - 1;
        else if (z == MAX_SURFACES + 1) target_z = INT_MAX;
        for (int i = 0; i < MAX_SURFACES; i++) {
            Layer *layer = &ctx->layers[i];

            if (!layer->active ||
                !layer->pixels ||
                layer->z_order != target_z)
                continue;

            for (int ly = 0; ly < layer->h; ly++) {
                int target_y = layer->y + ly;

                if (target_y < 0 || target_y >= ctx->height)
                    continue;

                for (int lx = 0; lx < layer->w; lx++) {
                    int target_x = layer->x + lx;

                    if (target_x < 0 || target_x >= ctx->width)
                        continue;

                    size_t src_idx =
                        (size_t)ly * (size_t)layer->w + (size_t)lx;

                    size_t dest_idx =
                        (size_t)target_y * (size_t)ctx->width +
                        (size_t)target_x;

                    uint32_t pixel = layer->pixels[src_idx];

                    if (pixel != 0)
                        ctx->comp_buf[dest_idx] = pixel;
                }
            }
        }
    }
}

void _AutixSurf_Flush(AS_CTX_t *ctx, FbDev *fb)
{
    if (!ctx || !ctx->comp_buf || !fb || !fb->bk_bf)
        return;

    if (fb->w != ctx->width || fb->h != ctx->height)
        return;

    if (fb->stride < (uint32_t)ctx->width * sizeof(uint32_t))
        return;

    uint8_t *dst = (uint8_t *)fb->bk_bf;
    const uint8_t *src = (const uint8_t *)ctx->comp_buf;

    size_t row_size = (size_t)ctx->width * sizeof(uint32_t);

    for (int y = 0; y < ctx->height; y++) {
        memcpy(
            dst + (size_t)y * fb->stride,
            src + (size_t)y * row_size,
            row_size
        );
    }

    if (symb && symb->gfx && symb->gfx->RefreshScreen)
        symb->gfx->RefreshScreen(fb);
}

void _AutixSurf_Destroy(AS_CTX_t *ctx)
{
    if (!ctx)
        return;

    for (int i = 0; i < MAX_SURFACES; i++) {
        Layer *layer = &ctx->layers[i];

        if (layer->pixels && layer->w > 0 && layer->h > 0) {
            size_t size =
                (size_t)layer->w *
                (size_t)layer->h *
                sizeof(uint32_t);

            munmap(layer->pixels, size);
        }

        if (layer->shm_fd >= 0) {
            char name[64];

            snprintf(name, sizeof(name),
                     AUTIXSURF_SURFACE_PREFIX "%d", i);

            shm_unlink(name);
            close(layer->shm_fd);
        }

        layer->pixels = NULL;
        layer->shm_fd = -1;
        layer->active = false;
    }

    free(ctx->comp_buf);
    free(ctx);
}

int main(int argc, char *argv[])
{
    if (argc != 3)
        return EXIT_FAILURE;

    const char *drmcard = argv[1];
    const char *connector = argv[2];

    ldinit();

    if (!symb ||
        !symb->gfx ||
        !symb->gfx->InitFb ||
        !symb->gfx->RefreshScreen)
        return EXIT_FAILURE;

    if (access(drmcard, R_OK | W_OK) != 0)
        return EXIT_FAILURE;

    FbDev screen = {0};

    if (symb->gfx->InitFb(&screen, drmcard, connector) != 0)
        return EXIT_FAILURE;

    if (screen.w <= 0 ||
        screen.h <= 0 ||
        !screen.bk_bf ||
        screen.stride < (uint32_t)screen.w * sizeof(uint32_t)) {
        return EXIT_FAILURE;
    }

    AS_CTX_t *surf = _AutixSurf_Initialize(
        screen.w,
        screen.h
    );

    if (!surf)
        return EXIT_FAILURE;

    int ipc_fd = -1;

    AS_IPC_Control *ipc = _AutixSurf_InitIPC(&ipc_fd, screen.w, screen.h);

    if (!ipc || ipc_fd < 0) {
        _AutixSurf_Destroy(surf);
        return EXIT_FAILURE;
    }

    while (1) {
        AutixSurf_IPC_Process(surf, ipc);
        AutumnSys_AutixSurf_Compose(surf);
        _AutixSurf_Flush(surf, &screen);
        usleep(16000);
    }

    _AutixSurf_Destroy(surf);

    return EXIT_SUCCESS;
}
