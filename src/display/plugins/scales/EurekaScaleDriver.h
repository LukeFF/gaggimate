#pragma once

#include "EurekaProtocol.h"
#include "remote_scales.h"
#include "remote_scales_plugin_registry.h"
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <NimBLEUtils.h>
#include <array>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace gaggimate::scales {

// Local override of esp-arduino-ble-scales's EurekaScales driver with:
// - standby auto power-off (shutdown)
// - timer control (start/stop/reset) & stopwatch readback
// - force-grams unit command on connect and before tare
// - validated 11-byte 0xAA 0x09 0x14 frame parsing and 4-byte command payloads
class EurekaScaleDriver : public RemoteScales {
  public:
    explicit EurekaScaleDriver(const DiscoveredDevice &device);

    void update() override;
    bool connect() override;
    void disconnect() override;
    bool isConnected() override;
    bool tare() override;

    void shutdown() override;
    bool hasTimerControl() const override { return true; }
    void startTimer() override;
    void stopTimer() override;
    void resetTimer() override;
    bool hasScaleTimer() const override { return true; }

    void setUnitGrams();

  private:
    NimBLERemoteService *service = nullptr;
    NimBLERemoteCharacteristic *weightCharacteristic = nullptr;
    NimBLERemoteCharacteristic *commandCharacteristic = nullptr;

    std::vector<uint8_t> dataBuffer;

    bool performConnectionHandshake();
    void subscribeToNotifications();
    void sendCommand(const std::array<uint8_t, 4> &cmd, bool waitResponse = false);
    void notifyCallback(NimBLERemoteCharacteristic *pBLERemoteCharacteristic, uint8_t *pData, size_t length, bool isNotify);
};

class EurekaScaleDriverPlugin {
  public:
    static void apply() {
        RemoteScalesPlugin plugin = RemoteScalesPlugin{
            .id = "plugin-eureka",
            .handles = [](const DiscoveredDevice &device) { return EurekaScaleDriverPlugin::handles(device); },
            .initialise =
                [](const DiscoveredDevice &device) -> std::unique_ptr<RemoteScales> {
                return std::make_unique<EurekaScaleDriver>(device);
            },
        };
        RemoteScalesPluginRegistry::getInstance()->registerPlugin(plugin);
    }

  private:
    static bool handles(const DiscoveredDevice &device) {
        const std::string &deviceName = device.getName();
        if (!deviceName.empty()) {
            return eureka::matchesDevice(deviceName, "");
        }
        const std::string &deviceData = device.getManufacturerData();
        if (deviceData.empty()) {
            return false;
        }
        char *pHex = NimBLEUtils::buildHexData(nullptr, reinterpret_cast<const uint8_t *>(deviceData.c_str()), deviceData.length());
        if (pHex == nullptr) {
            return false;
        }
        std::string md(pHex);
        std::free(pHex); // buildHexData(target=nullptr,...) malloc's and transfers ownership
        return eureka::matchesDevice(deviceName, md);
    }
};

} // namespace gaggimate::scales
