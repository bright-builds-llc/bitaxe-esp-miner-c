#include "bwg_monitor.h"

#include "test_link_support.h"

#define RELAY_HOST "relay.example.test"
#define PAIR_COMMAND "bwg-pair " RELAY_HOST " " HOST_NONCE "\n"

static void pairing_is_host_and_challenge_bound(void)
{
    // Arrange
    char nonce[BWG_DIGEST_TEXT_SIZE];
    const uint8_t line[] = PAIR_COMMAND;

    // Act / Assert
    ASSERT_TRUE(bwg_monitor_pair_request(line, sizeof(line) - 1, RELAY_HOST, nonce));
    ASSERT_STREQ(nonce, HOST_NONCE);
    ASSERT_FALSE(bwg_monitor_pair_request(line, sizeof(line) - 1, "relay.example.fake", nonce));
    ASSERT_FALSE(bwg_monitor_pair_request(line, sizeof(line) - 2, RELAY_HOST, nonce));
    ASSERT_FALSE(bwg_monitor_pair_request(line, sizeof(line), RELAY_HOST, nonce));
    uint8_t altered[] = PAIR_COMMAND;
    altered[sizeof(altered) - 3] = 'B';
    ASSERT_FALSE(bwg_monitor_pair_request(altered, sizeof(altered) - 1, RELAY_HOST, nonce));
}

static void note_idle_line(void *ctx, const uint8_t *line, size_t len)
{
    char nonce[BWG_DIGEST_TEXT_SIZE];
    if (bwg_monitor_pair_request(line, len, RELAY_HOST, nonce)) {
        ((stub_t *)ctx)->controls++;
    }
}

static void fragmented_pairing_only_accepted_outside_gate_session(void)
{
    // Arrange
    fixture_t fixture;
    link_fixture_init(&fixture);
    fixture.link.ops.maybe_idle_line = note_idle_line;
    const uint8_t line[] = PAIR_COMMAND;

    // Act
    bwg_link_feed(&fixture.link, line, 7, 100);
    bwg_link_feed(&fixture.link, line + 7, sizeof(line) - 8, 101);
    link_feed_hello(&fixture, 110);
    bwg_link_feed(&fixture.link, line, sizeof(line) - 1, 111);
    link_fixture_deinit(&fixture);

    // Assert
    ASSERT_EQ(fixture.stub.controls, 1);
    ASSERT_EQ(fixture.stub.acks, 1);
    ASSERT_EQ(fixture.stub.failures, 1);
}

static void usb_and_websocket_proofs_are_distinct(void)
{
    // Arrange
    const uint8_t seed[32] = {1};
    bwg_identity_t identity;
    bwg_identity_from_seed(&identity, seed);
    char reply[BWG_MONITOR_REPLY_BYTES];
    uint8_t frame[BWG_MONITOR_FRAME_BYTES];

    // Act
    const bool paired = bwg_monitor_pair_reply(&identity, RELAY_HOST, HOST_NONCE, reply);
    const size_t len = bwg_monitor_auth(&identity, RELAY_HOST, HOST_NONCE, frame);
    bwg_identity_wipe(&identity);

    // Assert
    ASSERT_TRUE(paired);
    ASSERT_STREQ(reply, "BWG_PAIR {\"publicKey\":\"zswVB9wd3XKVlRwpCIjwla25BE0bc9aW5t8GXWg71Pw\","
                        "\"signature\":\"Pm6HWCYrX3TBsuUSskW5QlLKq2uZT-dIqf7PiuyvUGti0G0MAAfQRV8VamkXah7w0ReXP8AguCqHTwhtZs0GAw\"}");
    ASSERT_EQ(len, 135);
    ASSERT_MEMEQ(frame, "\x08\x02\x1a\x2b" "zswVB9wd3XKVlRwpCIjwla25BE0bc9aW5t8GXWg71Pw" "\x22\x56"
                        "8PI45riBLSxjK4Cx1alJ-WRQ-x-BUbQTAfTrNY_jIhqG1E4THZKJr_-HhZ8nx4L5hGcg8XFQ7DlpzYPRYszBCg", len);
}

static void relay_accepts_only_complete_server_messages(void)
{
    // Arrange
    char nonce[BWG_DIGEST_TEXT_SIZE];
    uint8_t challenge[] = "\x08\x01\x12\x2b" HOST_NONCE;
    uint8_t status[] = {8, BWG_MONITOR_READY, 8, BWG_MONITOR_REVOKED};

    // Act / Assert
    ASSERT_EQ(bwg_monitor_parse(challenge, sizeof(challenge) - 1, nonce), BWG_MONITOR_CHALLENGE);
    ASSERT_STREQ(nonce, HOST_NONCE);
    ASSERT_EQ(bwg_monitor_parse(challenge, sizeof(challenge) - 2, nonce), BWG_MONITOR_INVALID);
    challenge[4] = '!';
    ASSERT_EQ(bwg_monitor_parse(challenge, sizeof(challenge) - 1, nonce), BWG_MONITOR_INVALID);
    ASSERT_EQ(bwg_monitor_parse(status, 2, nonce), BWG_MONITOR_READY);
    ASSERT_EQ(bwg_monitor_parse(status + 2, 2, nonce), BWG_MONITOR_REVOKED);
    ASSERT_EQ(bwg_monitor_parse(status, sizeof(status), nonce), BWG_MONITOR_INVALID);
    status[1] = BWG_MONITOR_TELEMETRY;
    ASSERT_EQ(bwg_monitor_parse(status, 2, nonce), BWG_MONITOR_INVALID);
}

static void telemetry_matches_management_wire(void)
{
    // Arrange
    const bwg_monitor_sample_t sample = {1, 1234567, 23456, 45432, 3000, 14, 2, 300, true, "v1", "601"};
    uint8_t out[BWG_MONITOR_FRAME_BYTES];
    char hex[BWG_MONITOR_FRAME_BYTES * 2 + 1];

    // Act
    const size_t len = bwg_monitor_telemetry(&sample, out);
    bwg_hex_encode(out, len, hex);

    // Assert
    ASSERT_STREQ(hex, "080628013087ad4b38a0b70140f8e20248b817500e580260ac026801720276317a03363031");
}

static void telemetry_refuses_unbounded_metadata(void)
{
    // Arrange
    bwg_monitor_sample_t sample = {.sequence = 1, .firmware = "v1", .model = "601\n"};
    uint8_t out[BWG_MONITOR_FRAME_BYTES];

    // Act / Assert
    ASSERT_EQ(bwg_monitor_telemetry(&sample, out), 0);
    sample.model = "This board name is far too long to send";
    ASSERT_EQ(bwg_monitor_telemetry(&sample, out), 0);
    sample.model = "601";
    sample.sequence = 0;
    ASSERT_EQ(bwg_monitor_telemetry(&sample, out), 0);
}

static void reconnect_delay_is_bounded_and_resets_on_ready(void)
{
    // Arrange / Act / Assert
    ASSERT_EQ(bwg_monitor_retry_seconds(BWG_MONITOR_INVALID, 1), 2);
    ASSERT_EQ(bwg_monitor_retry_seconds(BWG_MONITOR_INVALID, 32), 60);
    ASSERT_EQ(bwg_monitor_retry_seconds(BWG_MONITOR_INVALID, UINT32_MAX), 60);
    ASSERT_EQ(bwg_monitor_retry_seconds(BWG_MONITOR_UNPAIRED, 1), 30);
    ASSERT_EQ(bwg_monitor_retry_seconds(BWG_MONITOR_READY, 60), 1);
}

void bwg_tests_monitor(void)
{
    BWG_RUN(reconnect_delay_is_bounded_and_resets_on_ready);
    BWG_RUN(pairing_is_host_and_challenge_bound);
    BWG_RUN(fragmented_pairing_only_accepted_outside_gate_session);
    BWG_RUN(usb_and_websocket_proofs_are_distinct);
    BWG_RUN(relay_accepts_only_complete_server_messages);
    BWG_RUN(telemetry_matches_management_wire);
    BWG_RUN(telemetry_refuses_unbounded_metadata);
}
