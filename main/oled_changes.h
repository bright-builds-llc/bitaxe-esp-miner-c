#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// The LVGL port gives the panel a complete native, page-major image. Keep the
// last successful transfer, independent of LVGL's alternating render buffers.
typedef struct
{
    uint8_t previous[128 * 128 / 8];
    bool valid;
} oled_history_t;

typedef struct
{
    int x1, y1, x2, y2; // Logical panel coordinates, exclusive ends.
    const uint8_t * data;
} oled_window_t;

/** Select a contiguous transfer from a physical image. NULL data means no change. */
static inline oled_window_t oled_changes(const oled_history_t * history, const uint8_t * image, int width, int height,
                                         bool absolute_pages, bool swap_xy)
{
    int first = 0;
    int end = width * (height / 8);
    if (history->valid) {
        while (first < end && history->previous[first] == image[first])
            ++first;
        if (first == end)
            return (oled_window_t) {0};
        while (history->previous[end - 1] == image[end - 1])
            --end;
    }

    int page = first / width;
    int last = (end - 1) / width;
    int left = 0;
    int right = width;
    // SSD takes a tightly packed rectangle. Multiple pages need full stride.
    // SH1107 indexes from the original frame using absolute page * x_end.
    if (!absolute_pages && page == last) {
        left = first % width;
        right = (end - 1) % width + 1;
    }
    const uint8_t * data = absolute_pages ? image : image + page * width + left;
    int top = page * 8;
    int bottom = (last + 1) * 8;
    if (swap_xy)
        return (oled_window_t) {top, left, bottom, right, data};
    return (oled_window_t) {left, top, right, bottom, data};
}

/** Any failure may have reached the panel partly. The next write must restore all pages. */
static inline void oled_record_write(oled_history_t * history, const uint8_t * image, size_t size, bool success)
{
    history->valid = success;
    if (success)
        memcpy(history->previous, image, size);
}
