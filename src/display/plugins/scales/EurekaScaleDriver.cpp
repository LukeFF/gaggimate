#include "EurekaScaleDriver.h"

namespace gaggimate::scales {

namespace {

const NimBLEUUID SERVICE_UUID("FFF0");
const NimBLEUUID WEIGHT_CHARACTERISTIC_UUID("FFF1");
const NimBLEUUID COMMAND_CHARACTERISTIC_UUID("FFF2");

constexpr unsigned long COMMAND_GAP_MS = 20;

} // namespace

EurekaScaleDriver::EurekaScaleDriver(const DiscoveredDevice &device) : RemoteScales(device) {}

bool EurekaScaleDriver::connect() {
    if (RemoteScales::clientIsConnected()) {
        RemoteScales::log("Already connected\n");
        return true;
    }

    RemoteScales::log("Connecting to %s[%s]\n", RemoteScales::getDeviceName().c_str(), RemoteScales::getDeviceAddress().c_str());
    if (!RemoteScales::clientConnect()) {
        RemoteScales::clientCleanup();
        return false;
    }

    if (!performConnectionHandshake()) {
        return false;
    }

    dataBuffer.clear();
    subscribeToNotifications();
    setUnitGrams();
    RemoteScales::setWeight(0.f);
    return true;
}

void EurekaScaleDriver::disconnect() {
    service = nullptr;
    weightCharacteristic = nullptr;
    commandCharacteristic = nullptr;
    dataBuffer.clear();
    RemoteScales::clientCleanup();
}

bool EurekaScaleDriver::isConnected() { return RemoteScales::clientIsConnected(); }

void EurekaScaleDriver::update() {
    // No heartbeat needed for Eureka Precisa / CFS-9002BT; BLEScalePlugin
    // handles disconnect detection and re-scanning.
}

void EurekaScaleDriver::setUnitGrams() {
    if (!isConnected()) {
        return;
    }
    RemoteScales::log("Eureka: set unit grams\n");
    sendCommand(eureka::CMD_UNIT_GRAM);
}

bool EurekaScaleDriver::tare() {
    if (!isConnected()) {
        return false;
    }
    // Force grams before every tare (brew start, grind start, manual tare) in
    // case the physical unit button on the scale was pressed mid-session.
    setUnitGrams();
    delay(COMMAND_GAP_MS);
    if (!isConnected()) {
        return false;
    }
    RemoteScales::log("Eureka: tare\n");
    sendCommand(eureka::CMD_TARE);
    return true;
}

void EurekaScaleDriver::shutdown() {
    if (!isConnected()) {
        return;
    }
    RemoteScales::log("Eureka: shutdown\n");
    sendCommand(eureka::CMD_POWER_OFF);
}

void EurekaScaleDriver::startTimer() {
    if (!isConnected()) {
        return;
    }
    RemoteScales::log("Eureka: start timer\n");
    sendCommand(eureka::CMD_START_TIMER);
}

void EurekaScaleDriver::stopTimer() {
    if (!isConnected()) {
        return;
    }
    RemoteScales::log("Eureka: stop timer\n");
    sendCommand(eureka::CMD_STOP_TIMER);
}

void EurekaScaleDriver::resetTimer() {
    if (!isConnected()) {
        return;
    }
    RemoteScales::log("Eureka: reset timer\n");
    sendCommand(eureka::CMD_RESET_TIMER);
}

void EurekaScaleDriver::notifyCallback(NimBLERemoteCharacteristic * /*pBLERemoteCharacteristic*/, uint8_t *pData, size_t length,
                                       bool /*isNotify*/) {
    if (pData == nullptr || length == 0) {
        return;
    }
    dataBuffer.insert(dataBuffer.end(), pData, pData + length);

    eureka::Frame frame{};
    while (eureka::tryDecodeFrame(dataBuffer, frame)) {
        RemoteScales::setScaleTimerMs(static_cast<uint32_t>(frame.timerSeconds) * 1000U);
        RemoteScales::setWeight(frame.weightGrams);
    }
}

bool EurekaScaleDriver::performConnectionHandshake() {
    RemoteScales::log("Eureka: performing handshake\n");

    service = RemoteScales::clientGetService(SERVICE_UUID);
    if (service == nullptr) {
        clientCleanup();
        return false;
    }

    weightCharacteristic = service->getCharacteristic(WEIGHT_CHARACTERISTIC_UUID);
    commandCharacteristic = service->getCharacteristic(COMMAND_CHARACTERISTIC_UUID);
    if (weightCharacteristic == nullptr || commandCharacteristic == nullptr) {
        service = nullptr;
        weightCharacteristic = nullptr;
        commandCharacteristic = nullptr;
        clientCleanup();
        return false;
    }

    return true;
}

void EurekaScaleDriver::subscribeToNotifications() {
    auto callback = [this](NimBLERemoteCharacteristic *characteristic, uint8_t *data, size_t length, bool isNotify) {
        notifyCallback(characteristic, data, length, isNotify);
    };

    if (weightCharacteristic != nullptr && weightCharacteristic->canNotify()) {
        weightCharacteristic->subscribe(true, callback);
    }

    if (commandCharacteristic != nullptr && commandCharacteristic->canNotify()) {
        commandCharacteristic->subscribe(true, callback);
    }
}

void EurekaScaleDriver::sendCommand(const std::array<uint8_t, 4> &cmd, bool waitResponse) {
    if (commandCharacteristic == nullptr) {
        return;
    }
    commandCharacteristic->writeValue(cmd.data(), cmd.size(), waitResponse);
}

} // namespace gaggimate::scales
