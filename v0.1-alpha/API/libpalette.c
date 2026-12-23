
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include "../include/HAL/FramebufferStruct.h"
#include "../include/libfbdev.h"
#include "../include/SymbolTable/table.h"

uint32_t AutumnAPI_GetGradientColor(uint32_t base_color, int y, int start_y, int height)
{
    if (height <= 1)
        return base_color;

    //smoothing gradient
    float t = (float)(y - start_y) / (float)(height - 1);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;

    float factor = -20.0f + 40.0f * t;

    int r = (base_color >> 16) & 0xFF;
    int g = (base_color >> 8) & 0xFF;
    int b = base_color & 0xFF;

    r = (int)roundf(r + factor);
    g = (int)roundf(g + factor);
    b = (int)roundf(b + factor);

    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    if (r < 0) r = 0;
    if (g < 0) g = 0;
    if (b < 0) b = 0;

    return 0xFF000000u | ((uint32_t)r << 16) |
           ((uint32_t)g << 8) | (uint32_t)b;
}

uint32_t AutumnAPI_AlBlend(FbDev *fb, int x, int y, uint32_t fg_color, int alpha)
{
    if (!fb || x < 0 || x >= fb->w || y < 0 || y >= fb->h)
        return fg_color;

    uint32_t *pixels = fb->bk_bf ? fb->bk_bf : fb->fb_ptr;
    if (!pixels)
        return fg_color;

    size_t stride = fb->stride > 0
        ? fb->stride / sizeof(uint32_t)
        : (size_t)fb->w;

    size_t idx = (size_t)y * stride + (size_t)x;

    if (alpha <= 0)
        return pixels[idx];

    if (alpha >= 255)
        return fg_color;

    uint32_t bg = pixels[idx];

    int br = (bg >> 16) & 0xFF;
    int bgc = (bg >> 8) & 0xFF;
    int bb = bg & 0xFF;

    int fr = (fg_color >> 16) & 0xFF;
    int fgc = (fg_color >> 8) & 0xFF;
    int fbv = fg_color & 0xFF;

    int r = (fr * alpha + br * (255 - alpha) + 127) / 255;
    int g = (fgc * alpha + bgc * (255 - alpha) + 127) / 255;
    int b = (fbv * alpha + bb * (255 - alpha) + 127) / 255;

    return 0xFF000000u | ((uint32_t)r << 16) |
           ((uint32_t)g << 8) | (uint32_t)b;
}

void api_init(SYM_TAB *target_symb)
{
    static PALETTE_API palette_api = {
        .ApplyGrad = AutumnAPI_GetGradientColor,
        .Blend = AutumnAPI_AlBlend,
        .AddShadow = NULL
    };

    if (target_symb)
        target_symb->plt = &palette_api;
}
