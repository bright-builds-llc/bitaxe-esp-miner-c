#include <stdlib.h>
#include <string.h>

#include "unity.h"
#include "bwg/bwg_mining.h"
#include "bwg/bwg_local_guard.h"
#include "bwg/bwg_owner_watchdog.h"
#include "bwg/bwg_preparation.h"
#include "bwg/bwg_relay.h"
#include "bwg/bwg_stop.h"
#include "nvs_config.h"
#include "stratum_task.h"

#define TAG gate_tag
#define now_ms gate_now_ms
#define s_global_state gate_state
#include "../../main/bwg/bwg_gate.c"
#undef TAG
#undef now_ms
#undef s_global_state

static GlobalState *fixture;

static void reset_sessions(GlobalState *state)
{
    memset(state->SYSTEM_MODULE.pool_sessions, 0, sizeof(state->SYSTEM_MODULE.pool_sessions));
    state->SYSTEM_MODULE.pools_unavailable = false;
}

static void confirm_stop(void)
{
    TEST_ASSERT_FALSE(bwg_revocation_admit_work());
    TEST_ASSERT_FALSE(bwg_revocation_admit_share());
    bwg_revocation_note_stop_started();
    fixture->ASIC_initalized = false;
    bwg_revocation_note_stopped();
}

// Supply the power task's completion and the pool's first job at the owner's wait points.
static void advance_tasks(void)
{
    if (bwg_revocation_snapshot().state == BWG_AUTHORITY_STOPPING) {
        confirm_stop();
        return;
    }
    TEST_ASSERT_EQUAL(BWG_AUTHORITY_LEASED, bwg_revocation_snapshot().state);
    TEST_ASSERT_TRUE(bwg_revocation_admit_work());
    fixture->ASIC_initalized = true;
    fixture->SYSTEM_MODULE.pool_sessions[0].work_received++;
    bwg_mining_note_sample(&(bwg_safety_sample_t){
        .input_volts = 5, .power_watts = 12, .chip_celsius = 40, .regulator_celsius = 45, .fan_rpm = 3000,
    });
}

// The real mining shell runs without NVS, network connections, or a physical ASIC.
#define nvs_config_get_float(key) 485.0f
#define nvs_config_get_u16(key) 1200
#define bwg_tls_required() true
#define bwg_tls_time_ready() true
#define bwg_local_guard_backing_off() false
#define bwg_preparation_started(step) ((void)0)
#define bwg_preparation_completed(step) ((void)0)
#define bwg_preparation_failed(step, failure) ((void)0)
#define bwg_stop_reset() ((void)0)
#define bwg_owner_watchdog_feed() advance_tasks()
#define stratum_notify_pool_selection_changed reset_sessions
#include "../../main/bwg/bwg_mining.c"

static void start_local(const char *model, bool paused)
{
    fixture = calloc(1, sizeof(*fixture));
    TEST_ASSERT_NOT_NULL(fixture);
    fixture->DEVICE_CONFIG.board_model = model;
    fixture->DEVICE_CONFIG.power_consumption_target = 25;
    fixture->ASIC_initalized = !paused;
    SystemModule *system = &fixture->SYSTEM_MODULE;
    system->mining_paused = paused;
    system->pools[0] = (PoolConfig){.url = "local.invalid", .port = 3333};
    system->pools[1] = (PoolConfig){.url = "fallback.invalid", .port = 3334};
    bwg_mining_init(fixture);
    TEST_ASSERT_EQUAL_STRING(paused ? "paused" : "active", bwg_mining_activity(fixture));
    if (!paused) {
        TEST_ASSERT_TRUE(bwg_revocation_admit_work());
        TEST_ASSERT_TRUE(bwg_revocation_admit_share());
    }
}

static void check_handback(const char *model, bool paused, bwg_stop_reason_t reason)
{
    // Arrange
    start_local(model, paused);
    SystemModule *system = &fixture->SYSTEM_MODULE;
    const bwg_lease_pool_t lease = {
        .host = "lease.invalid", .port = 443, .tls = true, .username = "test", .password = "test",
    };

    // Act
    bwg_revocation_revoke(BWG_STOP_REASON_LOCAL_HANDOVER);
    confirm_stop();
    TEST_ASSERT_TRUE(bwg_mining_start(&lease, 60000, 0));
    TEST_ASSERT_FALSE(system->mining_paused);
    TEST_ASSERT_EQUAL_STRING("active", bwg_mining_activity(fixture));
    TEST_ASSERT_EQUAL_STRING("lease.invalid", bwg_mining_pool_or(&system->pools[0])->url);
    TEST_ASSERT_TRUE(bwg_revocation_admit_share());
    TEST_ASSERT_TRUE(bwg_mining_safe_stop(reason));
    TEST_ASSERT_FALSE(bwg_mining_lease_pool_active());
    TEST_ASSERT_EQUAL(BWG_AUTHORITY_STOPPED, bwg_revocation_snapshot().state);
    bwg_link_presence_note_activity(&s_presence, 1000);
    link_release_when_quiet(1000 + BWG_LINK_QUIET_MS - 1);
    TEST_ASSERT_EQUAL(BWG_AUTHORITY_STOPPED, bwg_revocation_snapshot().state);
    link_release_when_quiet(1000 + BWG_LINK_QUIET_MS);

    // Assert
    TEST_ASSERT_EQUAL(BWG_AUTHORITY_LOCAL, bwg_revocation_snapshot().state);
    TEST_ASSERT_EQUAL(reason, bwg_revocation_snapshot().lease_reason);
    TEST_ASSERT_EQUAL_PTR(&system->pools[0], bwg_mining_pool_or(&system->pools[0]));
    TEST_ASSERT_EQUAL_STRING("local.invalid", system->pools[0].url);
    TEST_ASSERT_EQUAL_STRING("fallback.invalid", system->pools[1].url);
    TEST_ASSERT_EQUAL(0, system->pool_sessions[0].work_received);
    TEST_ASSERT_EQUAL(paused, system->mining_paused);
    TEST_ASSERT_EQUAL(paused, bwg_mining_local_is_stopped());
    TEST_ASSERT_EQUAL_STRING(paused ? "paused" : "active", bwg_mining_activity(fixture));
    if (!paused) {
        TEST_ASSERT_TRUE(bwg_revocation_admit_work());
        TEST_ASSERT_TRUE(bwg_revocation_admit_share());
        TEST_ASSERT_EQUAL(1, bwg_revocation_snapshot().admitted_work);
        TEST_ASSERT_EQUAL(1, bwg_revocation_snapshot().admitted_shares);
    }
    bwg_mining_init(NULL);
    free(fixture);
    fixture = NULL;
}

static void check_stop_reasons(bool paused)
{
    check_handback("205", paused, BWG_STOP_REASON_LEASE_EXPIRED);
    check_handback("601", paused, BWG_STOP_REASON_LEASE_EXPIRED);
    check_handback("205", paused, BWG_STOP_REASON_LINK_CLOSED);
    check_handback("601", paused, BWG_STOP_REASON_LINK_CLOSED);
}

TEST_CASE("lease handback preserves an operator pause after expiry or link loss", "[bwg-handback]")
{
    check_stop_reasons(true);
}

TEST_CASE("lease handback restores local admission after expiry or link loss", "[bwg-handback]")
{
    check_stop_reasons(false);
}
