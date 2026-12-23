#ifndef BWG_RELAY_H
#define BWG_RELAY_H

#include "bwg_monitor.h"
#include "global_state.h"

/** Called by the SNTP sync callback. Network TLS requires a sane synchronized clock. */
void bwg_tls_note_ntp_sync(void);

/** Whether this build requires signed V1 leases to use TLS. */
bool bwg_tls_required(void);
bool bwg_tls_time_ready(void);

/** Optional monitoring only runs on a provisioned image with an explicit relay hostname. */
void bwg_relay_start(GlobalState *state, const bwg_identity_t *identity);

/** Services at most one signing or storage request on the internal Gate owner stack. */
void bwg_relay_poll_owner(void);

/** Enqueues a pairing request from the idle USB reader. Never waits on network or flash. */
void bwg_relay_usb_line(void *ctx, const uint8_t *line, size_t len);

/** Called by the sole USB writer while idle. */
bool bwg_relay_take_reply(char reply[BWG_MONITOR_REPLY_BYTES]);

#endif
