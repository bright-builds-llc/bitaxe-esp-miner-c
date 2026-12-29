#include "heartbeat_pixels.h"
#include "oled_changes.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                                                                           \
    do {                                                                                                                           \
        if (!(condition)) {                                                                                                        \
            fprintf(stderr, "line %d failed: %s\n", __LINE__, #condition);                                                         \
            exit(1);                                                                                                               \
        }                                                                                                                          \
    } while (0)

// Reconstruct panel RAM using each driver's actual addressing convention.
static int apply_window(uint8_t * ram, int width, int height, oled_window_t window, bool sh1107, bool swapped)
{
    if (!window.data)
        return 0;
    int left = swapped ? window.y1 : window.x1;
    int right = swapped ? window.y2 : window.x2;
    int top = swapped ? window.x1 : window.y1;
    int bottom = swapped ? window.x2 : window.y2;
    CHECK(0 <= left && left < right && right <= width);
    CHECK(0 <= top && top < bottom && bottom <= height && top % 8 == 0 && bottom % 8 == 0);
    int length = 0;
    for (int p = top / 8; p < bottom / 8; p++) {
        const uint8_t * source = window.data + (sh1107 ? p * right : length);
        memcpy(ram + p * width + left, source, right - left);
        length += right - left;
    }
    return length;
}

static void test_panel(int width, int height, bool sh1107, bool swapped)
{
    // Arrange
    oled_history_t history = {0};
    uint8_t image[2048] = {0}, ram[2048] = {0};
    int size = width * height / 8;

    // Act and assert each state transition, including a torn write.
    for (int step = 0; step < 8; step++) {
        if (step == 2)
            memset(image + size - 8, 0xff, 8);
        if (step == 3) {
            image[0] = 0x55;
            image[size - 1] = 0;
        }
        if (step == 4)
            image[width + 3] = 0x40;
        if (step == 5)
            image[width + 3] = 0;
        if (step == 6)
            history.valid = false; // Wake
        oled_window_t window = oled_changes(&history, image, width, height, sh1107, swapped);
        int sent = apply_window(ram, width, height, window, sh1107, swapped);
        const int expected[] = {size, 0, sh1107 ? width : 8, size, sh1107 ? width : 1, size, size, 0};
        CHECK(sent == expected[step]);
        CHECK(memcmp(ram, image, size) == 0);
        if (sent)
            oled_record_write(&history, image, size, step != 4);
        if (step == 4)
            ram[width + 3] ^= 0x80;
    }
}

static void test_animation(heartbeat_style_t style)
{
    // Arrange
    glyph_t previous = {0}, blank = {0};
    unsigned changes = 0;

    // Act
    for (int i = 0; i < 48; i++) {
        glyph_t frame;
        heartbeat_pixels(frame, style, i / 48.0f);
        CHECK(memcmp(frame, blank, 8) != 0);
        if (memcmp(frame, previous, 8) != 0)
            ++changes;
        memcpy(previous, frame, 8);
    }

    // Assert
    CHECK(changes > 4);
}

static void test_visible_strokes(void)
{
    // Arrange
    const unsigned minimum[] = {0, 18, 12, 8, 12, 20, 24, 24};
    for (unsigned style = HEARTBEAT_SPINNER; style <= HEARTBEAT_LAST; ++style) {
        for (int step = 0; step < 72; ++step) {
            // Act
            glyph_t frame;
            heartbeat_pixels(frame, style, step / 72.0f);
            unsigned ink = 0;
            for (int y = 0; y < 8; ++y)
                ink += __builtin_popcount(frame[y]);

            // Assert
            CHECK(ink >= minimum[style]);
            if (style == HEARTBEAT_GALAXY)
                CHECK(ink <= 34);
            if (style >= HEARTBEAT_WAVE)
                CHECK(ink < 48);
        }
    }
}

static void test_galaxy_arms(void)
{
    // Arrange
    for (int step = 0; step < 72; ++step) {
        glyph_t frame;
        // Act
        heartbeat_pixels(frame, HEARTBEAT_GALAXY, step / 72.0f);

        // Assert opposite arms and a solid center at every angle.
        CHECK((frame[3] & frame[4] & 0x18) == 0x18);
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x)
                CHECK(((frame[y] >> x) & 1) == ((frame[7 - y] >> (7 - x)) & 1));
        }
    }
}

int main(void)
{
    test_visible_strokes();
    test_galaxy_arms();
    for (int swap = 0; swap <= 1; swap++) {
        test_panel(128, 32, false, swap);
        test_panel(128, 64, false, swap);
        test_panel(64, 128, true, swap);
        test_panel(128, 128, true, swap);
    }
    for (int style = HEARTBEAT_SPINNER; style <= HEARTBEAT_LAST; style++)
        test_animation(style);
    return 0;
}
