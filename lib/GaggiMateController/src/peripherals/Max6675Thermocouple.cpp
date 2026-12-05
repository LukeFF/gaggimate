#include "Max6675Thermocouple.h"
#include <Arduino.h>
#include <freertos/FreeRTOS.h>

Max6675Thermocouple::Max6675Thermocouple(const int csPin, const int misoPin, const int sckPin,
                                         const max6675_temperature_callback_t &callback,
                                         const max6675_temperature_error_callback_t &error_callback)
    : csPin(csPin), misoPin(misoPin), sckPin(sckPin), callback(callback), error_callback(error_callback) {}

float Max6675Thermocouple::read() { return isErrorState() ? 0.0f : temperature; }

bool Max6675Thermocouple::isErrorState() { return temperature <= 0.0f || errorCount >= MAX6675_MAX_ERRORS; }

void Max6675Thermocouple::setup() {
    // Software SPI on dedicated pins so hardware SPI does not claim GPIO11-13
    pinMode(csPin, OUTPUT);
    pinMode(sckPin, OUTPUT);
    pinMode(misoPin, INPUT);
    digitalWrite(csPin, HIGH);
    digitalWrite(sckPin, LOW);

    xTaskCreate(monitorTask, "Max6675Thermocouple::monitor", configMINIMAL_STACK_SIZE * 4, this, 1, &taskHandle);
}

uint16_t Max6675Thermocouple::readRaw() {
    uint16_t value = 0;
    digitalWrite(csPin, LOW);
    delayMicroseconds(2);
    for (int i = 15; i >= 0; i--) {
        digitalWrite(sckPin, HIGH);
        delayMicroseconds(2);
        if (digitalRead(misoPin)) {
            value |= static_cast<uint16_t>(1u << i);
        }
        digitalWrite(sckPin, LOW);
        delayMicroseconds(2);
    }
    digitalWrite(csPin, HIGH);
    return value;
}

void Max6675Thermocouple::loop() {
    if (errorCount >= MAX6675_MAX_ERRORS || temperature > MAX_SAFE_TEMP) {
        ESP_LOGE(LOG_TAG, "Thermocouple failure! Error Count: %d, Temperature: %.2f\n", errorCount, temperature);
        error_callback();
        return;
    }

    if (resultCount == MAX6675_ERROR_WINDOW) {
        errorCount -= resultBuffer[bufferIndex];
    } else {
        ++resultCount;
    }

    const uint16_t raw = readRaw();
    float temp = 0.0f;
    // Bit 2 = thermocouple open; 0x0000 / 0xFFFF indicate wiring or bus failure
    if (raw == 0x0000 || raw == 0xFFFF || (raw & 0x0004)) {
        ESP_LOGE(LOG_TAG, "Failed to read MAX6675 (raw=0x%04X)\n", raw);
    } else {
        temp = static_cast<float>((raw >> 3) & 0x0FFF) * 0.25f;
    }

    if (temp <= 0.0f) {
        ESP_LOGE(LOG_TAG, "Temperature reported below 0°C: %.2f\n", temp);
    }

    resultBuffer[bufferIndex] = temp <= 0.0f ? 1 : 0;
    errorCount += resultBuffer[bufferIndex];
    bufferIndex = (bufferIndex + 1) % MAX6675_ERROR_WINDOW;

    if (temp <= 0.0f) {
        return;
    }

    temperature = (temperature <= 0.0f) ? temp : (0.2f * temp + 0.8f * temperature);
    ESP_LOGV(LOG_TAG, "Updated temperature: %.2f\n", temperature);
    callback(temperature);
}

[[noreturn]] void Max6675Thermocouple::monitorTask(void *arg) {
    TickType_t lastWake = xTaskGetTickCount();
    auto *thermocouple = static_cast<Max6675Thermocouple *>(arg);
    while (true) {
        thermocouple->loop();
        xTaskDelayUntil(&lastWake, pdMS_TO_TICKS(MAX6675_UPDATE_INTERVAL));
    }
}
