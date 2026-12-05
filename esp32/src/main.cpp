// Stage Timer for the Waveshare ESP32-Touch-LCD-3.5.
// Port of the Android Stage Timer (app/ and core/ in this repository).
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <SPI.h>
#include <lvgl.h>

#include "audio.h"
#include "board.h"
#include "storage.h"
#include "timer.h"
#include "ui.h"
#include "webexport.h"

static constexpr int SCREEN_W = 320, SCREEN_H = 480;
static constexpr int BUF_LINES = 80;  // one larger buffer: the SPI flush blocks, so a second one would not help

// The LCD and the microSD card share one SPI bus, so the display goes through the Arduino SPI class.
static Arduino_DataBus *bus =
    new Arduino_HWSPI(Pins::LCD_DC, Pins::LCD_CS, Pins::LCD_SCK, Pins::LCD_MOSI, Pins::LCD_MISO, &SPI, true);
static Arduino_GFX *gfx = new Arduino_ST7796(bus, GFX_NOT_DEFINED /* reset via IO expander */, 0, true /* IPS */);

static uint32_t tickCb() { return millis(); }

static void flushCb(lv_display_t *disp, const lv_area_t *area, uint8_t *px) {
    gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)px, lv_area_get_width(area), lv_area_get_height(area));
    lv_display_flush_ready(disp);
}

static void touchCb(lv_indev_t *, lv_indev_data_t *data) {
    int16_t x, y;
    if (Board::readTouch(x, y)) {
        data->state = LV_INDEV_STATE_PRESSED;
        data->point.x = constrain(x, 0, SCREEN_W - 1);
        data->point.y = constrain(y, 0, SCREEN_H - 1);
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

void setup() {
    Serial.begin(115200);
    Board::begin();

    // 80 MHz is what Waveshare's own factory firmware uses for this panel; it halves the time to push a
    // frame, which is what limits scrolling. Hold BOOT while powering on to fall back to 40 MHz.
    gfx->begin(Board::bootButtonPressed() ? 40000000 : 80000000);
    gfx->fillScreen(RGB565_BLACK);

    Storage::begin();  // after the display: the SD card shares its SPI bus
    Board::applyTimezone(Storage::tzOffsetMin());
    Timer::setStringCounter(Storage::highestNumber());

    Audio::begin();

    lv_init();
    lv_tick_set_cb(tickCb);
    lv_display_t *disp = lv_display_create(SCREEN_W, SCREEN_H);
    size_t bufBytes = SCREEN_W * BUF_LINES * 2;
    void *b1 = heap_caps_malloc(bufBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(disp, flushCb);
    lv_display_set_buffers(disp, b1, nullptr, bufBytes, LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, touchCb);
    lv_indev_set_long_press_time(indev, 600);
    lv_timer_set_period(lv_indev_get_read_timer(indev), 10);  // read touch every 10 ms: drags track the finger
    lv_indev_set_scroll_throw(indev, 6);                       // a little more glide after a flick (default 10)

    UI::begin(disp);
    lv_timer_handler();
    Board::setBacklight(Storage::loadSettings().brightness);
}

void loop() {
    Timer::tick();
    WebExport::loop();
    UI::tick();

    // BOOT button: start / stop
    static bool wasDown = false;
    static uint32_t downAt = 0;
    bool down = Board::bootButtonPressed();
    if (down && !wasDown) downAt = millis();
    if (!down && wasDown && millis() - downAt > 30) UI::onBootButton();
    wasDown = down;

    uint32_t wait = lv_timer_handler();
    Timer::tick();
    delay(wait > 5 ? 5 : (wait ? wait : 1));
}
