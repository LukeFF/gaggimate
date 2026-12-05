#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace gaggimate::scales::eureka {

constexpr size_t FRAME_LENGTH = 11;
constexpr uint8_t FRAME_HEADER_0 = 0xAA;
constexpr uint8_t FRAME_HEADER_1 = 0x09;
constexpr uint8_t FRAME_HEADER_2 = 0x14;

// 4-byte command frames for Eureka Precisa / CFS-9002BT / LSJ-001 (characteristic FFF2).
constexpr std::array<uint8_t, 4> CMD_TARE = {0xAA, 0x02, 0x31, 0x31};
constexpr std::array<uint8_t, 4> CMD_POWER_OFF = {0xAA, 0x02, 0x32, 0x32};
constexpr std::array<uint8_t, 4> CMD_START_TIMER = {0xAA, 0x02, 0x33, 0x33};
constexpr std::array<uint8_t, 4> CMD_STOP_TIMER = {0xAA, 0x02, 0x34, 0x34};
constexpr std::array<uint8_t, 4> CMD_RESET_TIMER = {0xAA, 0x02, 0x35, 0x35};
constexpr std::array<uint8_t, 4> CMD_UNIT_GRAM = {0xAA, 0x03, 0x36, 0x00};
constexpr std::array<uint8_t, 4> CMD_UNIT_OUNCE = {0xAA, 0x03, 0x36, 0x01};
constexpr std::array<uint8_t, 4> CMD_UNIT_ML = {0xAA, 0x03, 0x36, 0x02};

struct Frame {
    bool timerRunning = false;
    uint16_t timerSeconds = 0;
    float weightGrams = 0.0f;
};

// Matches Eureka Precisa / CFS-9002BT / LSJ-001 BLE advertisements.
inline bool matchesDevice(const std::string &deviceName, const std::string &manufacturerHex) {
    if (!deviceName.empty()) {
        return deviceName.rfind("CFS-9002", 0) == 0 || deviceName.rfind("LSJ-001", 0) == 0;
    }
    return !manufacturerHex.empty() &&
           (manufacturerHex.find("a6bc") != std::string::npos || manufacturerHex.rfind("042", 0) == 0);
}

// Decodes the next valid 11-byte notification frame from `buffer`, resyncing on
// the 0xAA 0x09 0x14 header if leading noise is present. Consumes only the
// decoded frame (plus any discarded leading noise) so back-to-back notifications
// in a single buffer are preserved.
inline bool tryDecodeFrame(std::vector<uint8_t> &buffer, Frame &out) {
    while (buffer.size() >= FRAME_LENGTH) {
        if (buffer[0] == FRAME_HEADER_0 && buffer[1] == FRAME_HEADER_1 && buffer[2] == FRAME_HEADER_2) {
            out.timerRunning = (buffer[3] != 0);
            out.timerSeconds =
                static_cast<uint16_t>(buffer[4]) | static_cast<uint16_t>(static_cast<uint16_t>(buffer[5]) << 8);

            const uint16_t rawWeight =
                static_cast<uint16_t>(buffer[7]) | static_cast<uint16_t>(static_cast<uint16_t>(buffer[8]) << 8);
            const float grams = static_cast<float>(rawWeight) * 0.1f;
            out.weightGrams = (buffer[6] != 0) ? -grams : grams;

            buffer.erase(buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(FRAME_LENGTH));
            return true;
        }

        // Misaligned or unexpected header: advance to the next 0xAA byte.
        auto nextHeader = std::find(buffer.begin() + 1, buffer.end(), FRAME_HEADER_0);
        buffer.erase(buffer.begin(), nextHeader);
    }

    // Trim any leading garbage when fewer than FRAME_LENGTH bytes remain so
    // stale noise does not accumulate across partial notifications.
    if (!buffer.empty() && buffer[0] != FRAME_HEADER_0) {
        auto nextHeader = std::find(buffer.begin() + 1, buffer.end(), FRAME_HEADER_0);
        buffer.erase(buffer.begin(), nextHeader);
    }

    return false;
}

} // namespace gaggimate::scales::eureka
