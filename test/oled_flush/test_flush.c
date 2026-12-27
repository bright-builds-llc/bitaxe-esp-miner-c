#include "display_oled_flush.h"
#include <stdio.h>
#include <string.h>

static unsigned transfers;
static unsigned completions;
static unsigned failures;

static void blocking_write(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    transfers++;
    // ESP-IDF calls on_color_trans_done only after successful I2C color writes.
    if (transfers <= failures) return;
    completions++;
    lv_display_flush_ready(display);
}

int main(int argc, char **argv)
{
    // Arrange
    if (argc != 2) return 2;
    if (strcmp(argv[1], "missing") == 0) failures = 1;
    else if (strcmp(argv[1], "intermittent") == 0) failures = 12;
    else if (strcmp(argv[1], "success") != 0) return 2;
    lv_init();
    lv_display_t *display = lv_display_create(128, 64);
    static uint8_t first[2048], second[2048];
    lv_display_set_color_format(display, LV_COLOR_FORMAT_I1);
    lv_display_set_buffers(display, first, second, sizeof(first), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, blocking_write);
    oled_use_blocking_flush(display);

    // Act
    for (unsigned i = 0; i < failures + 3; i++) {
        lv_obj_invalidate(lv_display_get_screen_active(display));
        lv_refr_now(display);
    }

    // Assert
    printf("%u writes, %u callbacks, %u failed writes\n", transfers, completions, failures);
    return transfers != failures + 3 || completions != 3;
}
