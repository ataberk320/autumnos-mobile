
#include <string.h>
#include <stdint.h>
#include <ft2build.h>
#include <math.h>

#include "../include/HAL/FramebufferStruct.h"
#include "../include/SymbolTable/table.h"
#include "../include/item_ui/window.h"
#include "../include/libfbdev.h"

extern SYM_TAB* symb;

void AutumnAPI_DrawWindow(FbDev *fb, Window *win, FT_Face face, int an_speed)
{
    if (!fb || !win || !symb || !symb->plt || !symb->gfx || !symb->wid)
        return;

    if (!symb->plt->ApplyGrad || !symb->plt->Blend ||
        !symb->wid->SetBtnEnv || !symb->gfx->Text ||
        !symb->gfx->DrawLine || !symb->gfx->GetStrWidth)
        return;

    if (fb->w <= 0 || fb->h <= 0 || win->w <= 0)
        return;

    /*
     * Mesaj uzunluğuna göre pencere yüksekliğini
     * çizim başlamadan önce hesapla.
     */
    int message_lines = 1;
    int max_width = win->w - 20;

    if (face && win->message[0] && max_width > 0) {
        char buffer[2048];
        strncpy(buffer, win->message, sizeof(buffer) - 1);
        buffer[sizeof(buffer) - 1] = '\0';

        message_lines = 0;

        char *save_line = NULL;
        char *line = strtok_r(buffer, "\n", &save_line);

        while (line) {
            int line_width = 0;
            int has_word = 0;

            char *save_word = NULL;
            char *word = strtok_r(line, " \t\r", &save_word);

            while (word) {
                int word_width = symb->gfx->GetStrWidth(face, word);

                if (has_word && line_width + 10 + word_width > max_width) {
                    message_lines++;
                    line_width = word_width;
                } else {
                    if (has_word)
                        line_width += 10;

                    line_width += word_width;
                }

                has_word = 1;
                word = strtok_r(NULL, " \t\r", &save_word);
            }

            message_lines++;
            line = strtok_r(NULL, "\n", &save_line);
        }

        if (message_lines < 1)
            message_lines = 1;
    }

    if (face && win->message[0]) {
        win->h = 60 + message_lines * 25 + 50;

        if (win->h < 140)
            win->h = 140;

        if (win->h > fb->h - 20)
            win->h = fb->h - 20;
    }

    if (win->h <= 0)
        return;

    if (win->anim)
        win->anim(win, fb, an_speed);

    if (win->alpha < 0) win->alpha = 0;
    if (win->alpha > 255) win->alpha = 255;

    if (win->alpha == 0 && win->anim == NULL)
        return;

    win->x = (fb->w - win->w) / 2;
    win->y = (fb->h - win->h) / 2;

    int alpha = win->alpha;

    uint32_t dark_green_bg = 0xFF1B4D3E;

    int radius = win->r;
    int max_radius = (win->w < win->h ? win->w : win->h) / 2;

    if (radius < 0) radius = 0;
    if (radius > max_radius) radius = max_radius;

    size_t stride_pixels = fb->stride > 0
        ? (size_t)fb->stride / sizeof(uint32_t)
        : (size_t)fb->w;

    /* Ana pencere arka planı */
    for (int py = 0; py < win->h; py++) {
        int start_offset = 0;
        int end_offset = win->w;
        int current_y = win->y + py;

        if (radius > 0 && py < radius) {
            int dy = radius - py;
            int dx = radius - (int)(sqrt((double)(radius * radius - dy * dy)) + 0.5);
            start_offset = dx;
            end_offset = win->w - dx;
        }
        else if (radius > 0 && py >= win->h - radius) {
            int dy = py - (win->h - radius);
            int dx = radius - (int)(sqrt((double)(radius * radius - dy * dy)) + 0.5);
            start_offset = dx;
            end_offset = win->w - dx;
        }

        uint32_t grad_color =
            symb->plt->ApplyGrad(dark_green_bg, py, 0, win->h);

        for (int px = start_offset; px < end_offset; px++) {
            int target_x = win->x + px;

            if (target_x < 0 || target_x >= fb->w ||
                current_y < 0 || current_y >= fb->h)
                continue;

            uint32_t final_color = symb->plt->Blend(
                fb, target_x, current_y, grad_color, alpha
            );

            if (fb->bk_bf) {
                fb->bk_bf[(size_t)current_y * stride_pixels + target_x] =
                    final_color;
            }
        }
    }

    /* Alt panel */
    int panel_h = 50;
    int border_inset = 2;

    if (panel_h > win->h - border_inset * 2)
        panel_h = win->h - border_inset * 2;

    if (panel_h < 0)
        panel_h = 0;

    int panel_x = win->x + border_inset;
    int panel_w = win->w - border_inset * 2;
    int panel_y = win->y + win->h - panel_h - border_inset;

    int panel_radius = radius - border_inset;

    if (panel_radius < 0) panel_radius = 0;
    if (panel_radius > panel_h / 2) panel_radius = panel_h / 2;
    if (panel_radius > panel_w / 2) panel_radius = panel_w / 2;

    for (int py = 0; py < panel_h; py++) {
        int start_offset = 0;
        int end_offset = panel_w;
        int current_y = panel_y + py;

        if (panel_radius > 0 && py >= panel_h - panel_radius) {
            int dy = py - (panel_h - panel_radius);
            int dx = panel_radius -
                (int)(sqrt((double)(panel_radius * panel_radius - dy * dy)) + 0.5);

            start_offset = dx;
            end_offset = panel_w - dx;
        }

        for (int px = start_offset; px < end_offset; px++) {
            int target_x = panel_x + px;

            if (target_x < 0 || target_x >= fb->w ||
                current_y < 0 || current_y >= fb->h)
                continue;

            uint32_t final_color = symb->plt->Blend(
                fb, target_x, current_y, 0xFF808080, alpha
            );

            if (fb->bk_bf) {
                fb->bk_bf[(size_t)current_y * stride_pixels + target_x] =
                    final_color;
            }
        }
    }

    int btn_w = 180;
    int btn_h = 50;
    int spacing = 20;

    if (btn_w > panel_w - 10)
        btn_w = panel_w - 10;

    if (btn_h > panel_h - 4)
        btn_h = panel_h - 4;

    int safe_btn_count = win->btn_count;

    if (safe_btn_count < 0) safe_btn_count = 0;
    if (safe_btn_count > 3) safe_btn_count = 3;

    if (btn_w <= 0 || btn_h <= 0)
        safe_btn_count = 0;

    int total_w = safe_btn_count * btn_w +
        (safe_btn_count > 0 ? safe_btn_count - 1 : 0) * spacing;

    int start_x = win->x + (win->w - total_w) / 2;

    /* Metin renkleri */
    uint32_t text_color =
        0xFF000000 |
        ((uint32_t)alpha << 16) |
        ((uint32_t)alpha << 8) |
        (uint32_t)alpha;

    uint32_t green_line =
        0xFF000000 |
        ((uint32_t)alpha << 8);

    /* Başlık */
    if (face && win->title[0]) {
        symb->gfx->Text(
            fb, face, win->title,
            win->x + 15, win->y + 25,
            text_color
        );
    }

    symb->gfx->DrawLine(
        fb,
        win->x + 10,
        win->y + 40,
        win->x + win->w - 10,
        win->y + 40,
        green_line
    );

    /* Mesaj metni */
    if (face && win->message[0]) {
        char buffer[2048];

        strncpy(buffer, win->message, sizeof(buffer) - 1);
        buffer[sizeof(buffer) - 1] = '\0';

        int cur_x = win->x + 10;
        int cur_y = win->y + 65;

        int start_text_x = cur_x;
        int max_x = win->x + win->w - 10;
        int max_y = panel_y - 5;

        char *save_line = NULL;
        char *line = strtok_r(buffer, "\n", &save_line);

        while (line && cur_y < max_y) {
            char *save_word = NULL;
            char *word = strtok_r(line, " \t\r", &save_word);

            if (!word)
                cur_y += 25;

            while (word && cur_y < max_y) {
                int word_width = symb->gfx->GetStrWidth(face, word);

                if (cur_x + word_width > max_x && cur_x > start_text_x) {
                    cur_x = start_text_x;
                    cur_y += 25;
                }

                if (cur_y < max_y) {
                    symb->gfx->Text(
                        fb, face, word,
                        cur_x, cur_y,
                        text_color
                    );
                }

                cur_x += word_width + 10;
                word = strtok_r(NULL, " \t\r", &save_word);
            }

            cur_x = start_text_x;
            cur_y += 25;

            line = strtok_r(NULL, "\n", &save_line);
        }
    }

    /* Butonlar */
    if (face) {
        for (int i = 0; i < safe_btn_count; i++) {
            if (!win->labels[i])
                continue;

            int btn_x = start_x + i * (btn_w + spacing);
            int btn_y = panel_y + (panel_h - btn_h) / 2;

            int was_pressed = win->buttons[i].is_pressed;

            symb->wid->SetBtnEnv(
                &win->buttons[i],
                btn_x, btn_y,
                btn_w, btn_h,
                0xFFD3D3D3,
                0xFFE6A23C,
                win->labels[i]
            );

            win->buttons[i].is_pressed = was_pressed;

            symb->wid->SpawnButton(fb, face, &win->buttons[i]);
        }
    }
}

void AutumnAPI_Anim_FadeIn(void *win_ptr, void *fb_ptr, int speed)
{
    (void)fb_ptr;

    Window *win = (Window*)win_ptr;
    if (!win)
        return;

    if (speed <= 0)
        speed = 1;

    if (win->alpha < 255) {
        win->alpha += speed;

        if (win->alpha >= 255) {
            win->alpha = 255;
            win->anim = NULL;
        }
    }
    else {
        win->alpha = 255;
        win->anim = NULL;
    }
}

void AutumnAPI_Anim_FadeOut(void *win_ptr, void *fb_ptr, int speed)
{
    (void)fb_ptr;

    Window *win = (Window*)win_ptr;
    if (!win)
        return;

    if (speed <= 0)
        speed = 1;

    if (win->alpha > 0) {
        win->alpha -= speed;

        if (win->alpha <= 0) {
            win->alpha = 0;
            win->anim = NULL;
        }
    }
    else {
        win->alpha = 0;
        win->anim = NULL;
    }
}

void api_init(SYM_TAB* target_symb)
{
    static ADV_WIDGET_API adv_widget_api = {
        .MessageBox = AutumnAPI_DrawWindow,
        .FadeIn = AutumnAPI_Anim_FadeIn,
        .FadeOut = AutumnAPI_Anim_FadeOut,
        .SetFont = NULL
    };

    if (target_symb)
        target_symb->uiw = &adv_widget_api;
}
