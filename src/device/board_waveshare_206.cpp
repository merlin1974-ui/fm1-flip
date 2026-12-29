#ifdef FM1_WAVESHARE_206
#include "device/board_waveshare_206.h"
#include <Arduino.h>
#include <Wire.h>
#include <lgfx/v1/panel/Panel_CO5300.hpp>

namespace device::board {
namespace {
constexpr int LCD_IO0 = 4, LCD_IO1 = 5, LCD_IO2 = 6, LCD_IO3 = 7, LCD_SCLK = 11, LCD_CS = 12, LCD_RESET = 8;
constexpr int PIN_SCL = 14, PIN_SDA = 15, TOUCH_RESET = 9;
constexpr int KEY_BOOT = 0, KEY_POWER = 10;
constexpr uint8_t AXP2101 = 0x34, FT3168 = 0x38;
constexpr uint8_t BRIGHT = 0xD0, DIMMED = 0x18;
constexpr uint32_t DIM_AFTER_MS = 60000;

struct Panel : public lgfx::Panel_CO5300 {
    Panel() {
        auto cfg = config();
        cfg.pin_cs = LCD_CS;
        cfg.pin_rst = -1; // begin() pulses reset with the vendor's longer timing
        cfg.pin_busy = -1;
        cfg.panel_width = 410;
        cfg.panel_height = 502;
        cfg.memory_width = 480;
        cfg.memory_height = 502;
        cfg.offset_x = 22;
        cfg.offset_y = 0;
        cfg.readable = false;
        cfg.bus_shared = false;
        config(cfg);
    }
    // Vendor start-up sequence (Arduino_CO5300.h). The library's own list does
    // not wait after sleep-out.
    const uint8_t* getInitCommands(uint8_t listno) const override {
        static constexpr uint8_t commands[] = {
            0x11, 0 + CMD_INIT_DELAY, 120, // sleep out
            0xFE, 1, 0x00,
            0xC4, 1, 0x80,                 // SPI mode
            0x3A, 1, 0x55,                 // 16 bit per pixel
            0x53, 1, 0x20,                 // brightness control on
            0x63, 1, 0xFF,
            0x29, 0,                       // display on
            0x51, 1, 0x00,                 // dark until the first frame
            0x58, 1 + CMD_INIT_DELAY, 0x00, 10,
            0xff, 0xff
        };
        return listno == 0 ? commands : nullptr;
    }
};

struct Display : public lgfx::LGFX_Device {
    lgfx::Bus_SPI bus;
    Panel panel;
    Display() {
        auto cfg = bus.config();
        cfg.spi_host = SPI2_HOST;
        cfg.spi_mode = 0;
        cfg.freq_write = 40000000;
        cfg.freq_read = 1000000;
        cfg.spi_3wire = true;
        cfg.use_lock = true;
        cfg.dma_channel = SPI_DMA_CH_AUTO;
        cfg.pin_sclk = LCD_SCLK;
        cfg.pin_io0 = LCD_IO0;
        cfg.pin_io1 = LCD_IO1;
        cfg.pin_io2 = LCD_IO2;
        cfg.pin_io3 = LCD_IO3;
        bus.config(cfg);
        panel.setBus(&bus);
        setPanel(&panel);
    }
} screen;

bool readRegisters(uint8_t address, uint8_t reg, uint8_t* out, size_t size) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(address, uint8_t(size)) != size) return false;
    for (size_t i = 0; i < size; ++i) out[i] = Wire.read();
    return true;
}
bool writeRegister(uint8_t address, uint8_t reg, uint8_t value) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

// ALDO2 enables the display supply (schematic net DSI_PWR_EN, 3.3 V). It is
// normally on already; other rails are left exactly as the chip started them.
void enableDisplayPower() {
    uint8_t enabled = 0;
    if (!readRegisters(AXP2101, 0x90, &enabled, 1) || (enabled & 0x02)) return;
    uint8_t voltage = 0;
    if (!readRegisters(AXP2101, 0x93, &voltage, 1)) return;
    writeRegister(AXP2101, 0x93, (voltage & 0xE0) | ((3300 - 500) / 100));
    writeRegister(AXP2101, 0x90, enabled | 0x02);
    delay(20);
}

uint32_t lastActivity = 0;
bool dimmed = false;
} // namespace

lgfx::LGFX_Device& display = screen;

bool begin() {
    pinMode(KEY_BOOT, INPUT_PULLUP);
    pinMode(KEY_POWER, INPUT);
    Wire.begin(PIN_SDA, PIN_SCL, 400000);
    Wire.setTimeOut(20);
    enableDisplayPower();

    pinMode(LCD_RESET, OUTPUT);
    pinMode(TOUCH_RESET, OUTPUT);
    digitalWrite(LCD_RESET, HIGH);
    digitalWrite(TOUCH_RESET, HIGH);
    delay(10);
    digitalWrite(LCD_RESET, LOW);
    digitalWrite(TOUCH_RESET, LOW);
    delay(200);
    digitalWrite(LCD_RESET, HIGH);
    digitalWrite(TOUCH_RESET, HIGH);
    delay(200);

    const bool ready = screen.init();
    screen.setRotation(0);
    screen.fillScreen(TFT_BLACK);
    screen.setBrightness(BRIGHT);
    writeRegister(FT3168, 0xA5, 0x01); // vendor default: monitor until touched
    lastActivity = millis();
    return ready;
}

TouchSample readTouch() {
    static TouchSample current;
    static uint32_t polledAt = 0;
    static uint8_t released = 0;
    const uint32_t now = millis();
    if (uint32_t(now - polledAt) < 10) return current;
    polledAt = now;
    uint8_t data[5];
    const bool ok = readRegisters(FT3168, 0x02, data, sizeof data);
    const uint8_t fingers = ok ? data[0] & 0x0F : 0;
    if (ok && fingers >= 1 && fingers <= 2) {
        const int x = (data[1] & 0x0F) << 8 | data[2], y = (data[3] & 0x0F) << 8 | data[4];
        if (x < 410 && y < 502) { current = {true, x, y}; released = 0; }
    } else if (current.down && ++released >= 3) {
        // Three misses in a row (about 30 ms): one lost read is not a release,
        // and a silent controller must not leave a finger stuck down.
        current.down = false;
        released = 0;
    }
    return current;
}

bool bootPressed() { return digitalRead(KEY_BOOT) == LOW; }
bool powerPressed() { return digitalRead(KEY_POWER) == HIGH; }

int batteryPercent() {
    static int cached = -1;
    static uint32_t readAt = 0;
    const uint32_t now = millis();
    if (readAt && uint32_t(now - readAt) < 10000) return cached;
    readAt = now ? now : 1;
    uint8_t status = 0, percent = 0;
    const bool ok = readRegisters(AXP2101, 0x00, &status, 1) && (status & 0x08) && readRegisters(AXP2101, 0xA4, &percent, 1);
    cached = ok && percent <= 100 ? percent : -1;
    return cached;
}

void noteActivity(uint32_t now) {
    lastActivity = now;
    if (dimmed) { dimmed = false; screen.setBrightness(BRIGHT); }
}

void idleTick(uint32_t now, bool busy) {
    if (busy) { noteActivity(now); return; }
    if (!dimmed && uint32_t(now - lastActivity) >= DIM_AFTER_MS) { dimmed = true; screen.setBrightness(DIMMED); }
}

} // namespace device::board
#endif
