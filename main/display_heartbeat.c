#include "display_heartbeat.h"
#include "heartbeat_pixels.h"

#include "esp_timer.h"
#include "lvgl.h"
#include <stdatomic.h>

// Absolute monotonic deadlines avoid relying on the screen timer keeping time.
// Neither task can renew the other's deadline.
static _Atomic int64_t power_due_us;
static _Atomic int64_t fan_due_us;

void heartbeat_note_power(heartbeat_interval_t interval)
{
    atomic_store(&power_due_us, esp_timer_get_time() + interval * 1000LL);
}

void heartbeat_note_fan(void)
{
    atomic_store(&fan_due_us, esp_timer_get_time() + HEARTBEAT_POLL_MS * 1000LL);
}

typedef enum
{
    WAITING,
    HEALTHY,
    OVERDUE
} heartbeat_health_t;

static heartbeat_health_t health_at(int64_t now, int64_t startup_due, int64_t power, int64_t fan)
{
    if (now >= (power ? power : startup_due) || now >= (fan ? fan : startup_due)) {
        return OVERDUE;
    }
    return power && fan ? HEALTHY : WAITING;
}

static const glyph_t waiting = {0, 0, 0, 0x3c, 0x3c, 0, 0, 0};
static const glyph_t warning = {0x18, 0x18, 0x18, 0x18, 0x18, 0, 0x18, 0x18};

static lv_obj_t * indicator;
static const uint8_t * frame;
static lv_timer_t * animation_timer;
static glyph_t animated;
static heartbeat_style_t active_style;
static int64_t last_check_us;
static int64_t cycle_start_us;
static uint32_t cycle_us;
static uint32_t period_ms;
static bool warning_inverted;
static int64_t startup_due_us;

static void animate(lv_timer_t * timer)
{
    int64_t now = esp_timer_get_time();
    // A fast timer must never give the impression a stalled screen loop is alive.
    if (now - last_check_us >= 1000000)
        return;
    glyph_t next;
    float progress = (float) ((now - cycle_start_us) % cycle_us) / cycle_us;
    heartbeat_pixels(next, active_style, progress);
    if (frame == animated && memcmp(next, animated, sizeof(next)) == 0)
        return;
    memcpy(animated, next, sizeof(next));
    frame = animated;
    lv_obj_invalidate(indicator);
}

void heartbeat_set_timing(uint16_t fps, uint16_t speed, bool partial)
{
    if (!fps || !heartbeat_valid_fps(fps))
        fps = partial ? 30 : 10;
    uint32_t period = 1000 / fps;
    if (period != period_ms) {
        period_ms = period;
        lv_timer_set_period(animation_timer, period_ms);
    }
    static const uint32_t durations[] = {2400000, 1600000, 1000000};
    uint32_t duration = durations[speed <= HEARTBEAT_FAST ? speed : HEARTBEAT_NORMAL];
    if (cycle_us != duration) {
        // Restart at a known phase, even at 2 FPS where opposite samples of a
        // breathing dot could otherwise land on the same radius every time.
        active_style = HEARTBEAT_OFF;
        cycle_us = duration;
    }
}

static void draw_frame(lv_event_t * event)
{
    lv_layer_t * layer = lv_event_get_layer(event);
    lv_area_t area;
    lv_obj_get_coords(indicator, &area);
    const int scale = lv_area_get_width(&area) / 8;
    // The monochrome port maps dark LVGL pixels to lit OLED pixels.
    const bool oled = lv_display_get_color_format(lv_obj_get_display(indicator)) == LV_COLOR_FORMAT_I1;
    const bool invert = oled != (frame == warning && warning_inverted);
    lv_draw_rect_dsc_t rect;
    lv_draw_rect_dsc_init(&rect);
    rect.bg_color = invert ? lv_color_white() : lv_color_black();
    lv_draw_rect(layer, &rect, &area);
    rect.bg_color = invert ? lv_color_black() : lv_color_white();
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 8; x++) {
            if (!(frame[y] & (0x80 >> x)))
                continue;
            // One LVGL draw operation per horizontal run, even on the larger panel.
            int left = area.x1 + x * scale;
            while (x < 7 && (frame[y] & (0x80 >> (x + 1))))
                ++x;
            int top = area.y1 + y * scale;
            lv_area_t run = {left, top, area.x1 + (x + 1) * scale - 1, top + scale - 1};
            lv_draw_rect(layer, &rect, &run);
        }
    }
}

void heartbeat_create(void)
{
    indicator = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(indicator);
    lv_obj_add_flag(indicator, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(indicator, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    int size = LV_VER_RES > 128 ? 16 : 8;
    lv_obj_set_size(indicator, size, size);
    lv_obj_align(indicator, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_event_cb(indicator, draw_frame, LV_EVENT_DRAW_MAIN, NULL);
    period_ms = 0;
    active_style = HEARTBEAT_OFF;
    frame = waiting;
    animation_timer = lv_timer_create(animate, 100, NULL);
    lv_timer_pause(animation_timer);
    heartbeat_set_timing(0, HEARTBEAT_NORMAL, false);
    startup_due_us = esp_timer_get_time() + 15000000;
}

int32_t heartbeat_update(uint16_t style, bool awake, bool self_test, int32_t right_inset)
{
    // Self-test owns the fan and deliberately stops power polling when done.
    if (!awake || self_test || style == HEARTBEAT_OFF || style > HEARTBEAT_LAST) {
        lv_timer_pause(animation_timer);
        active_style = HEARTBEAT_OFF;
        lv_obj_add_flag(indicator, LV_OBJ_FLAG_HIDDEN);
        return 0;
    }

    const int64_t power = atomic_load(&power_due_us);
    const int64_t fan = atomic_load(&fan_due_us);
    last_check_us = esp_timer_get_time();
    heartbeat_health_t health = health_at(last_check_us, startup_due_us, power, fan);
    lv_obj_remove_flag(indicator, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_x(indicator, -right_inset);
    if (health != HEALTHY) {
        lv_timer_pause(animation_timer);
        frame = health == WAITING ? waiting : warning;
        warning_inverted = (last_check_us / 500000) & 1;
        lv_obj_invalidate(indicator);
    } else if (active_style != style || lv_timer_get_paused(animation_timer)) {
        active_style = style;
        cycle_start_us = last_check_us;
        animate(animation_timer);
        lv_timer_reset(animation_timer);
        lv_timer_resume(animation_timer);
    }
    return lv_obj_get_style_width(indicator, LV_PART_MAIN) + 1;
}
