#ifdef WAVESHARE_43B

#include "Waveshare43BPanel.h"
#include <driver/gpio.h>

namespace {
// I2C & Touch
constexpr int PIN_I2C_SDA = 8;
constexpr int PIN_I2C_SCL = 9;
constexpr int PIN_TOUCH_IRQ = 4;

// CH422G I2C IO Expander addresses & EXIO output bits
constexpr uint8_t CH422G_ADDR_MODE = 0x24;
constexpr uint8_t CH422G_ADDR_OUT = 0x38;
constexpr uint8_t CH422G_MODE_OUTPUT = 0x01;

constexpr uint8_t EXIO_TP_RST = 1 << 1;  // EXIO1
constexpr uint8_t EXIO_LCD_BL = 1 << 2;  // EXIO2 (DISP / Backlight enable)
constexpr uint8_t EXIO_LCD_RST = 1 << 3; // EXIO3
constexpr uint8_t EXIO_SD_CS = 1 << 4;   // EXIO4 (keep HIGH when unused)

// RGB 800x480 ST7262 control pins
constexpr int PIN_RGB_HSYNC = 46;
constexpr int PIN_RGB_VSYNC = 3;
constexpr int PIN_RGB_DE = 5;
constexpr int PIN_RGB_PCLK = 7;

// RGB565 parallel data bus: B3..B7, G2..G7, R3..R7
constexpr int PIN_RGB_DATA[16] = {
    14, 38, 18, 17, 10,     // B3..B7
    39, 0,  45, 48, 47, 21, // G2..G7
    1,  2,  42, 41, 40      // R3..R7
};

constexpr uint32_t RGB_PCLK_HZ = 16 * 1000 * 1000;
} // namespace

Waveshare43BPanel::Waveshare43BPanel() = default;

Waveshare43BPanel::~Waveshare43BPanel() {
    if (_panelDrv) {
        esp_lcd_panel_del(_panelDrv);
        _panelDrv = nullptr;
    }
    if (_touchDrv) {
        delete _touchDrv;
        _touchDrv = nullptr;
    }
}

bool Waveshare43BPanel::initExpander() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
    delay(20);

    Wire.beginTransmission(CH422G_ADDR_MODE);
    Wire.write(CH422G_MODE_OUTPUT);
    if (Wire.endTransmission() != 0) {
        Serial.println(F("Waveshare43B: CH422G mode write failed"));
        return false;
    }

    // Default: SD_CS deselected (HIGH), LCD_RST HIGH, TP_RST HIGH, Backlight ON
    _exioState = EXIO_SD_CS | EXIO_LCD_RST | EXIO_TP_RST | EXIO_LCD_BL;
    writeExpanderOutputs(_exioState);
    return true;
}

void Waveshare43BPanel::writeExpanderOutputs(uint8_t mask) {
    _exioState = mask;
    Wire.beginTransmission(CH422G_ADDR_OUT);
    Wire.write(_exioState);
    Wire.endTransmission();
}

void Waveshare43BPanel::setBrightness(uint8_t level) {
    _brightness = level;
    if (level > 0) {
        writeExpanderOutputs(_exioState | EXIO_LCD_BL);
    } else {
        writeExpanderOutputs(_exioState & ~EXIO_LCD_BL);
    }
}

bool Waveshare43BPanel::initTouch() {
    // Hardware reset GT911 with TP_IRQ pulled LOW -> selects I2C address 0x5D
    pinMode(PIN_TOUCH_IRQ, OUTPUT);
    digitalWrite(PIN_TOUCH_IRQ, LOW);

    writeExpanderOutputs(_exioState & ~EXIO_TP_RST);
    delay(20);
    writeExpanderOutputs(_exioState | EXIO_TP_RST);
    delay(50);

    pinMode(PIN_TOUCH_IRQ, INPUT);
    delay(50);

    _touchDrv = new TouchDrvGT911();
    _touchDrv->setPins(-1, PIN_TOUCH_IRQ);

    bool ok = _touchDrv->begin(Wire, GT911_SLAVE_ADDRESS_L, PIN_I2C_SDA, PIN_I2C_SCL);
    if (!ok) {
        ok = _touchDrv->begin(Wire, GT911_SLAVE_ADDRESS_H, PIN_I2C_SDA, PIN_I2C_SCL);
    }

    if (ok) {
        _touchDrv->setMaxCoordinates(PHYSICAL_WIDTH, PHYSICAL_HEIGHT);
        _touchDrv->setSwapXY(false);
        _touchDrv->setMirrorXY(false, false);
        Serial.println(F("Waveshare43B: GT911 touch initialized"));
        return true;
    }

    Serial.println(F("Waveshare43B: GT911 touch not found (continuing without touch)"));
    delete _touchDrv;
    _touchDrv = nullptr;
    return false;
}

void Waveshare43BPanel::initRGBPanel() {
    // Pulse LCD_RST via CH422G
    writeExpanderOutputs(_exioState & ~EXIO_LCD_RST);
    delay(20);
    writeExpanderOutputs(_exioState | EXIO_LCD_RST);
    delay(20);

    esp_lcd_rgb_panel_config_t panel_config = {};
    panel_config.clk_src = LCD_CLK_SRC_PLL160M;
    panel_config.timings.pclk_hz = RGB_PCLK_HZ;
    panel_config.timings.h_res = PHYSICAL_WIDTH;
    panel_config.timings.v_res = PHYSICAL_HEIGHT;
    panel_config.timings.hsync_pulse_width = 4;
    panel_config.timings.hsync_back_porch = 8;
    panel_config.timings.hsync_front_porch = 8;
    panel_config.timings.vsync_pulse_width = 4;
    panel_config.timings.vsync_back_porch = 8;
    panel_config.timings.vsync_front_porch = 8;
    panel_config.timings.flags.pclk_active_neg = 1;

    panel_config.data_width = 16;
    panel_config.psram_trans_align = 64;
    panel_config.hsync_gpio_num = PIN_RGB_HSYNC;
    panel_config.vsync_gpio_num = PIN_RGB_VSYNC;
    panel_config.de_gpio_num = PIN_RGB_DE;
    panel_config.pclk_gpio_num = PIN_RGB_PCLK;
    panel_config.disp_gpio_num = GPIO_NUM_NC;

    for (int i = 0; i < 16; i++) {
        panel_config.data_gpio_nums[i] = PIN_RGB_DATA[i];
    }

    panel_config.flags.fb_in_psram = 1;

    ESP_ERROR_CHECK(esp_lcd_new_rgb_panel(&panel_config, &_panelDrv));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(_panelDrv));
    ESP_ERROR_CHECK(esp_lcd_panel_init(_panelDrv));
}

void Waveshare43BPanel::clearScreen() {
    if (!_panelDrv) {
        return;
    }
    constexpr uint16_t CHUNK_ROWS = 16;
    uint16_t *black = static_cast<uint16_t *>(ps_calloc(PHYSICAL_WIDTH * CHUNK_ROWS, sizeof(uint16_t)));
    if (!black) {
        return;
    }
    for (uint16_t y = 0; y < PHYSICAL_HEIGHT; y += CHUNK_ROWS) {
        uint16_t yEnd = (y + CHUNK_ROWS > PHYSICAL_HEIGHT) ? PHYSICAL_HEIGHT : (y + CHUNK_ROWS);
        esp_lcd_panel_draw_bitmap(_panelDrv, 0, y, PHYSICAL_WIDTH, yEnd, black);
    }
    free(black);
}

bool Waveshare43BPanel::begin() {
    if (_panelDrv) {
        return true;
    }

    if (!initExpander()) {
        return false;
    }

    initTouch();
    initRGBPanel();
    clearScreen();
    setBrightness(16);
    return true;
}

uint8_t Waveshare43BPanel::getPoint(int16_t *x_array, int16_t *y_array, uint8_t get_point) {
    if (!_touchDrv) {
        return 0;
    }
    uint8_t touched = _touchDrv->getPoint(x_array, y_array, get_point);
    if (touched == 0) {
        return 0;
    }
    if (X_OFFSET > 0) {
        if (x_array[0] < X_OFFSET || x_array[0] >= (X_OFFSET + LOGICAL_WIDTH)) {
            return 0;
        }
        x_array[0] -= X_OFFSET;
    }
    return touched;
}

void Waveshare43BPanel::pushColors(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t *data) {
    assert(_panelDrv);
    esp_lcd_panel_draw_bitmap(_panelDrv, x + X_OFFSET, y, width + X_OFFSET, height, data);
}

#endif // WAVESHARE_43B
