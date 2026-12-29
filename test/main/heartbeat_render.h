#pragma once

// Use the same 1-bit font as the OLED. A nonempty label alone does not prove
// that the bars contrast with the background.
#include "../../main/lv_font_portfolio-6x8.c"

static int pause_ink;

static void capture_pause(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    // The 12-pixel label ends immediately before the 9-pixel heartbeat margin.
    pause_ink = 0;
    for (int y = 0; y < 8; y++) {
        for (int x = 107; x < 119; x++) {
            uint8_t byte = pixels[8 + 16 * y + x / 8];
            if (!(byte & (0x80 >> (x % 8)))) ++pause_ink;
        }
    }
    lv_display_flush_ready(display);
}

static int rendered_pause_ink(lv_obj_t *label)
{
    static uint8_t buffer[8 + 32 * 16] __attribute__((aligned(4)));
    lv_display_t *display = lv_display_get_default();
    lv_display_set_color_format(display, LV_COLOR_FORMAT_I1);
    lv_display_set_buffers(display, buffer, NULL, sizeof(buffer), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, capture_pause);
    lv_obj_set_style_text_font(label, &lv_font_portfolio_6x8, 0);
    lv_obj_t *background = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(background, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(background, LV_OPA_COVER, 0);
    lv_screen_load(background);
    lv_refr_now(display);
    return pause_ink;
}
