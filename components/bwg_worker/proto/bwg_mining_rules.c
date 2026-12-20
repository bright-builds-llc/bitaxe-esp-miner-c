#include "bwg_mining_rules.h"

bool bwg_lease_transport_allowed(bool require_tls, bool is_v2, bool uses_tls, bool time_ready)
{
    if (is_v2) {
        return !uses_tls;
    }
    return uses_tls ? time_ready : !require_tls;
}

bool bwg_fallback_transport_allowed(bool require_tls, bool secure_primary, bool secure_secondary)
{
    return !require_tls || !secure_primary || secure_secondary;
}

bwg_activity_t bwg_activity_of(const bwg_activity_facts_t *facts)
{
    if (facts->stop_wanted && !facts->stopped) {
        return BWG_ACTIVITY_STOPPING;
    }
    if (facts->hardware_fault || facts->overheat || facts->pools_unavailable || facts->backing_off) {
        return BWG_ACTIVITY_SAFE_BLOCKED;
    }
    // A lease mines from a paused board, and the pause only returns once the lease ends.
    if (facts->leased && facts->lease_has_work) {
        return BWG_ACTIVITY_ACTIVE;
    }
    return facts->operator_paused || facts->stopped ? BWG_ACTIVITY_PAUSED : BWG_ACTIVITY_ACTIVE;
}

const char *bwg_activity_name(bwg_activity_t activity)
{
    switch (activity) {
    case BWG_ACTIVITY_PAUSED:
        return "paused";
    case BWG_ACTIVITY_STOPPING:
        return "stopping";
    case BWG_ACTIVITY_SAFE_BLOCKED:
        return "safe_blocked";
    case BWG_ACTIVITY_ACTIVE:
    default:
        return "active";
    }
}

bwg_lease_watch_t bwg_lease_watch(const bwg_lease_watch_facts_t *facts)
{
    if (!facts->chip_ready) {
        return BWG_LEASE_WATCH_STARTING;
    }
    if (!facts->settings_admissible) {
        return BWG_LEASE_WATCH_UNSAFE_SETTINGS;
    }
    if (!facts->limits_known) {
        return BWG_LEASE_WATCH_NO_LIMITS;
    }
    if (facts->sample_safe) {
        return BWG_LEASE_WATCH_SAFE;
    }
    return facts->since_safe_ms >= BWG_SAFE_SAMPLE_MAX_AGE_MS ?BWG_LEASE_WATCH_UNSAFE_TOO_LONG : BWG_LEASE_WATCH_UNSAFE_FOR_NOW;
}

uint32_t bwg_session_growth(uint32_t seen, uint32_t session)
{
    return session >= seen ? session - seen : session;
}

uint32_t bwg_cool_streak_next(uint32_t streak, bool cool)
{
    if (!cool) {
        return 0;
    }
    return streak == UINT32_MAX ? streak : streak + 1;
}

bool bwg_cool_streak_proves_cooling(uint32_t streak)
{
    return streak >= BWG_COOL_READINGS_TO_PROVE;
}

bool bwg_pool_session_overdue(const bwg_pool_session_facts_t *facts)
{
    if (!facts->lease_pool) {
        return false;
    }
    return (!facts->had_work && facts->open_ms >= BWG_POOL_FIRST_WORK_MS) ||
           (facts->answers_each_share && facts->unanswered_ms >= BWG_POOL_ANSWER_MS);
}

bool bwg_pool_session_failed(bool lease_pool, bool ended_ok, bool had_work)
{
    if (had_work) {
        return false;
    }
    return lease_pool || !ended_ok;
}

void bwg_answer_watch_note(bwg_answer_watch_t *watch, uint64_t submitted, uint64_t answered, uint64_t now_ms)
{
    if (answered != watch->answered) {
        watch->answered = answered;
        watch->waiting_since_ms = 0;
    }
    if (submitted <= answered) {
        watch->waiting_since_ms = 0;
    } else if (watch->waiting_since_ms == 0) {
        watch->waiting_since_ms = now_ms;
    }
}

uint64_t bwg_answer_watch_waiting_ms(const bwg_answer_watch_t *watch, uint64_t now_ms)
{
    if (watch->waiting_since_ms == 0 || now_ms < watch->waiting_since_ms) {
        return 0;
    }
    return now_ms - watch->waiting_since_ms;
}
