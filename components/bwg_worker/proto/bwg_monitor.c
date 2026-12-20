#include "bwg_monitor.h"
#include "bwg_lease.h"

#include <stdio.h>
#include <string.h>

#define SIGNATURE_CHARS 86
#define MAX_HOST_LEN 253

static bool valid_host(const char *host)
{
    return host != NULL && bwg_tls_hostname_valid((bwg_str_t) {host, strlen(host)});
}

bool bwg_monitor_pair_request(const uint8_t *line, size_t len, const char *host, char nonce[BWG_DIGEST_TEXT_SIZE])
{
    static const char prefix[] = "bwg-pair ";
    if (!valid_host(host) || len != sizeof(prefix) + strlen(host) + BWG_DIGEST_TEXT_LEN + 1 ||
        memcmp(line, prefix, sizeof(prefix) - 1) != 0 || memcmp(line + sizeof(prefix) - 1, host, strlen(host)) != 0 ||
        line[len - 1] != '\n') {
        return false;
    }
    const char *challenge = (const char *)line + len - BWG_DIGEST_TEXT_SIZE;
    if (challenge[-1] != ' ' || !bwg_b64url_is_canonical(challenge, BWG_DIGEST_TEXT_LEN, 32)) {
        return false;
    }
    memcpy(nonce, challenge, BWG_DIGEST_TEXT_LEN);
    nonce[BWG_DIGEST_TEXT_LEN] = 0;
    return true;
}

static bool sign_nonce(const bwg_identity_t *identity, const char *domain, const char *host, const char *nonce,
                       char out[SIGNATURE_CHARS + 1])
{
    if (!valid_host(host) || !bwg_b64url_is_canonical(nonce, strlen(nonce), 32)) {
        return false;
    }
    char message[32 + MAX_HOST_LEN + BWG_DIGEST_TEXT_SIZE];
    const int len = snprintf(message, sizeof(message), "%s\n%s\n%s", domain, host, nonce);
    uint8_t signature[crypto_sign_BYTES];
    return len > 0 && (size_t)len < sizeof(message) &&
           crypto_sign_detached(signature, NULL, (const uint8_t *)message, (size_t)len, identity->secret_key) == 0 &&
           bwg_b64url_encode(signature, sizeof(signature), out, SIGNATURE_CHARS + 1, NULL);
}

bool bwg_monitor_pair_reply(const bwg_identity_t *identity, const char *host, const char *nonce,
                            char reply[BWG_MONITOR_REPLY_BYTES])
{
    char signature[SIGNATURE_CHARS + 1];
    if (!sign_nonce(identity, "bitaxe-pair-v1", host, nonce, signature)) {
        return false;
    }
    const int len = snprintf(reply, BWG_MONITOR_REPLY_BYTES, "BWG_PAIR {\"publicKey\":\"%s\",\"signature\":\"%s\"}",
                             identity->x, signature);
    return len > 0 && len < BWG_MONITOR_REPLY_BYTES;
}

bwg_monitor_kind_t bwg_monitor_parse(const uint8_t *bytes, size_t len, char nonce[BWG_DIGEST_TEXT_SIZE])
{
    // This closed, canonical server subset cannot carry a device command.
    if (len < 2 || bytes[0] != 8) {
        return BWG_MONITOR_INVALID;
    }
    if (len == 2 && bytes[1] >= BWG_MONITOR_READY && bytes[1] <= BWG_MONITOR_UNPAIRED) {
        return (bwg_monitor_kind_t)bytes[1];
    }
    if (len != 4 + BWG_DIGEST_TEXT_LEN || bytes[1] != BWG_MONITOR_CHALLENGE || bytes[2] != 18 ||
        bytes[3] != BWG_DIGEST_TEXT_LEN || !bwg_b64url_is_canonical((const char *)bytes + 4, BWG_DIGEST_TEXT_LEN, 32)) {
        return BWG_MONITOR_INVALID;
    }
    memcpy(nonce, bytes + 4, BWG_DIGEST_TEXT_LEN);
    nonce[BWG_DIGEST_TEXT_LEN] = 0;
    return BWG_MONITOR_CHALLENGE;
}

uint32_t bwg_monitor_retry_seconds(bwg_monitor_kind_t result, uint32_t previous)
{
    if (result == BWG_MONITOR_READY) {
        return 1;
    }
    if (result == BWG_MONITOR_UNPAIRED) {
        return 30;
    }
    return previous >= 30 ? 60 : previous * 2;
}

// Every tag fits in a byte. Every string length fits a one-byte varint.
static size_t put_string(uint8_t *out, uint8_t field, const char *text)
{
    const size_t len = strlen(text);
    out[0] = (field << 3) | 2;
    out[1] = (uint8_t)len;
    memcpy(out + 2, text, len);
    return 2 + len;
}

static size_t put_number(uint8_t *out, uint8_t field, uint32_t value)
{
    size_t len = 0;
    out[len++] = field << 3;
    do {
        out[len++] = (value & 127u) | (value >= 128 ? 0x80 : 0);
        value >>= 7;
    } while (value != 0);
    return len;
}

size_t bwg_monitor_auth(const bwg_identity_t *identity, const char *host, const char *nonce,
                        uint8_t out[BWG_MONITOR_FRAME_BYTES])
{
    _Static_assert(6 + SIGNATURE_CHARS + BWG_DIGEST_TEXT_LEN <= BWG_MONITOR_FRAME_BYTES, "auth too large");
    char signature[SIGNATURE_CHARS + 1];
    if (!sign_nonce(identity, "bitaxe-relay-v1", host, nonce, signature)) {
        return 0;
    }
    size_t len = put_number(out, 1, BWG_MONITOR_AUTH);
    len += put_string(out + len, 3, identity->x);
    len += put_string(out + len, 4, signature);
    return len;
}

static bool valid_label(const char *text)
{
    if (text == NULL || text[0] == 0 || strlen(text) > BWG_MONITOR_LABEL_MAX) {
        return false;
    }
    for (const char *c = text; *c; c++) {
        if (*c < 32 || *c > 126) {
            return false;
        }
    }
    return true;
}

size_t bwg_monitor_telemetry(const bwg_monitor_sample_t *sample, uint8_t out[BWG_MONITOR_FRAME_BYTES])
{
    _Static_assert(2 + 9 * 6 + 2 * (2 + BWG_MONITOR_LABEL_MAX) <= BWG_MONITOR_FRAME_BYTES, "sample too large");
    if (!sample->sequence || !valid_label(sample->model) || !valid_label(sample->firmware)) {
        return 0;
    }
    size_t len = put_number(out, 1, BWG_MONITOR_TELEMETRY);
    len += put_number(out + len, 5, sample->sequence);
    len += put_number(out + len, 6, sample->hashrate_mh);
    len += put_number(out + len, 7, sample->power_mw);
    len += put_number(out + len, 8, sample->temperature_milli_c);
    len += put_number(out + len, 9, sample->fan_rpm);
    len += put_number(out + len, 10, sample->accepted);
    len += put_number(out + len, 11, sample->rejected);
    len += put_number(out + len, 12, sample->uptime_s);
    len += put_number(out + len, 13, sample->mining ? 1 : 0);
    len += put_string(out + len, 14, sample->firmware);
    len += put_string(out + len, 15, sample->model);
    return len;
}
