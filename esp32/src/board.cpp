#include "board.h"

#include <Wire.h>
#include <sys/time.h>
#include <time.h>

namespace Board {

static uint8_t tcaOut = 0xFF;
static bool rtcOk = false;
static bool clockSet = false;

bool writeReg(uint8_t addr, uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

bool readRegs(uint8_t addr, uint8_t reg, uint8_t *buf, size_t n) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)addr, (int)n) != (int)n) return false;
    for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
    return true;
}

// ---------------------------------------------------------------- TCA9554 IO expander
// P0, P1: LCD / touch reset. P2: speaker amplifier enable.

static void tcaWrite() { writeReg(I2CAddr::TCA9554, 0x01, tcaOut); }

static void tcaPin(int pin, bool high) {
    if (high) tcaOut |= (1 << pin);
    else tcaOut &= ~(1 << pin);
    tcaWrite();
}

void setSpeakerAmp(bool on) { tcaPin(2, on); }

// ---------------------------------------------------------------- RTC (PCF85063)

static uint8_t bcd2bin(uint8_t v) { return (v & 0x0F) + (v >> 4) * 10; }
static uint8_t bin2bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

static bool rtcRead(time_t &out) {
    uint8_t r[7];
    if (!readRegs(I2CAddr::PCF85063, 0x04, r, 7)) return false;
    if (r[0] & 0x80) return false;  // oscillator stopped: time not valid
    struct tm t = {};
    t.tm_sec = bcd2bin(r[0] & 0x7F);
    t.tm_min = bcd2bin(r[1] & 0x7F);
    t.tm_hour = bcd2bin(r[2] & 0x3F);
    t.tm_mday = bcd2bin(r[3] & 0x3F);
    t.tm_mon = bcd2bin(r[5] & 0x1F) - 1;
    t.tm_year = bcd2bin(r[6]) + 100;
    if (t.tm_year < 124) return false;  // before 2024: never set
    // The RTC holds UTC. mktime uses local time, so convert with TZ temporarily at UTC.
    char *oldTz = getenv("TZ");
    String saved = oldTz ? String(oldTz) : String("");
    setenv("TZ", "UTC0", 1);
    tzset();
    out = mktime(&t);
    if (saved.length()) setenv("TZ", saved.c_str(), 1);
    else unsetenv("TZ");
    tzset();
    return true;
}

static void rtcWrite(time_t secs) {
    struct tm t;
    gmtime_r(&secs, &t);
    Wire.beginTransmission(I2CAddr::PCF85063);
    Wire.write(0x04);
    Wire.write(bin2bcd(t.tm_sec));
    Wire.write(bin2bcd(t.tm_min));
    Wire.write(bin2bcd(t.tm_hour));
    Wire.write(bin2bcd(t.tm_mday));
    Wire.write(bin2bcd(t.tm_wday));
    Wire.write(bin2bcd(t.tm_mon + 1));
    Wire.write(bin2bcd(t.tm_year % 100));
    Wire.endTransmission();
}

void applyTimezone(int tzOffsetMin) {
    // POSIX TZ: "LOC+05:00" means 5 hours west of UTC, which is what JS getTimezoneOffset() returns (+300).
    char tz[24];
    int a = abs(tzOffsetMin);
    snprintf(tz, sizeof tz, "LOC%c%02d:%02d", tzOffsetMin >= 0 ? '+' : '-', a / 60, a % 60);
    setenv("TZ", tz, 1);
    tzset();
}

bool rtcValid() { return clockSet; }

void setClock(int64_t epochMs, int tzOffsetMin) {
    struct timeval tv;
    tv.tv_sec = (time_t)(epochMs / 1000);
    tv.tv_usec = (suseconds_t)((epochMs % 1000) * 1000);
    settimeofday(&tv, nullptr);
    applyTimezone(tzOffsetMin);
    if (rtcOk) rtcWrite(tv.tv_sec);
    clockSet = true;
}

int64_t nowMs() {
    if (!clockSet) return 0;
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

// ---------------------------------------------------------------- AXP2101 PMU

Battery battery() {
    Battery b{-1, false, false};
    uint8_t st[2];
    if (!readRegs(I2CAddr::AXP2101, 0x00, st, 2)) return b;
    b.usb = st[0] & (1 << 5);
    bool present = st[0] & (1 << 3);
    b.charging = ((st[1] >> 5) & 0x03) == 0x01;
    if (!present) return b;
    uint8_t pct;
    if (readRegs(I2CAddr::AXP2101, 0xA4, &pct, 1) && pct <= 100) b.percent = pct;
    return b;
}

static void pmuBegin() {
    uint8_t v;
    if (readRegs(I2CAddr::AXP2101, 0x18, &v, 1)) writeReg(I2CAddr::AXP2101, 0x18, v | (1 << 3));  // fuel gauge on
    if (readRegs(I2CAddr::AXP2101, 0x68, &v, 1)) writeReg(I2CAddr::AXP2101, 0x68, v | 0x01);      // battery detect on
}

// ---------------------------------------------------------------- touch (FT6336)

bool readTouch(int16_t &x, int16_t &y) {
    uint8_t d[5];
    if (!readRegs(I2CAddr::FT6336, 0x02, d, 5)) return false;
    uint8_t n = d[0] & 0x0F;
    if (n == 0 || n > 2) return false;
    x = ((d[1] & 0x0F) << 8) | d[2];
    y = ((d[3] & 0x0F) << 8) | d[4];
    return true;
}

// ---------------------------------------------------------------- misc

void setBacklight(int percent) {
    percent = constrain(percent, 5, 100);
    analogWrite(Pins::LCD_BL, (percent * 255) / 100);
}

bool bootButtonPressed() { return digitalRead(Pins::BTN_BOOT) == LOW; }

void begin() {
    pinMode(Pins::BTN_BOOT, INPUT_PULLUP);
    pinMode(Pins::SD_CS, OUTPUT);
    digitalWrite(Pins::SD_CS, HIGH);
    pinMode(Pins::LCD_BL, OUTPUT);
    digitalWrite(Pins::LCD_BL, LOW);

    Wire.begin(Pins::I2C_SDA, Pins::I2C_SCL, 400000);

    // IO expander: P0..P2 outputs, reset pulse for LCD and touch, amp on.
    writeReg(I2CAddr::TCA9554, 0x03, 0xF8);
    tcaOut = 0xFF;
    tcaWrite();
    delay(10);
    tcaPin(0, false);
    tcaPin(1, false);
    delay(10);
    tcaPin(0, true);
    tcaPin(1, true);
    delay(200);

    pmuBegin();

    uint8_t ctrl;
    rtcOk = readRegs(I2CAddr::PCF85063, 0x00, &ctrl, 1);
    time_t t;
    if (rtcOk && rtcRead(t)) {
        struct timeval tv = {t, 0};
        settimeofday(&tv, nullptr);
        clockSet = true;
    }
}

}  // namespace Board
