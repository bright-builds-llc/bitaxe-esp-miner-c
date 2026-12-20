#ifndef BWG_MONITOR_H
#define BWG_MONITOR_H

#include "bwg_possession.h"

#define BWG_MONITOR_FRAME_BYTES 192
#define BWG_MONITOR_REPLY_BYTES 192
#define BWG_MONITOR_LABEL_MAX 32

typedef enum {
    BWG_MONITOR_INVALID = 0,
    BWG_MONITOR_CHALLENGE = 1,
    BWG_MONITOR_AUTH = 2,
    BWG_MONITOR_READY = 3,
    BWG_MONITOR_REVOKED = 4,
    BWG_MONITOR_UNPAIRED = 5,
    BWG_MONITOR_TELEMETRY = 6,
} bwg_monitor_kind_t;

typedef struct {
    uint32_t sequence;
    uint32_t hashrate_mh;
    uint32_t power_mw;
    uint32_t temperature_milli_c;
    uint32_t fan_rpm;
    uint32_t accepted;
    uint32_t rejected;
    uint32_t uptime_s;
    bool mining;
    const char *firmware;
    const char *model;
} bwg_monitor_sample_t;

/** Extract a canonical pairing challenge from a complete, idle USB line for the configured relay. */
bool bwg_monitor_pair_request(const uint8_t *line, size_t len, const char *host, char nonce[BWG_DIGEST_TEXT_SIZE]);

/** Sign a USB-only pairing challenge. Reply excludes LF, added by the USB writer. */
bool bwg_monitor_pair_reply(const bwg_identity_t *identity, const char *host, const char *nonce,
                            char reply[BWG_MONITOR_REPLY_BYTES]);

/** Parse one server Protobuf frame. Only the challenge has a payload. */
bwg_monitor_kind_t bwg_monitor_parse(const uint8_t *bytes, size_t len, char nonce[BWG_DIGEST_TEXT_SIZE]);

/** Choose a bounded reconnect delay in seconds after a relay attempt. */
uint32_t bwg_monitor_retry_seconds(bwg_monitor_kind_t result, uint32_t previous);

/** Encode an authentication response to a WSS challenge. Returns zero on failure. */
size_t bwg_monitor_auth(const bwg_identity_t *identity, const char *host, const char *nonce,
                        uint8_t out[BWG_MONITOR_FRAME_BYTES]);

/** Encode one redacted sample. Returns zero for invalid metadata or sequence. */
size_t bwg_monitor_telemetry(const bwg_monitor_sample_t *sample, uint8_t out[BWG_MONITOR_FRAME_BYTES]);

#endif
