#pragma once

#include "display_heartbeat.h"
#include <math.h>
#include <string.h>

// A monochrome tile. Row zero is the top and bit 7 is the left edge.
typedef uint8_t glyph_t[8];

static inline void set_pixel(glyph_t pixels, unsigned x, unsigned y)
{
    if (x < 8 && y < 8)
        pixels[y] |= 0x80u >> x;
}

// Squared radii keep the inner pixel loop free of square roots.
static const float heartbeat_stroke_sq = 1.06f;
static const float galaxy_arm_stroke_sq = 0.405f;

static inline void heartbeat_brush(glyph_t pixels, float x, float y, float radius_sq)
{
    int cx = lroundf(x), cy = lroundf(y);
    for (int j = cy - 1; j <= cy + 1; j++) {
        for (int i = cx - 1; i <= cx + 1; i++) {
            float dx = i - x, dy = j - y;
            if (dx * dx + dy * dy <= radius_sq)
                set_pixel(pixels, i, j);
        }
    }
}

typedef struct
{
    float x, y;
} heartbeat_point_t;

static inline void heartbeat_spiral(glyph_t pixels, bool galaxy, float angle)
{
    // Centerline samples in tile coordinates relative to the middle. Leave a
    // straight section at the core of the two-arm spiral for the bar.
    static const heartbeat_point_t spiral[] = {
        {0, 0},         {0.7f, 0},      {1.2f, -0.6f}, {1.2f, -1.3f}, {0.7f, -2},   {0, -2.4f},    {-0.8f, -2.4f},
        {-1.6f, -2.2f}, {-2.3f, -1.7f}, {-2.8f, -1},   {-3, -0.2f},   {-3, 0.6f},   {-2.7f, 1.4f}, {-2.2f, 2.1f},
        {-1.5f, 2.7f},  {-0.7f, 3},     {0.1f, 3.2f},  {1, 3.1f},     {1.8f, 2.8f}, {2.5f, 2.2f},  {3, 1.5f}};
    static const heartbeat_point_t arm[] = {{0, 0},        {0.8f, 0},     {1.6f, 0}, {2.4f, 0},     {3, -0.6f},  {3, -1.4f},
                                            {2.5f, -2.1f}, {1.8f, -2.7f}, {1, -3},   {0.2f, -3.1f}, {-0.6f, -3}, {-1.4f, -2.8f}};
    const heartbeat_point_t * path = galaxy ? arm : spiral;
    size_t count = galaxy ? sizeof(arm) / sizeof(*arm) : sizeof(spiral) / sizeof(*spiral);
    float c = cosf(angle), s = sinf(angle);
    for (size_t i = 0; i < count; ++i) {
        float x = path[i].x * c - path[i].y * s;
        float y = path[i].x * s + path[i].y * c;
        // In the unrotated path only the central bar lies on the horizontal axis.
        float radius_sq = galaxy && path[i].y != 0.0f ? galaxy_arm_stroke_sq : heartbeat_stroke_sq;
        heartbeat_brush(pixels, 3.5f + x, 3.5f + y, radius_sq);
        if (galaxy)
            heartbeat_brush(pixels, 3.5f - x, 3.5f - y, radius_sq);
    }
}

/** Draw a single cycle at a normalized time in [0, 1), independent of frame rate. */
static inline void heartbeat_pixels(glyph_t pixels, heartbeat_style_t style, float progress)
{
    const float tau = 6.28318530718f;
    memset(pixels, 0, sizeof(glyph_t));
    if (style == HEARTBEAT_SPIRAL || style == HEARTBEAT_GALAXY) {
        // Opposing arms repeat after half a turn. A full turn would alias at 2 FPS.
        bool galaxy = style == HEARTBEAT_GALAXY;
        heartbeat_spiral(pixels, galaxy, progress * tau * (galaxy ? 0.5f : 1.0f));
        return;
    }
    if (style == HEARTBEAT_WAVE) {
        for (int i = 0; i <= 24; ++i) {
            float t = i / 24.0f;
            heartbeat_brush(pixels, 7 * t, 3.5f + 2.6f * sinf(tau * (t - progress)), heartbeat_stroke_sq);
        }
        return;
    }
    if (style == HEARTBEAT_SPINNER) {
        float sine = sinf(progress * tau * 0.5f);
        float cosine = cosf(progress * tau * 0.5f);
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                float dx = x - 3.5f;
                float dy = y - 3.5f;
                if (dx * dx + dy * dy <= 14 && fabsf(dx * cosine + dy * sine) <= 1.5f)
                    set_pixel(pixels, x, y);
            }
        }
        return;
    }
    if (style == HEARTBEAT_TRAVELING) {
        int left = (int) (progress * 6);
        for (int y = 2; y <= 5; ++y)
            pixels[y] = (y == 2 || y == 5 ? 0x40 : 0xe0) >> left;
        return;
    }

    float rise = 0.5f - 0.5f * cosf(progress * tau);
    if (style == HEARTBEAT_BREATHING) {
        float radius = 1.7f + 2.3f * rise;
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                float dx = x - 3.5f;
                float dy = y - 3.5f;
                if (dx * dx + dy * dy <= radius * radius)
                    set_pixel(pixels, x, y);
            }
        }
    } else if (style == HEARTBEAT_PULSE) {
        int height = 2 + (int) (6 * rise + 0.5f);
        for (int y = 8 - height; y < 8; ++y)
            pixels[y] = 0x7e;
    }
}
