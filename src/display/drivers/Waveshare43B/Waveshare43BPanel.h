#pragma once

#include <Arduino.h>

#ifndef BOARD_HAS_PSRAM
#error "Please turn on PSRAM to OPI !"
#endif

#include <Wire.h>
#include <display/drivers/common/Display.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#include <TouchDrvGT911.hpp>

class Waveshare43BPanel : public Display {
  public:
    static constexpr uint16_t PHYSICAL_WIDTH = 800;
    static constexpr uint16_t PHYSICAL_HEIGHT = 480;

#ifdef WAVESHARE_43B_WIDESCREEN
    static constexpr uint16_t LOGICAL_WIDTH = 800;
    static constexpr uint16_t LOGICAL_HEIGHT = 480;
    static constexpr uint16_t X_OFFSET = 0;
#else
    // Phase 1: center the existing 480x480 DefaultUI on the 800x480 panel
    static constexpr uint16_t LOGICAL_WIDTH = 480;
    static constexpr uint16_t LOGICAL_HEIGHT = 480;
    static constexpr uint16_t X_OFFSET = (PHYSICAL_WIDTH - LOGICAL_WIDTH) / 2;
#endif

    Waveshare43BPanel();
    ~Waveshare43BPanel() override;

    bool begin();
    void setBrightness(uint8_t level);
    uint8_t getBrightness() const { return _brightness; }

    uint16_t width() override { return LOGICAL_WIDTH; }
    uint16_t height() override { return LOGICAL_HEIGHT; }
    uint8_t getPoint(int16_t *x_array, int16_t *y_array, uint8_t get_point = 1) override;
    void pushColors(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t *data) override;
    bool supportsDirectMode() override { return false; }

  private:
    bool initExpander();
    void writeExpanderOutputs(uint8_t mask);
    bool initTouch();
    void initRGBPanel();
    void clearScreen();

    esp_lcd_panel_handle_t _panelDrv = nullptr;
    TouchDrvGT911 *_touchDrv = nullptr;
    uint8_t _exioState = 0x00;
    uint8_t _brightness = 0;
};
