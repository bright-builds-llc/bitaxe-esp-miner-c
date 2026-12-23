#include "bwg_relay.h"

#include <math.h>
#include <stdatomic.h>
#include <string.h>
#include <time.h>

#include "bwg_mining.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_psram.h"
#include "esp_timer.h"
#include "esp_transport_ssl.h"
#include "esp_transport_ws.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "pool.h"

#ifndef BWG_RELAY_HOST
#define BWG_RELAY_HOST ""
#endif

#define RELAY_STACK_BYTES 14336
#define PAIR_MAX_SECONDS 300
#define IO_TIMEOUT_MS 5000
#define SAMPLE_INTERVAL_MS 10000
#define RELAY_KEY "relay_host"

static const char *TAG = "bwg_relay";
static const char HOST[] = BWG_RELAY_HOST;
static const bwg_identity_t *s_identity;
static GlobalState *s_state;
static QueueHandle_t s_requests;
static QueueHandle_t s_replies;
static QueueHandle_t s_owner_requests;
static QueueHandle_t s_owner_responses;
static bool s_paired;
static _Atomic bool s_synchronized;
static _Atomic bool s_enabled;

void bwg_tls_note_ntp_sync(void)
{
    atomic_store(&s_synchronized, true);
}

bool bwg_tls_required(void)
{
    return sizeof(HOST) > 1;
}

bool bwg_tls_time_ready(void)
{
    return atomic_load(&s_synchronized) && time(NULL) > 1704067200;
}

static uint64_t now_ms(void)
{
    return (uint64_t)esp_timer_get_time() / 1000;
}

// Never resume if this image points at a different deployment.
static bool stored_pairing(void)
{
    nvs_handle_t store;
    if (nvs_open("bwg_worker", NVS_READONLY, &store) != ESP_OK) {
        ESP_LOGW(TAG, "Relay storage unavailable");
        return false;
    }
    char domain[254];
    size_t size = sizeof(domain);
    const esp_err_t err = nvs_get_str(store, RELAY_KEY, domain, &size);
    nvs_close(store);
    return err == ESP_OK && size == sizeof(HOST) && memcmp(domain, HOST, size) == 0;
}

static bool persist_pairing(bool enabled)
{
    nvs_handle_t store;
    if (nvs_open("bwg_worker", NVS_READWRITE, &store) != ESP_OK) {
        return false;
    }
    const esp_err_t err = enabled ? nvs_set_str(store, RELAY_KEY, HOST) : nvs_erase_key(store, RELAY_KEY);
    const bool ok = (!enabled && err == ESP_ERR_NVS_NOT_FOUND) || (err == ESP_OK && nvs_commit(store) == ESP_OK);
    nvs_close(store);
    return ok && stored_pairing() == enabled;
}

typedef enum {
    RELAY_PAIR_PROOF,
    RELAY_AUTH_PROOF,
    RELAY_ENABLE,
    RELAY_DISABLE,
} relay_operation_t;

typedef struct {
    relay_operation_t operation;
    char nonce[BWG_DIGEST_TEXT_SIZE];
} relay_request_t;

typedef struct {
    size_t length;
    union {
        char reply[BWG_MONITOR_REPLY_BYTES];
        uint8_t frame[BWG_MONITOR_FRAME_BYTES];
    };
} relay_response_t;

// Signing and flash access require the Gate owner's internal stack. No socket work runs here.
void bwg_relay_poll_owner(void)
{
    relay_request_t request;
    if (!atomic_load(&s_enabled) || xQueueReceive(s_owner_requests, &request, 0) != pdTRUE) {
        return;
    }
    relay_response_t response = {0};
    switch (request.operation) {
    case RELAY_PAIR_PROOF:
        response.length = bwg_monitor_pair_reply(s_identity, HOST, request.nonce, response.reply);
        break;
    case RELAY_AUTH_PROOF:
        response.length = bwg_monitor_auth(s_identity, HOST, request.nonce, response.frame);
        break;
    case RELAY_ENABLE:
    case RELAY_DISABLE:
        response.length = persist_pairing(request.operation == RELAY_ENABLE);
        break;
    }
    xQueueOverwrite(s_owner_responses, &response);
}

// The single permanent relay task has at most one outstanding operation.
static bool owner_call(relay_operation_t operation, const char *nonce, relay_response_t *response)
{
    relay_request_t request = {.operation = operation};
    if (nonce) {
        memcpy(request.nonce, nonce, sizeof(request.nonce));
    }
    return xQueueSend(s_owner_requests, &request, portMAX_DELAY) == pdTRUE &&
           xQueueReceive(s_owner_responses, response, portMAX_DELAY) == pdTRUE && response->length > 0;
}

static bool set_pairing(bool enabled)
{
    relay_response_t response;
    if (!owner_call(enabled ? RELAY_ENABLE : RELAY_DISABLE, NULL, &response)) {
        return false;
    }
    s_paired = enabled;
    return true;
}

void bwg_relay_usb_line(void *ctx, const uint8_t *line, size_t len)
{
    if (!atomic_load(&s_enabled)) {
        return;
    }
    char nonce[BWG_DIGEST_TEXT_SIZE] = {0};
    if (bwg_monitor_pair_request(line, len, HOST, nonce) ||
        (len == sizeof("bwg-unpair\n") - 1 && memcmp(line, "bwg-unpair\n", len) == 0)) {
        // Copy only the nonce. An empty nonce asks the local client to forget the pairing.
        xQueueOverwrite(s_requests, nonce);
    }
}

bool bwg_relay_take_reply(char reply[BWG_MONITOR_REPLY_BYTES])
{
    return atomic_load(&s_enabled) && xQueueReceive(s_replies, reply, 0) == pdTRUE;
}

static uint32_t milli(float value)
{
    return isfinite(value) && value > 0 && value <= 4294967 ? (uint32_t)(value * 1000.0) : 0;
}

static bool send_sample(esp_transport_handle_t socket, uint32_t sequence)
{
    const SystemModule *system = &s_state->SYSTEM_MODULE;
    const PoolSession *session = POOL_get_active_session(s_state);
    const bwg_monitor_sample_t sample = {
        .sequence = sequence,
        .hashrate_mh = milli(system->current_hashrate),
        .power_mw = milli(s_state->POWER_MANAGEMENT_MODULE.power),
        .temperature_milli_c = milli(s_state->POWER_MANAGEMENT_MODULE.chip_temp_avg),
        .fan_rpm = s_state->POWER_MANAGEMENT_MODULE.fan_rpm,
        .accepted = session ? (uint32_t)session->shares_accepted : 0,
        .rejected = session ? (uint32_t)session->shares_rejected : 0,
        .uptime_s = (uint32_t)system->uptime_seconds,
        .mining = strcmp(bwg_mining_activity(s_state), "active") == 0,
        .firmware = esp_app_get_description()->version,
        .model = s_state->DEVICE_CONFIG.board_version,
    };
    uint8_t bytes[BWG_MONITOR_FRAME_BYTES];
    size_t len = bwg_monitor_telemetry(&sample, bytes);
    return len && esp_transport_write(socket, (char *)bytes, len, IO_TIMEOUT_MS) == (int)len;
}

static bwg_monitor_kind_t receive(esp_transport_handle_t socket, char nonce[BWG_DIGEST_TEXT_SIZE])
{
    uint8_t frame[BWG_MONITOR_FRAME_BYTES];
    int used = esp_transport_read(socket, (char *)frame, sizeof(frame), IO_TIMEOUT_MS);
    const int len = esp_transport_ws_get_read_payload_len(socket);
    if (used <= 0 || len < used || len > (int)sizeof(frame) ||
        !esp_transport_ws_get_fin_flag(socket) || esp_transport_ws_get_read_opcode(socket) != WS_TRANSPORT_OPCODES_BINARY) {
        return BWG_MONITOR_INVALID;
    }
    while (used < len) {
        const int next = esp_transport_read(socket, (char *)frame + used, len - used, IO_TIMEOUT_MS);
        if (next <= 0) {
            return BWG_MONITOR_INVALID;
        }
        used += next;
    }
    return bwg_monitor_parse(frame, len, nonce);
}

static bwg_monitor_kind_t relay_session(esp_transport_handle_t socket)
{
    char nonce[BWG_DIGEST_TEXT_SIZE];
    if (receive(socket, nonce) != BWG_MONITOR_CHALLENGE) {
        ESP_LOGW(TAG, "Relay challenge unavailable");
        return BWG_MONITOR_INVALID;
    }
    relay_response_t proof;
    if (!owner_call(RELAY_AUTH_PROOF, nonce, &proof) ||
        esp_transport_write(socket, (char *)proof.frame, proof.length, IO_TIMEOUT_MS) != (int)proof.length) {
        ESP_LOGW(TAG, "Relay authentication write failed");
        return BWG_MONITOR_INVALID;
    }
    bwg_monitor_kind_t response = receive(socket, nonce);
    if (response != BWG_MONITOR_READY) {
        ESP_LOGW(TAG, "Relay not ready, response kind %d", (int)response);
        return response;
    }
    if (!s_paired && !set_pairing(true)) {
        ESP_LOGW(TAG, "Cannot save relay pairing");
        return BWG_MONITOR_INVALID;
    }
    ESP_LOGI(TAG, "Relay authenticated");
    uint64_t next_sample_ms = 0;
    uint32_t sequence = 0;
    while (uxQueueMessagesWaiting(s_requests) == 0 && s_state->SYSTEM_MODULE.is_connected) {
        const int ready = esp_transport_poll_read(socket, 500);
        if (ready < 0) {
            break;
        }
        if (ready > 0) {
            response = receive(socket, nonce);
            return response == BWG_MONITOR_REVOKED ? response : BWG_MONITOR_INVALID;
        }
        const uint64_t now = now_ms();
        if (now >= next_sample_ms) {
            if (!send_sample(socket, ++sequence)) {
                ESP_LOGW(TAG, "Relay sample write failed");
                break;
            }
            next_sample_ms = now + SAMPLE_INTERVAL_MS;
        }
    }
    return BWG_MONITOR_READY;
}

static bwg_monitor_kind_t connect_relay(void)
{
    if (!bwg_tls_time_ready() || !s_state->SYSTEM_MODULE.is_connected) {
        ESP_LOGI(TAG, "Relay waiting, time=%d network=%d", (int)bwg_tls_time_ready(),
                 (int)s_state->SYSTEM_MODULE.is_connected);
        return BWG_MONITOR_INVALID;
    }
    esp_transport_handle_t tls = esp_transport_ssl_init();
    if (!tls) {
        ESP_LOGW(TAG, "Relay TLS allocation failed");
        return BWG_MONITOR_INVALID;
    }
    esp_transport_ssl_crt_bundle_attach(tls, esp_crt_bundle_attach);
    esp_transport_ssl_set_common_name(tls, HOST);
    esp_transport_handle_t socket = esp_transport_ws_init(tls);
    bwg_monitor_kind_t result = BWG_MONITOR_INVALID;
    if (socket) {
        const esp_transport_ws_config_t settings = {.ws_path = "/api/relay"};
        if (esp_transport_ws_set_config(socket, &settings) == ESP_OK &&
            esp_transport_connect(socket, HOST, 443, IO_TIMEOUT_MS) == 0) {
            result = relay_session(socket);
        } else {
            ESP_LOGW(TAG, "Relay WSS handshake failed");
        }
        esp_transport_close(socket);
        esp_transport_destroy(socket);
    } else {
        ESP_LOGW(TAG, "Relay WS allocation failed");
    }
    esp_transport_destroy(tls);
    return result;
}

static void relay_task(void *arg)
{
    uint64_t pending_until = 0;
    unsigned delay_seconds = 1;
    for (;;) {
        char nonce[BWG_DIGEST_TEXT_SIZE];
        TickType_t wait = s_paired || now_ms() < pending_until ? pdMS_TO_TICKS(delay_seconds * 1000) : portMAX_DELAY;
        if (xQueueReceive(s_requests, nonce, wait) == pdTRUE) {
            if (!nonce[0]) {
                s_paired = false;
                pending_until = 0;
                char reply[BWG_MONITOR_REPLY_BYTES] = {0};
                strlcpy(reply, set_pairing(false) ? "BWG_UNPAIRED" : "BWG_UNPAIR_FAILED", sizeof(reply));
                xQueueOverwrite(s_replies, reply);
                continue;
            }
            relay_response_t proof;
            if (owner_call(RELAY_PAIR_PROOF, nonce, &proof)) {
                xQueueOverwrite(s_replies, proof.reply);
                pending_until = now_ms() + PAIR_MAX_SECONDS * 1000;
                delay_seconds = 1;
            }
            continue;
        }
        if (!s_paired && now_ms() >= pending_until) {
            continue;
        }
        const bwg_monitor_kind_t result = connect_relay();
        if (result == BWG_MONITOR_REVOKED || (s_paired && result == BWG_MONITOR_UNPAIRED)) {
            if (!set_pairing(false)) {
                ESP_LOGW(TAG, "Cannot clear relay pairing");
            }
            s_paired = false;
            pending_until = 0;
        }
        delay_seconds = bwg_monitor_retry_seconds(result, delay_seconds);
    }
}

void bwg_relay_start(GlobalState *state, const bwg_identity_t *identity)
{
    if (!bwg_tls_hostname_valid((bwg_str_t){HOST, sizeof(HOST) - 1})) {
        return;
    }
    s_state = state;
    s_identity = identity;
    if (!esp_psram_is_initialized()) {
        ESP_LOGW(TAG, "Monitoring disabled, external RAM unavailable");
        return;
    }
    s_paired = stored_pairing();
    ESP_LOGI(TAG, "Relay boot pairing loaded=%d", (int)s_paired);
    s_requests = xQueueCreate(1, BWG_DIGEST_TEXT_SIZE);
    s_replies = xQueueCreate(1, BWG_MONITOR_REPLY_BYTES);
    s_owner_requests = xQueueCreate(1, sizeof(relay_request_t));
    s_owner_responses = xQueueCreate(1, sizeof(relay_response_t));
    if (!s_requests || !s_replies || !s_owner_requests || !s_owner_responses) {
        ESP_LOGW(TAG, "Monitoring disabled, queue allocation failed");
    } else if (xTaskCreateWithCaps(relay_task, "bwg relay", RELAY_STACK_BYTES, NULL, 3, NULL, MALLOC_CAP_SPIRAM) == pdPASS) {
        atomic_store(&s_enabled, true);
        ESP_LOGI(TAG, "Monitoring relay ready");
        return;
    } else {
        ESP_LOGW(TAG, "Monitoring disabled, external stack task unavailable");
    }
    QueueHandle_t queues[] = {s_requests, s_replies, s_owner_requests, s_owner_responses};
    for (size_t i = 0; i < sizeof(queues) / sizeof(queues[0]); ++i) {
        if (queues[i]) {
            vQueueDelete(queues[i]);
        }
    }
}
