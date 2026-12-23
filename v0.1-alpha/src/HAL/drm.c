
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <errno.h>

#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm/drm_mode.h>
#include <drm/drm_fourcc.h>

#include "../../include/HAL/FramebufferStruct.h"


static uint32_t CRTCfind(int fd, drmModeRes *res,
                         drmModeConnector *conn,
                         int *crtc_index)
{
    for (int i = 0; i < conn->count_encoders; i++) {
        drmModeEncoder *enc =
            drmModeGetEncoder(fd, conn->encoders[i]);

        if (!enc)
            continue;

        for (int j = 0; j < res->count_crtcs; j++) {
            if (enc->possible_crtcs & (1U << j)) {
                uint32_t id = res->crtcs[j];
                *crtc_index = j;
                drmModeFreeEncoder(enc);
                return id;
            }
        }

        drmModeFreeEncoder(enc);
    }

    return 0;
}


static int KMSgetFmtOffset(uint32_t fmt,
                           uint32_t *r,
                           uint32_t *g,
                           uint32_t *b,
                           uint32_t *bpp,
                           uint32_t *depth)
{
    switch (fmt) {
        case DRM_FORMAT_XRGB8888:
        case DRM_FORMAT_ARGB8888:
            *r = 16;
            *g = 8;
            *b = 0;
            *bpp = 32;
            *depth = 24;
            return 0;

        case DRM_FORMAT_XBGR8888:
        case DRM_FORMAT_ABGR8888:
            *r = 0;
            *g = 8;
            *b = 16;
            *bpp = 32;
            *depth = 24;
            return 0;

        case DRM_FORMAT_RGB565:
            *r = 11;
            *g = 5;
            *b = 0;
            *bpp = 16;
            *depth = 16;
            return 0;

        case DRM_FORMAT_BGR565:
            *r = 0;
            *g = 5;
            *b = 11;
            *bpp = 16;
            *depth = 16;
            return 0;

        default:
            fprintf(stderr, "Unsupported DRM format: 0x%08x\n", fmt);
            return -1;
    }
}


int DRMinit(DRMStruct *ctx,
            const char *path,
            const char *conn_name)
{
    if (!ctx || !path || !conn_name)
        return -1;

    memset(ctx, 0, sizeof(*ctx));
    ctx->fd = -1;

    drmModeRes *res = NULL;
    drmModeConnector *conn = NULL;
    drmModePlaneRes *planes = NULL;
    drmModePlane *primary = NULL;

    int buffer_created = 0;
    int fb_created = 0;
    int mapped = 0;

    ctx->fd = open(path, O_RDWR | O_CLOEXEC);

    if (ctx->fd < 0) {
        perror("DRM open");
        return -1;
    }

    res = drmModeGetResources(ctx->fd);

    if (!res) {
        perror("drmModeGetResources");
        goto fail;
    }

    /* Find requested connected connector. */
    for (int i = 0; i < res->count_connectors; i++) {
        drmModeConnector *c =
            drmModeGetConnector(ctx->fd, res->connectors[i]);

        if (!c)
            continue;

        const char *type_name =
            drmModeGetConnectorTypeName(c->connector_type);

        char name[64];

        snprintf(name, sizeof(name), "%s-%u",
                 type_name ? type_name : "UNKNOWN",
                 c->connector_type_id);

        if (strcmp(name, conn_name) == 0 &&
            c->connection == DRM_MODE_CONNECTED &&
            c->count_modes > 0) {
            conn = c;
            break;
        }

        drmModeFreeConnector(c);
    }

    if (!conn) {
        fprintf(stderr, "Connector not found: %s\n", conn_name);
        goto fail;
    }

    ctx->connector_id = conn->connector_id;

    /* Find compatible CRTC. */
    int crtc_index = -1;

    ctx->crtc_id =
        CRTCfind(ctx->fd, res, conn, &crtc_index);

    if (!ctx->crtc_id || crtc_index < 0) {
        fprintf(stderr, "Compatible CRTC not found\n");
        goto fail;
    }

    /* Select preferred display mode. */
    int mode_index = 0;

    for (int i = 0; i < conn->count_modes; i++) {
        if (conn->modes[i].type & DRM_MODE_TYPE_PREFERRED) {
            mode_index = i;
            break;
        }
    }

    ctx->mode = conn->modes[mode_index];
    ctx->width = ctx->mode.hdisplay;
    ctx->height = ctx->mode.vdisplay;

    if (!ctx->width || !ctx->height) {
        fprintf(stderr, "Invalid display dimensions\n");
        goto fail;
    }

    /* Enable universal planes. */
    if (drmSetClientCap(ctx->fd,
                        DRM_CLIENT_CAP_UNIVERSAL_PLANES, 1) < 0) {
        perror("DRM_CLIENT_CAP_UNIVERSAL_PLANES");
        goto fail;
    }

    planes = drmModeGetPlaneResources(ctx->fd);

    if (!planes) {
        perror("drmModeGetPlaneResources");
        goto fail;
    }

    /* Find primary plane compatible with selected CRTC. */
    for (uint32_t i = 0; i < planes->count_planes; i++) {
        drmModePlane *p =
            drmModeGetPlane(ctx->fd, planes->planes[i]);

        if (!p)
            continue;

        if (!(p->possible_crtcs & (1U << crtc_index))) {
            drmModeFreePlane(p);
            continue;
        }

        drmModeObjectProperties *props =
            drmModeObjectGetProperties(ctx->fd,
                                       p->plane_id,
                                       DRM_MODE_OBJECT_PLANE);

        int is_primary = 0;

        if (props) {
            for (uint32_t j = 0; j < props->count_props; j++) {
                drmModePropertyRes *prop =
                    drmModeGetProperty(ctx->fd, props->props[j]);

                if (!prop)
                    continue;

                if (strcmp(prop->name, "type") == 0 &&
                    props->prop_values[j] == DRM_PLANE_TYPE_PRIMARY) {
                    is_primary = 1;
                }

                drmModeFreeProperty(prop);
            }

            drmModeFreeObjectProperties(props);
        }

        if (is_primary) {
            primary = p;
            break;
        }

        drmModeFreePlane(p);
    }

    if (!primary) {
        fprintf(stderr, "Primary plane not found\n");
        goto fail;
    }

    /* Select a supported RGB format. */
    const uint32_t preferred_formats[] = {
        DRM_FORMAT_XRGB8888,
        DRM_FORMAT_XBGR8888,
        DRM_FORMAT_RGB565,
        DRM_FORMAT_BGR565
    };

    int found_format = 0;

    for (size_t f = 0;
         f < sizeof(preferred_formats) / sizeof(preferred_formats[0]);
         f++) {

        for (uint32_t i = 0; i < primary->count_formats; i++) {
            uint32_t format = primary->formats[i];

            if (format != preferred_formats[f])
                continue;

            if (KMSgetFmtOffset(format,
                                &ctx->r_off,
                                &ctx->g_off,
                                &ctx->b_off,
                                &ctx->bpp,
                                &ctx->depth) == 0) {

                ctx->pixel_format = format;
                found_format = 1;
                break;
            }
        }

        if (found_format)
            break;
    }

    drmModeFreePlane(primary);
    primary = NULL;

    drmModeFreePlaneResources(planes);
    planes = NULL;

    if (!found_format) {
        fprintf(stderr, "No supported RGB format found\n");
        goto fail;
    }

    /* Create dumb buffer using selected format depth. */
    struct drm_mode_create_dumb creq = {
        .width = ctx->width,
        .height = ctx->height,
        .bpp = ctx->bpp
    };

    if (ioctl(ctx->fd, DRM_IOCTL_MODE_CREATE_DUMB, &creq) < 0) {
        perror("DRM_IOCTL_MODE_CREATE_DUMB");
        goto fail;
    }

    buffer_created = 1;

    ctx->handle = creq.handle;
    ctx->stride = creq.pitch;
    ctx->size = creq.size;

    /* Create framebuffer with explicit FourCC format. */
    uint32_t handles[4] = { ctx->handle, 0, 0, 0 };
    uint32_t pitches[4] = { ctx->stride, 0, 0, 0 };
    uint32_t offsets[4] = { 0, 0, 0, 0 };

    if (drmModeAddFB2(ctx->fd,
                      ctx->width,
                      ctx->height,
                      ctx->pixel_format,
                      handles,
                      pitches,
                      offsets,
                      &ctx->fb_id,
                      0) < 0) {
        perror("drmModeAddFB2");
        goto fail;
    }

    fb_created = 1;

    /* Map dumb buffer. */
    struct drm_mode_map_dumb mreq = {
        .handle = ctx->handle
    };

    if (ioctl(ctx->fd, DRM_IOCTL_MODE_MAP_DUMB, &mreq) < 0) {
        perror("DRM_IOCTL_MODE_MAP_DUMB");
        goto fail;
    }

    ctx->ptr = mmap(NULL,
                    (size_t)ctx->size,
                    PROT_READ | PROT_WRITE,
                    MAP_SHARED,
                    ctx->fd,
                    mreq.offset);

    if (ctx->ptr == MAP_FAILED) {
        ctx->ptr = NULL;
        perror("mmap");
        goto fail;
    }

    mapped = 1;

    /* Activate display mode. */
    if (drmModeSetCrtc(ctx->fd,
                       ctx->crtc_id,
                       ctx->fb_id,
                       0, 0,
                       &ctx->connector_id,
                       1,
                       &ctx->mode) < 0) {
        perror("drmModeSetCrtc");
        goto fail;
    }

    printf("DRM device: %s\n", path);
    printf("Connector: %s\n", conn_name);
    printf("Resolution: %ux%u\n", ctx->width, ctx->height);
    printf("Format: 0x%08x\n", ctx->pixel_format);
    printf("BPP: %u Depth: %u\n", ctx->bpp, ctx->depth);
    printf("RGB offsets: %u %u %u\n",
           ctx->r_off, ctx->g_off, ctx->b_off);
    printf("Stride: %u\n", ctx->stride);

    drmModeFreeConnector(conn);
    drmModeFreeResources(res);

    return 0;


fail:
    if (mapped) {
        munmap(ctx->ptr, (size_t)ctx->size);
        ctx->ptr = NULL;
    }

    if (fb_created) {
        drmModeRmFB(ctx->fd, ctx->fb_id);
        ctx->fb_id = 0;
    }

    if (buffer_created) {
        struct drm_mode_destroy_dumb dreq = {
            .handle = ctx->handle
        };

        ioctl(ctx->fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dreq);
    }

    if (primary)
        drmModeFreePlane(primary);

    if (planes)
        drmModeFreePlaneResources(planes);

    if (conn)
        drmModeFreeConnector(conn);

    if (res)
        drmModeFreeResources(res);

    if (ctx->fd >= 0) {
        close(ctx->fd);
        ctx->fd = -1;
    }

    return -1;
}
