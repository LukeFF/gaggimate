#ifndef WAVESHARE43BDRIVER_H
#define WAVESHARE43BDRIVER_H

#include "Driver.h"
#include <display/drivers/Waveshare43B/Waveshare43BPanel.h>

class Waveshare43BDriver : public Driver {
  public:
    inline bool isCompatible() override { return true; }
    void init() override;
    void setBrightness(int brightness) override { panel.setBrightness(static_cast<uint8_t>(brightness)); }
    bool supportsSDCard() override { return false; }
    bool installSDCard() override { return false; }
    bool supportsUART() override { return false; }

    static Waveshare43BDriver *getInstance() {
        if (instance == nullptr) {
            instance = new Waveshare43BDriver();
        }
        return instance;
    }

  private:
    static Waveshare43BDriver *instance;
    Waveshare43BPanel panel;

    Waveshare43BDriver() = default;
};

#endif // WAVESHARE43BDRIVER_H
