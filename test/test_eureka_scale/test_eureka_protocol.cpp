#include <unity.h>

#include "display/plugins/scales/EurekaProtocol.h"

#include <cstdint>
#include <vector>

using namespace gaggimate::scales::eureka;

namespace {

std::vector<uint8_t> makeFrame(bool timerRunning, uint16_t timerSeconds, bool negative, uint16_t tenthsOfGram) {
    return {
        FRAME_HEADER_0,
        FRAME_HEADER_1,
        FRAME_HEADER_2,
        static_cast<uint8_t>(timerRunning ? 1 : 0),
        static_cast<uint8_t>(timerSeconds & 0xFF),
        static_cast<uint8_t>((timerSeconds >> 8) & 0xFF),
        static_cast<uint8_t>(negative ? 1 : 0),
        static_cast<uint8_t>(tenthsOfGram & 0xFF),
        static_cast<uint8_t>((tenthsOfGram >> 8) & 0xFF),
        0x00,
        0x00,
    };
}

} // namespace

void setUp() {}
void tearDown() {}

void test_decode_positive_weight_and_timer() {
    std::vector<uint8_t> buf = makeFrame(true, 28, false, 365); // 36.5g, 28s running
    Frame frame{};

    TEST_ASSERT_TRUE(tryDecodeFrame(buf, frame));
    TEST_ASSERT_TRUE(frame.timerRunning);
    TEST_ASSERT_EQUAL_UINT16(28, frame.timerSeconds);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 36.5f, frame.weightGrams);
    TEST_ASSERT_EQUAL_UINT(0, buf.size());
}

void test_decode_negative_weight() {
    std::vector<uint8_t> buf = makeFrame(false, 0, true, 124); // -12.4g
    Frame frame{};

    TEST_ASSERT_TRUE(tryDecodeFrame(buf, frame));
    TEST_ASSERT_FALSE(frame.timerRunning);
    TEST_ASSERT_EQUAL_UINT16(0, frame.timerSeconds);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -12.4f, frame.weightGrams);
    TEST_ASSERT_EQUAL_UINT(0, buf.size());
}

void test_decode_resyncs_past_leading_garbage() {
    std::vector<uint8_t> buf = {0x01, 0xFF, 0xAA, 0x00, 0x10};
    auto valid = makeFrame(false, 5, false, 180); // 18.0g
    buf.insert(buf.end(), valid.begin(), valid.end());

    Frame frame{};
    TEST_ASSERT_TRUE(tryDecodeFrame(buf, frame));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 18.0f, frame.weightGrams);
    TEST_ASSERT_EQUAL_UINT16(5, frame.timerSeconds);
    TEST_ASSERT_EQUAL_UINT(0, buf.size());
}

void test_decode_preserves_back_to_back_frames() {
    std::vector<uint8_t> buf = makeFrame(true, 10, false, 100); // 10.0g
    auto second = makeFrame(true, 11, false, 125);              // 12.5g
    buf.insert(buf.end(), second.begin(), second.end());

    Frame frame{};
    TEST_ASSERT_TRUE(tryDecodeFrame(buf, frame));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 10.0f, frame.weightGrams);
    TEST_ASSERT_EQUAL_UINT16(10, frame.timerSeconds);
    TEST_ASSERT_EQUAL_UINT(FRAME_LENGTH, buf.size());

    TEST_ASSERT_TRUE(tryDecodeFrame(buf, frame));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.5f, frame.weightGrams);
    TEST_ASSERT_EQUAL_UINT16(11, frame.timerSeconds);
    TEST_ASSERT_EQUAL_UINT(0, buf.size());
}

void test_decode_handles_fragmented_notification() {
    auto full = makeFrame(false, 0, false, 420); // 42.0g
    std::vector<uint8_t> buf(full.begin(), full.begin() + 5);

    Frame frame{};
    TEST_ASSERT_FALSE(tryDecodeFrame(buf, frame));
    TEST_ASSERT_EQUAL_UINT(5, buf.size());

    buf.insert(buf.end(), full.begin() + 5, full.end());
    TEST_ASSERT_TRUE(tryDecodeFrame(buf, frame));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 42.0f, frame.weightGrams);
    TEST_ASSERT_EQUAL_UINT(0, buf.size());
}

void test_decode_discards_short_non_header_noise() {
    std::vector<uint8_t> buf = {0x11, 0x22, 0x33};
    Frame frame{};

    TEST_ASSERT_FALSE(tryDecodeFrame(buf, frame));
    TEST_ASSERT_EQUAL_UINT(0, buf.size());
}

void test_matches_device_names_and_manufacturer_data() {
    TEST_ASSERT_TRUE(matchesDevice("CFS-9002BT", ""));
    TEST_ASSERT_TRUE(matchesDevice("CFS-9002", ""));
    TEST_ASSERT_TRUE(matchesDevice("LSJ-001", ""));
    TEST_ASSERT_FALSE(matchesDevice("ACAIA_LUNAR", ""));
    TEST_ASSERT_FALSE(matchesDevice("My CFS-9002BT", ""));

    // Empty name fallbacks
    TEST_ASSERT_TRUE(matchesDevice("", "0102a6bc99"));
    TEST_ASSERT_TRUE(matchesDevice("", "04200102"));
    TEST_ASSERT_FALSE(matchesDevice("", "deadbeef"));
    TEST_ASSERT_FALSE(matchesDevice("", ""));
}

void test_command_payloads_match_eureka_protocol() {
    TEST_ASSERT_EQUAL_UINT(4, CMD_TARE.size());
    TEST_ASSERT_EQUAL_HEX8(0xAA, CMD_TARE[0]);
    TEST_ASSERT_EQUAL_HEX8(0x02, CMD_TARE[1]);
    TEST_ASSERT_EQUAL_HEX8(0x31, CMD_TARE[2]);
    TEST_ASSERT_EQUAL_HEX8(0x31, CMD_TARE[3]);

    TEST_ASSERT_EQUAL_HEX8(0x32, CMD_POWER_OFF[2]);
    TEST_ASSERT_EQUAL_HEX8(0x32, CMD_POWER_OFF[3]);

    TEST_ASSERT_EQUAL_HEX8(0x33, CMD_START_TIMER[2]);
    TEST_ASSERT_EQUAL_HEX8(0x34, CMD_STOP_TIMER[2]);
    TEST_ASSERT_EQUAL_HEX8(0x35, CMD_RESET_TIMER[2]);

    TEST_ASSERT_EQUAL_HEX8(0x03, CMD_UNIT_GRAM[1]);
    TEST_ASSERT_EQUAL_HEX8(0x36, CMD_UNIT_GRAM[2]);
    TEST_ASSERT_EQUAL_HEX8(0x00, CMD_UNIT_GRAM[3]);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_decode_positive_weight_and_timer);
    RUN_TEST(test_decode_negative_weight);
    RUN_TEST(test_decode_resyncs_past_leading_garbage);
    RUN_TEST(test_decode_preserves_back_to_back_frames);
    RUN_TEST(test_decode_handles_fragmented_notification);
    RUN_TEST(test_decode_discards_short_non_header_noise);
    RUN_TEST(test_matches_device_names_and_manufacturer_data);
    RUN_TEST(test_command_payloads_match_eureka_protocol);
    return UNITY_END();
}
