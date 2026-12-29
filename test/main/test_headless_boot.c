#include <stdlib.h>
#include <string.h>

#include "unity.h"
#include "heartbeat_render.h"
#include "lvgl.h"
#include "esp_lvgl_port.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "../../main/global_state.h"
#include "../../main/display_driver.h"
#include "../../main/display_heartbeat.h"
#include "../../main/nvs_config.h"
#include "../../main/pool.h"

typedef enum {
    DISPLAY_WORKS,
    PANEL_INIT_FAILS,
    DISPLAY_REGISTRATION_FAILS,
    DISPLAY_POWER_ON_FAILS,
} DisplayOutcome;

static GlobalState fixture;
static const char * configured_display;
static DisplayOutcome display_outcome;
static int64_t headless_time_us;
static int lock_depth;
static void (*before_lock)(void);
static int panel, panel_io;
static lv_display_t * registered_display;
static bool panel_deleted, panel_io_deleted;

static int64_t headless_get_time(void)
{
    return headless_time_us;
}

static bool headless_get_bool(NvsConfigKey key)
{
    TEST_ASSERT_EQUAL(NVS_CONFIG_OTA_BUTTON_REQUIRED, key);
    return true;
}

static char * headless_get_string(NvsConfigKey key)
{
    TEST_ASSERT_EQUAL(NVS_CONFIG_DISPLAY, key);
    return configured_display ? strdup(configured_display) : NULL;
}

static uint16_t headless_get_u16(NvsConfigKey key)
{
    if (key == NVS_CONFIG_DISPLAY_HEARTBEAT) return HEARTBEAT_DEFAULT;
    if (key == NVS_CONFIG_HEARTBEAT_FPS) return 0;
    if (key == NVS_CONFIG_HEARTBEAT_SPEED) return 1;
    TEST_ASSERT_EQUAL(NVS_CONFIG_ROTATION, key);
    return 0;
}

static int32_t headless_get_i32(NvsConfigKey key)
{
    TEST_ASSERT_EQUAL(NVS_CONFIG_DISPLAY_TIMEOUT, key);
    return -1;
}

static esp_err_t headless_get_rssi(int8_t * rssi)
{
    *rssi = -60;
    return ESP_OK;
}

static PoolSession * headless_active_session(GlobalState * state)
{
    return NULL;
}

static esp_err_t headless_lvgl_init(const lvgl_port_cfg_t * config)
{
    lv_init();
    return ESP_OK;
}

static bool headless_lvgl_lock(uint32_t timeout_ms)
{
    if (before_lock) {
        void (*callback)(void) = before_lock;
        before_lock = NULL;
        callback();
    }
    lock_depth++;
    return true;
}

static void headless_lvgl_unlock(void)
{
    TEST_ASSERT_GREATER_THAN_INT(0, lock_depth);
    lock_depth--;
}

static esp_err_t headless_panel_init(GlobalState * state, esp_lcd_panel_io_handle_t * io,
                                    esp_lcd_panel_handle_t * handle, lvgl_port_display_cfg_t * config)
{
    if (display_outcome == PANEL_INIT_FAILS) {
        return ESP_ERR_INVALID_RESPONSE;
    }
    *io = (esp_lcd_panel_io_handle_t)&panel_io;
    *handle = (esp_lcd_panel_handle_t)&panel;
    *config = (lvgl_port_display_cfg_t){
        .io_handle = *io,
        .panel_handle = *handle,
        .hres = state->DISPLAY_CONFIG.h_res,
        .vres = state->DISPLAY_CONFIG.v_res,
    };
    return ESP_OK;
}

static lv_display_t * headless_add_display(const lvgl_port_display_cfg_t * config)
{
    if (display_outcome == DISPLAY_REGISTRATION_FAILS) {
        return NULL;
    }
    registered_display = lv_display_create(config->hres, config->vres);
    TEST_ASSERT_NOT_NULL(registered_display);
    return registered_display;
}

static esp_err_t headless_panel_power(bool enable, esp_lcd_panel_handle_t handle)
{
    TEST_ASSERT_EQUAL_PTR(&panel, handle);
    return enable && display_outcome == DISPLAY_POWER_ON_FAILS ? ESP_ERR_INVALID_RESPONSE : ESP_OK;
}

static esp_err_t headless_remove_display(lv_display_t * display)
{
    TEST_ASSERT_EQUAL_PTR(registered_display, display);
    TEST_ASSERT_GREATER_THAN_INT(0, lock_depth);
    lv_display_delete(display);
    registered_display = NULL;
    return ESP_OK;
}

static esp_err_t headless_delete_panel(esp_lcd_panel_handle_t handle)
{
    TEST_ASSERT_EQUAL_PTR(&panel, handle);
    TEST_ASSERT_NULL(registered_display);
    panel_deleted = true;
    return ESP_OK;
}

static esp_err_t headless_delete_panel_io(esp_lcd_panel_io_handle_t handle)
{
    TEST_ASSERT_EQUAL_PTR(&panel_io, handle);
    TEST_ASSERT_TRUE(panel_deleted);
    panel_io_deleted = true;
    return ESP_OK;
}

static esp_err_t headless_gpio_config(const gpio_config_t * config)
{
    return ESP_OK;
}

static esp_err_t headless_add_gpio_handler(gpio_num_t gpio, gpio_isr_t handler, void * arg)
{
    return ESP_OK;
}

const DisplayDriver display_oled_driver = {
    .init_panel = headless_panel_init,
    .set_power = headless_panel_power,
};
const DisplayDriver display_st7789_driver = {0};

// The startup test creates real screen objects without rendering their artwork.
const lv_img_dsc_t bitaxe_logo = {0};
const lv_img_dsc_t bitaxe_logo_large = {0};
const lv_img_dsc_t osmu_logo = {0};
const lv_img_dsc_t identify_text = {0};
const lv_img_dsc_t bitaxe_background = {0};
const lv_font_t ui_font_DigitalNumbers16 = {0};
const lv_font_t ui_font_DigitalNumbers28 = {0};
const lv_font_t ui_font_OpenSansBold13 = {0};
const lv_font_t ui_font_OpenSansBold14 = {0};
const lv_font_t ui_font_AngelWish40 = {0};

#define ota_security_unlock_from_button headless_unlock_from_button
#define ota_security_lock headless_lock
#define ota_security_remaining_seconds headless_remaining_seconds
#define ota_security_is_update_allowed headless_is_update_allowed
#define esp_timer_get_time headless_get_time
#define nvs_config_get_bool headless_get_bool
#include "../../main/ota_security.c"
#undef esp_timer_get_time
#undef nvs_config_get_bool

#define lvgl_port_lock headless_lvgl_lock
#define lvgl_port_unlock headless_lvgl_unlock
#define lvgl_port_init headless_lvgl_init
#define lvgl_port_add_disp headless_add_display
#define lvgl_port_remove_disp headless_remove_display
#define esp_lcd_panel_del headless_delete_panel
#define esp_lcd_panel_io_del headless_delete_panel_io
#define nvs_config_get_string headless_get_string
#define nvs_config_get_u16 headless_get_u16
#define TAG headless_display_tag
#include "../../main/display.c"
#undef TAG
#define nvs_config_get_i32 headless_get_i32
#define get_wifi_current_rssi headless_get_rssi
#define POOL_get_active_session headless_active_session
#define TAG headless_screen_tag
#define esp_timer_get_time headless_get_time
#include "../../main/display_heartbeat.c"
#undef esp_timer_get_time
#include "../../main/screen.c"
#undef TAG
#undef POOL_get_active_session
#define gpio_config headless_gpio_config
#define gpio_isr_handler_add headless_add_gpio_handler
#define TAG headless_input_tag
#define CONFIG_GPIO_BUTTON_BOOT 0
#include "../../main/input.c"
#undef TAG
#undef gpio_isr_handler_add
#undef gpio_config

static void start_fixture(const char * display, DisplayOutcome outcome)
{
    memset(&fixture, 0, sizeof(fixture));
    fixture.SYSTEM_MODULE.ssid = "test";
    strcpy(fixture.SYSTEM_MODULE.ap_ssid, "bitaxe-test");
    fixture.DEVICE_CONFIG.family.name = "Gamma";
    fixture.DEVICE_CONFIG.board_version = "601";
    configured_display = display;
    display_outcome = outcome;
    headless_time_us = 0;
    headless_lock();
    TEST_ASSERT_EQUAL(ESP_OK, display_init(&fixture));
    TEST_ASSERT_NOT_NULL(lv_display_get_default());
    TEST_ASSERT_EQUAL(ESP_OK, input_init(screen_button_press, NULL));
    TEST_ASSERT_NOT_NULL(lv_indev_get_next(NULL));
    TEST_ASSERT_FALSE(headless_is_update_allowed());
}

static void end_fixture(void)
{
    TEST_ASSERT_EQUAL_INT(0, lock_depth);
    lv_deinit();
    GLOBAL_STATE = NULL;
    memset(screens, 0, sizeof(screens));
    registered_display = NULL;
    panel_deleted = false;
    panel_io_deleted = false;
    active_panel = NULL;
    active_driver = NULL;
    display_state_on = false;
}

static void press_boot(void)
{
    lv_indev_t * input = lv_indev_get_next(NULL);
    button_state = LV_INDEV_STATE_PRESSED;
    lv_indev_read(input);
    lv_tick_inc(50);
    button_state = LV_INDEV_STATE_RELEASED;
    lv_indev_read(input);
}

static void check_headless_boot(const char * display, DisplayOutcome outcome)
{
    start_fixture(display, outcome);
    TEST_ASSERT_EQUAL(NONE, fixture.DISPLAY_CONFIG.display);
    TEST_ASSERT_FALSE(fixture.SYSTEM_MODULE.is_screen_active);
    lv_display_t * virtual_display = lv_display_get_default();
    TEST_ASSERT_EQUAL_INT(1, lv_display_get_horizontal_resolution(virtual_display));
    TEST_ASSERT_EQUAL_INT(1, lv_display_get_vertical_resolution(virtual_display));
    TEST_ASSERT_NULL(lv_display_get_next(virtual_display));
    if (outcome == DISPLAY_REGISTRATION_FAILS || outcome == DISPLAY_POWER_ON_FAILS) {
        TEST_ASSERT_TRUE(panel_deleted);
        TEST_ASSERT_TRUE(panel_io_deleted);
    }

    TEST_ASSERT_EQUAL(ESP_OK, screen_start(&fixture));
    press_boot();
    TEST_ASSERT_TRUE(headless_is_update_allowed());
    TEST_ASSERT_EQUAL_UINT32(120, headless_remaining_seconds());
    headless_time_us += 5000000;
    TEST_ASSERT_EQUAL_UINT32(115, headless_remaining_seconds());
    press_boot();
    TEST_ASSERT_EQUAL_UINT32(120, headless_remaining_seconds());
    end_fixture();
}

TEST_CASE("BOOT unlock remains responsive with display NONE", "[ota_security]")
{
    check_headless_boot("NONE", DISPLAY_WORKS);
}

TEST_CASE("BOOT unlock remains responsive with an unknown saved display", "[ota_security]")
{
    check_headless_boot("unknown-display", DISPLAY_WORKS);
}

TEST_CASE("BOOT unlock remains responsive with a missing saved display", "[ota_security]")
{
    check_headless_boot(NULL, DISPLAY_WORKS);
}

TEST_CASE("BOOT unlock does not require a registered navigation callback", "[ota_security]")
{
    start_fixture("NONE", DISPLAY_WORKS);
    button_short_clicked_fn = NULL;
    press_boot();
    TEST_ASSERT_TRUE(headless_is_update_allowed());
    TEST_ASSERT_EQUAL_UINT32(120, headless_remaining_seconds());
    end_fixture();
}

TEST_CASE("BOOT unlock remains responsive after panel initialization fails", "[ota_security]")
{
    check_headless_boot(DEFAULT_DISPLAY, PANEL_INIT_FAILS);
}

TEST_CASE("BOOT unlock remains responsive after LVGL display registration fails", "[ota_security]")
{
    check_headless_boot(DEFAULT_DISPLAY, DISPLAY_REGISTRATION_FAILS);
}

TEST_CASE("BOOT unlock remains responsive after display power-on fails", "[ota_security]")
{
    check_headless_boot(DEFAULT_DISPLAY, DISPLAY_POWER_ON_FAILS);
}

static void press_boot_while_screen_start_waits(void)
{
    TEST_ASSERT_EQUAL_INT(0, lock_depth);
    TEST_ASSERT_NULL(screens[SCR_URLS]);
    TEST_ASSERT_NULL(GLOBAL_STATE);
    press_boot();
    TEST_ASSERT_TRUE(headless_is_update_allowed());
}

TEST_CASE("BOOT unlock works before screen startup acquires the LVGL lock", "[ota_security]")
{
    start_fixture(DEFAULT_DISPLAY, DISPLAY_WORKS);
    TEST_ASSERT_TRUE(fixture.SYSTEM_MODULE.is_screen_active);
    before_lock = press_boot_while_screen_start_waits;
    TEST_ASSERT_EQUAL(ESP_OK, screen_start(&fixture));
    TEST_ASSERT_NOT_NULL(screens[SCR_URLS]);
    TEST_ASSERT_TRUE(headless_is_update_allowed());

    headless_time_us += 5000000;
    lv_screen_load(screens[SCR_URLS]);
    press_boot();
    TEST_ASSERT_EQUAL_UINT32(120, headless_remaining_seconds());
    TEST_ASSERT_EQUAL_INT(delays_ms[SCR_STATS], current_screen_delay_ms);
    end_fixture();
}

TEST_CASE("heartbeat waits for both controls and flags a missing startup", "[heartbeat]")
{
    // Arrange
    const int64_t startup_due = 15000000;

    // Act and assert
    TEST_ASSERT_EQUAL(WAITING, health_at(1, startup_due, 0, 0));
    TEST_ASSERT_EQUAL(WAITING, health_at(1, startup_due, 2, 0));
    TEST_ASSERT_EQUAL(OVERDUE, health_at(startup_due, startup_due, 0, startup_due + 1));
}

TEST_CASE("paused heartbeat warns on either stalled control and recovers", "[heartbeat]")
{
    // Arrange
    start_fixture(DEFAULT_DISPLAY, DISPLAY_WORKS);
    TEST_ASSERT_EQUAL(ESP_OK, screen_start(&fixture));
    fixture.SYSTEM_MODULE.mining_paused = true;
    fixture.SYSTEM_MODULE.is_connected = true;
    fixture.SYSTEM_MODULE.pools[0].url = "test";
    lv_label_set_text(connection_wifi_status_label, "");
    lv_screen_load(screens[SCR_STATS]);
    heartbeat_note_fan();
    heartbeat_note_power(HEARTBEAT_POLL_MS);

    // Act and assert
    screen_update_cb(NULL);
    TEST_ASSERT_FALSE(lv_obj_has_flag(indicator, LV_OBJ_FLAG_HIDDEN));
    TEST_ASSERT_EQUAL_STRING("▐▐", lv_label_get_text(notification_label));
    int ink = rendered_pause_ink(notification_label);
    lv_screen_load(screens[SCR_STATS]);
    TEST_ASSERT_EQUAL(HEARTBEAT_WAVE, active_style);
    TEST_ASSERT_EQUAL_UINT32(33, period_ms);
    headless_time_us += 3000000;
    heartbeat_note_fan();
    screen_update_cb(NULL);
    TEST_ASSERT_EQUAL_PTR(warning, frame);
    headless_time_us += 3000000;
    heartbeat_note_power(HEARTBEAT_POLL_MS);
    screen_update_cb(NULL);
    TEST_ASSERT_EQUAL_PTR(warning, frame);
    heartbeat_note_fan();
    screen_update_cb(NULL);
    TEST_ASSERT_EQUAL_PTR(animated, frame);
    end_fixture();
    TEST_ASSERT_EQUAL_INT(48, ink);
}

TEST_CASE("power ramps and cooling have bounded grace", "[heartbeat]")
{
    // Arrange
    headless_time_us = 0;
    heartbeat_note_power(HEARTBEAT_TRANSITION_MS);

    // Act and assert
    TEST_ASSERT_EQUAL(HEALTHY, health_at(25000000, 0, power_due_us, 31000000));
    TEST_ASSERT_EQUAL(OVERDUE, health_at(30000000, 0, power_due_us, 31000000));
    heartbeat_note_power(HEARTBEAT_COOLING_MS);
    TEST_ASSERT_EQUAL(HEALTHY, health_at(5000000, 0, power_due_us, 9000000));
    TEST_ASSERT_EQUAL(OVERDUE, health_at(8000000, 0, power_due_us, 9000000));
}

TEST_CASE("sleep, self-test and Off suppress the heartbeat even during a warning", "[heartbeat]")
{
    // Arrange
    start_fixture(DEFAULT_DISPLAY, DISPLAY_WORKS);
    TEST_ASSERT_EQUAL(ESP_OK, screen_start(&fixture));
    headless_time_us = 60000000;

    // Act and assert
    heartbeat_update(HEARTBEAT_SPINNER, true, false, 0);
    TEST_ASSERT_EQUAL_PTR(warning, frame);
    heartbeat_update(HEARTBEAT_SPINNER, false, false, 0);
    TEST_ASSERT_TRUE(lv_obj_has_flag(indicator, LV_OBJ_FLAG_HIDDEN));
    heartbeat_update(HEARTBEAT_SPINNER, true, true, 0);
    TEST_ASSERT_TRUE(lv_obj_has_flag(indicator, LV_OBJ_FLAG_HIDDEN));
    heartbeat_update(HEARTBEAT_OFF, true, false, 0);
    TEST_ASSERT_TRUE(lv_obj_has_flag(indicator, LV_OBJ_FLAG_HIDDEN));
    TEST_ASSERT_TRUE(lv_timer_get_paused(animation_timer));
    heartbeat_update(HEARTBEAT_PULSE, true, false, 0);
    TEST_ASSERT_FALSE(lv_obj_has_flag(indicator, LV_OBJ_FLAG_HIDDEN));
    end_fixture();
}

static uint8_t rendered_corner[8];

static void capture_heartbeat(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    // I1 buffers have an eight-byte palette, followed by 16 bytes per row.
    for (int y = 0; y < 8; ++y) {
        rendered_corner[y] = ~pixels[8 + 16 * y + 15];
    }
    lv_display_flush_ready(display);
}

TEST_CASE("all heartbeat styles animate in a real monochrome LVGL frame", "[heartbeat]")
{
    // Arrange
    static uint8_t buffer[8 + 32 * 16] __attribute__((aligned(4)));
    lv_init();
    lv_display_t *display = lv_display_create(128, 32);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_I1);
    lv_display_set_buffers(display, buffer, NULL, sizeof(buffer), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, capture_heartbeat);
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_white(), 0);
    headless_time_us = 0;
    heartbeat_create();
    heartbeat_set_timing(0, HEARTBEAT_NORMAL, true);

    // Act and assert
    const uint8_t blank[8] = {0};
    for (unsigned style = HEARTBEAT_SPINNER; style <= HEARTBEAT_LAST; ++style) {
        uint8_t previous[8] = {0};
        heartbeat_note_fan();
        heartbeat_note_power(HEARTBEAT_POLL_MS);
        for (int step = 0; step < 4; ++step) {
            heartbeat_update(style, true, false, 0);
            lv_timer_handler();
            lv_refr_now(display);
            TEST_ASSERT_NOT_EQUAL(0, memcmp(blank, rendered_corner, 8));
            TEST_ASSERT_NOT_EQUAL(0, memcmp(previous, rendered_corner, 8));
            TEST_ASSERT_EQUAL_UINT8_ARRAY(frame, rendered_corner, 8);
            memcpy(previous, rendered_corner, 8);
            headless_time_us += 400000;
            lv_tick_inc(400);
        }
    }
    // The animation timer must change pixels between two 500 ms health checks.
    heartbeat_update(HEARTBEAT_SPINNER, true, false, 0);
    glyph_t initial;
    memcpy(initial, frame, sizeof(initial));
    lv_tick_inc(132);
    headless_time_us += 132000;
    lv_timer_handler();
    TEST_ASSERT_NOT_EQUAL(0, memcmp(frame, initial, sizeof(initial)));
    heartbeat_update(HEARTBEAT_SPINNER, true, false, 34);
    lv_refr_now(display);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(blank, rendered_corner, 8);
    heartbeat_update(HEARTBEAT_SPINNER, true, false, 0);
    lv_refr_now(display);
    heartbeat_update(HEARTBEAT_OFF, true, false, 0);
    lv_refr_now(display);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(blank, rendered_corner, 8);
    lv_deinit();
}

TEST_CASE("compact setup keeps the heartbeat between Wi-Fi text and the QR code", "[heartbeat]")
{
    // Arrange
    start_fixture(DEFAULT_DISPLAY, DISPLAY_WORKS);
    TEST_ASSERT_EQUAL(ESP_OK, screen_start(&fixture));
    lv_screen_load(screens[SCR_CONNECTION]);

    // Act
    screen_update_cb(NULL);
    lv_obj_update_layout(screens[SCR_CONNECTION]);
    lv_obj_update_layout(lv_layer_top());
    lv_area_t text, beat, qr;
    lv_obj_get_coords(lv_obj_get_child(screens[SCR_CONNECTION], 0), &text);
    lv_obj_get_coords(indicator, &beat);
    lv_obj_get_coords(lv_obj_get_child(screens[SCR_CONNECTION], 1), &qr);
    end_fixture();

    // Assert
    TEST_ASSERT_LESS_THAN_INT(beat.x1, text.x2);
    TEST_ASSERT_LESS_THAN_INT(qr.x1, beat.x2);
}

TEST_CASE("large displays use a double-size heartbeat", "[heartbeat]")
{
    // Arrange
    lv_init();
    lv_display_create(320, 170);
    heartbeat_create();

    // Act
    int32_t gap = heartbeat_update(HEARTBEAT_BREATHING, true, false, 0);
    lv_obj_update_layout(lv_layer_top());
    lv_area_t beat;
    lv_obj_get_coords(indicator, &beat);
    lv_deinit();

    // Assert
    TEST_ASSERT_EQUAL_INT(16, lv_area_get_width(&beat));
    TEST_ASSERT_EQUAL_INT(16, lv_area_get_height(&beat));
    TEST_ASSERT_EQUAL_INT(17, gap);
    TEST_ASSERT_EQUAL_INT(319, beat.x2);
}

TEST_CASE("heartbeat cadence follows the display and explicit overrides", "[heartbeat]")
{
    // Arrange
    lv_init();
    lv_display_create(128, 32);
    heartbeat_create();

    // Act and assert
    heartbeat_set_timing(0, HEARTBEAT_NORMAL, false);
    TEST_ASSERT_EQUAL_UINT32(100, period_ms);
    heartbeat_set_timing(0, HEARTBEAT_NORMAL, true);
    TEST_ASSERT_EQUAL_UINT32(33, period_ms);
    const uint16_t rates[] = {2, 5, 10, 15, 20, 30};
    for (size_t i = 0; i < sizeof(rates) / sizeof(rates[0]); i++) {
        TEST_ASSERT_TRUE(heartbeat_valid_fps(rates[i]));
        heartbeat_set_timing(rates[i], HEARTBEAT_NORMAL, true);
        TEST_ASSERT_EQUAL_UINT32(1000 / rates[i], period_ms);
        TEST_ASSERT_EQUAL_UINT32(1600000, cycle_us);
    }
    TEST_ASSERT_FALSE(heartbeat_valid_fps(-1));
    TEST_ASSERT_FALSE(heartbeat_valid_fps(25));
    TEST_ASSERT_FALSE(heartbeat_valid_fps(31));
    heartbeat_set_timing(30, HEARTBEAT_SLOW, true);
    TEST_ASSERT_EQUAL_UINT32(2400000, cycle_us);
    heartbeat_set_timing(30, HEARTBEAT_FAST, true);
    TEST_ASSERT_EQUAL_UINT32(1000000, cycle_us);
    TEST_ASSERT_EQUAL_UINT32(33, period_ms);
    lv_deinit();
}

TEST_CASE("rate changes preserve elapsed motion and a stalled screen loop freezes it", "[heartbeat]")
{
    // Arrange
    lv_init();
    lv_display_create(128, 32);
    headless_time_us = 0;
    heartbeat_create();
    heartbeat_note_fan();
    heartbeat_note_power(HEARTBEAT_POLL_MS);
    heartbeat_set_timing(2, HEARTBEAT_NORMAL, true);
    heartbeat_update(HEARTBEAT_SPINNER, true, false, 0);

    // Act
    headless_time_us = 500000;
    animate(animation_timer);
    glyph_t before;
    memcpy(before, frame, sizeof(before));
    heartbeat_set_timing(30, HEARTBEAT_NORMAL, true);
    animate(animation_timer);

    // Assert
    TEST_ASSERT_EQUAL_UINT8_ARRAY(before, frame, 8);
    headless_time_us += 600000;
    animate(animation_timer);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(before, frame, 8);
    lv_deinit();
}

TEST_CASE("warning changes polarity every half second regardless of animation preferences", "[heartbeat]")
{
    // Arrange
    lv_init();
    lv_display_create(128, 32);
    headless_time_us = 60000000;
    heartbeat_create();
    heartbeat_note_power(HEARTBEAT_POLL_MS);
    headless_time_us += 4000000;

    // Act and assert
    for (int speed = HEARTBEAT_SLOW; speed <= HEARTBEAT_FAST; ++speed) {
        heartbeat_set_timing(speed ? 30 : 2, speed, true);
        heartbeat_update(HEARTBEAT_PULSE, true, false, 0);
        TEST_ASSERT_EQUAL_PTR(warning, frame);
        TEST_ASSERT_TRUE(lv_timer_get_paused(animation_timer));
        TEST_ASSERT_FALSE(warning_inverted);
        headless_time_us += 500000;
        heartbeat_update(HEARTBEAT_PULSE, true, false, 0);
        TEST_ASSERT_TRUE(warning_inverted);
        headless_time_us += 500000;
    }
    lv_deinit();
}
