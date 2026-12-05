// Waveshare ESP32-Touch-LCD-3.5: pins and the small on-board chips.
// Pin map taken from Waveshare's examples (github.com/waveshareteam/ESP32-Touch-LCD-3.5).
#pragma once

#include <Arduino.h>

namespace Pins {
constexpr int I2C_SDA = 21, I2C_SCL = 22;
constexpr int LCD_SCK = 18, LCD_MOSI = 23, LCD_MISO = 19, LCD_CS = 5, LCD_DC = 27, LCD_BL = 25;
constexpr int SD_CS = 15;
constexpr int I2S_BCLK = 2, I2S_WS = 4, I2S_DOUT = 12, I2S_DIN = 34;
constexpr int BTN_BOOT = 0;
constexpr int PMU_IRQ = 35;
}  // namespace Pins

namespace I2CAddr {
constexpr uint8_t TCA9554 = 0x20, ES8311 = 0x18, FT6336 = 0x38, AXP2101 = 0x34, PCF85063 = 0x51;
}

namespace Board {
// I2C, IO expander (LCD reset, speaker amp), PMU gauge, RTC -> system clock.
void begin();
void setBacklight(int percent);
void setSpeakerAmp(bool on);

// Touch: returns true while pressed.
bool readTouch(int16_t &x, int16_t &y);

// Battery from the AXP2101 fuel gauge. percent < 0 if no battery.
struct Battery {
    int percent;
    bool charging;
    bool usb;
};
Battery battery();

// RTC. Returns false if the clock was never set (or lost power).
bool rtcValid();
void setClock(int64_t epochMs, int tzOffsetMin);  // sets system clock + RTC; offset as JS getTimezoneOffset()
void applyTimezone(int tzOffsetMin);
int64_t nowMs();  // 0 when the clock is not set

bool bootButtonPressed();

// Shared I2C helpers (used by the codec code too).
bool writeReg(uint8_t addr, uint8_t reg, uint8_t val);
bool readRegs(uint8_t addr, uint8_t reg, uint8_t *buf, size_t n);
}  // namespace Board
