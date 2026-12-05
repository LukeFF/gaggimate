#ifdef WAVESHARE_43B

#include "Waveshare43BDriver.h"
#include <display/drivers/common/LV_Helper.h>

Waveshare43BDriver *Waveshare43BDriver::instance = nullptr;

void Waveshare43BDriver::init() {
    printf("Waveshare43BDriver initializing\n");
    if (!panel.begin()) {
        for (uint8_t i = 0; i < 20; i++) {
            Serial.println(F("Error: failed to initialize Waveshare 4.3B panel"));
            delay(1000);
        }
        ESP.restart();
    }
    beginLvglHelper(panel);
}

#endif // WAVESHARE_43B
