#pragma once

#include <stdbool.h>
#include <stdint.h>

// Persisted values shared with AxeOS and the system API.
typedef enum
{
    HEARTBEAT_OFF = 0,
    HEARTBEAT_SPINNER = 1,
    HEARTBEAT_BREATHING = 2,
    HEARTBEAT_TRAVELING = 3,
    HEARTBEAT_PULSE = 4,
    HEARTBEAT_WAVE = 5,
    HEARTBEAT_SPIRAL = 6,
    HEARTBEAT_GALAXY = 7,
    HEARTBEAT_LAST = HEARTBEAT_GALAXY,
} heartbeat_style_t;

#define HEARTBEAT_DEFAULT HEARTBEAT_SPINNER

typedef enum
{
    HEARTBEAT_SLOW = 0,
    HEARTBEAT_NORMAL = 1,
    HEARTBEAT_FAST = 2,
} heartbeat_speed_t;

/** Zero selects the display's automatic rate. */
static inline bool heartbeat_valid_fps(int fps)
{
    return fps == 0 || fps == 2 || fps == 5 || fps == 10 || fps == 15 || fps == 20 || fps == 30;
}

/** Change animation cadence without changing the system health deadlines. */
void heartbeat_set_timing(uint16_t fps, uint16_t speed, bool partial);

// Only the power task may extend its deadline. Ramps can take many seconds.
typedef enum
{
    HEARTBEAT_POLL_MS = 3000,
    HEARTBEAT_COOLING_MS = 8000,
    HEARTBEAT_TRANSITION_MS = 30000,
} heartbeat_interval_t;

/** Report progress from the power or fan task, including during a mining pause. */
void heartbeat_note_power(heartbeat_interval_t interval);
void heartbeat_note_fan(void);

/** Create and update the shared overlay from the LVGL thread or under its lock. */
void heartbeat_create(void);
/** Return the horizontal space to reserve beside other notifications, zero when hidden. */
int32_t heartbeat_update(uint16_t style, bool awake, bool self_test, int32_t right_inset);
