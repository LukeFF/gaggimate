#ifndef MAX6675THERMOCOUPLE_H
#define MAX6675THERMOCOUPLE_H

#include "TemperatureSensor.h"
#include <array>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <functional>

constexpr int MAX6675_UPDATE_INTERVAL = 250;
constexpr int MAX6675_ERROR_WINDOW = 20;
constexpr float MAX6675_MAX_ERROR_RATE = 0.5f;
constexpr int MAX6675_MAX_ERRORS = static_cast<int>(static_cast<float>(MAX6675_ERROR_WINDOW) * MAX6675_MAX_ERROR_RATE);

using max6675_temperature_callback_t = std::function<void(float)>;
using max6675_temperature_error_callback_t = std::function<void()>;

class Max6675Thermocouple : public TemperatureSensor {
  public:
    Max6675Thermocouple(int csPin, int misoPin, int sckPin, const max6675_temperature_callback_t &callback,
                        const max6675_temperature_error_callback_t &error_callback);
    float read() override;
    bool isErrorState() override;

    void setup() override;
    void loop();

  private:
    uint16_t readRaw();

    xTaskHandle taskHandle = nullptr;

    int errorCount = 0;
    std::array<int, MAX6675_ERROR_WINDOW> resultBuffer{};
    size_t resultCount = 0;
    size_t bufferIndex = 0;

    float temperature = 0.0f;

    int csPin = 0;
    int misoPin = 0;
    int sckPin = 0;

    max6675_temperature_callback_t callback;
    max6675_temperature_error_callback_t error_callback;

    const char *LOG_TAG = "Max6675Thermocouple";
    static void monitorTask(void *arg);
};

#endif // MAX6675THERMOCOUPLE_H
