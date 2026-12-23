
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <stdint.h>
#include <string.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm/drm_mode.h>
#include <drm/drm_fourcc.h>
#include "../../include/HAL/FramebufferStruct.h"
#include "../../include/HAL/HAL_Symb.h"
#include "../../include/SymbolTable/table.h"

static int hal_drmres(DRMStruct* ctx) {
    if (!ctx) return -1;

    printf("Resolution: %ux%u\n", ctx->width, ctx->height);
    return 0;
}

static int hal_fbinit(DRMStruct* ctx, const char* dev_p, const char* connector) {
    if (!ctx || !dev_p || !connector) return -1;
    return DRMinit(ctx, dev_p, connector);
}

static void hal_fbrefresh(DRMStruct* ctx) {
    if (!ctx || ctx->fd < 0 || !ctx->ptr) return;
}

static void hal_drmpgflip(DRMStruct* ctx) {
    if (!ctx || ctx->fd < 0) return;
}

static void hal_fbreset(DRMStruct* ctx, int mode) {
    if (!ctx || ctx->fd < 0 || !ctx->connector_id) return;

    drmModeConnector* conn = drmModeGetConnector(ctx->fd, ctx->connector_id);
    if (!conn) return;

    uint32_t dpms_id = 0;

    for (int i = 0; i < conn->count_props; i++) {
        drmModePropertyPtr prop = drmModeGetProperty(ctx->fd, conn->props[i]);
        if (!prop) continue;

        if (strcmp(prop->name, "DPMS") == 0)
            dpms_id = prop->prop_id;

        drmModeFreeProperty(prop);
        if (dpms_id) break;
    }

    drmModeFreeConnector(conn);

    if (dpms_id && drmModeConnectorSetProperty(ctx->fd, ctx->connector_id, dpms_id, (uint64_t)mode) < 0)
        perror("DRM DPMS");
}

static void hal_fbexit(DRMStruct* ctx) {
    if (!ctx) return;

    if (ctx->fd >= 0 && ctx->fb_id)
        drmModeRmFB(ctx->fd, ctx->fb_id);

    if (ctx->ptr && ctx->size)
        munmap(ctx->ptr, (size_t)ctx->size);

    if (ctx->fd >= 0 && ctx->handle) {
        struct drm_mode_destroy_dumb dreq = {
            .handle = ctx->handle
        };
        ioctl(ctx->fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dreq);
    }

    if (ctx->fd >= 0)
        close(ctx->fd);

    ctx->fd = -1;
    ctx->fb_id = 0;
    ctx->handle = 0;
    ctx->ptr = NULL;
    ctx->size = 0;
}

static uint32_t hal_tofbcolor(uint32_t r_off, uint32_t g_off, uint32_t b_off, uint32_t color) {
    uint32_t r = (color >> 16) & 0xFF;
    uint32_t g = (color >> 8) & 0xFF;
    uint32_t b = color & 0xFF;

    return (r << r_off) | (g << g_off) | (b << b_off);
}

typedef struct {
    hal_dev_t base;
    int (*Init)(DRMStruct* ctx, const char* dev_p, const char* connector);
    void (*Exit)(DRMStruct* ctx);
    void (*Refresh)(DRMStruct* ctx);
    void (*Reset)(DRMStruct* ctx, int mode);
    void (*PageFlip)(DRMStruct* ctx);
    uint32_t (*ToColor)(uint32_t r_off, uint32_t g_off, uint32_t b_off, uint32_t color);
    int (*Res)(DRMStruct* ctx);
} fb_dev_t;

static int fb_bind_dev(const struct hal_mod_t* module, const char* name, struct hal_dev_t** device) {
    (void)name;

    if (!module || !device) return -1;

    fb_dev_t* dev = calloc(1, sizeof(fb_dev_t));
    if (!dev) return -1;

    dev->base.common = (hal_mod_t*)module;
    dev->Init = hal_fbinit;
    dev->Exit = hal_fbexit;
    dev->Refresh = hal_fbrefresh;
    dev->Reset = hal_fbreset;
    dev->PageFlip = hal_drmpgflip;
    dev->ToColor = hal_tofbcolor;
    dev->Res = hal_drmres;

    *device = (hal_dev_t*)dev;
    return 0;
}

hal_mod_t HAL_MODULE_INFO_SYM = {
    .id = "fb",
    .version = 1,
    .open = fb_bind_dev
};

int hal_init(SYM_TAB* target_symb) {
    static FBDEV_HAL framebuffer_api = {
        .RefreshFbCard = hal_fbrefresh,
        .ResetFbCard = hal_fbreset,
        .InitFbCard = hal_fbinit,
        .FreeFbMem = hal_fbexit,
        .FbFlip = hal_drmpgflip
    };

    if (!target_symb) return -1;
    target_symb->fbd = &framebuffer_api;
    return 0;
}
