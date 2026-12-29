#ifndef DISPLAY_OLED_FLUSH_H
#define DISPLAY_OLED_FLUSH_H

#include "lvgl.h"

static inline void oled_wait_for_flush(lv_display_t *display)
{
    // The blocking I2C write already returned. Skipped frames and errors have no completion interrupt.
    (void)display;
}

// LVGL clears its pending flag when this hook returns. Never install it on an asynchronous panel.
static inline void oled_use_blocking_flush(lv_display_t *display)
{
    lv_display_set_flush_wait_cb(display, oled_wait_for_flush);
}

#endif
