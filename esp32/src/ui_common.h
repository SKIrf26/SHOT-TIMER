// Shared look and widgets for all screens.
#pragma once

#include <lvgl.h>

#include <functional>

#include "models.h"

LV_FONT_DECLARE(font_mono_96);
LV_FONT_DECLARE(font_mono_26);
LV_FONT_DECLARE(font_ui_12);
LV_FONT_DECLARE(font_ui_14);
LV_FONT_DECLARE(font_ui_16);
LV_FONT_DECLARE(font_ui_20);
LV_FONT_DECLARE(font_ui_24);
LV_FONT_DECLARE(font_ui_28);
LV_FONT_DECLARE(font_ui_48);

#define STAGETIMER_VERSION "1.4.1"

namespace UI {

struct Palette {
    lv_color_t bg, surface, surfaceVar, onBg, onBgDim, primary, secondary, onPrimary, error, go, stop, divider;
};
extern Palette P;
void makePalette(bool outdoor);

// Settings shared by every screen (working copy; saved a few seconds after a change).
TimerSettings &S();
void settingsChanged();
uint32_t settingsVersion();
void requestRebuild();

// Building blocks
lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color);
lv_obj_t *wrapLabel(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color);
lv_obj_t *plain(lv_obj_t *parent);
lv_obj_t *row(lv_obj_t *parent, int height = LV_SIZE_CONTENT);
lv_obj_t *column(lv_obj_t *parent);
lv_obj_t *card(lv_obj_t *parent);
void on(lv_obj_t *obj, lv_event_code_t code, std::function<void(lv_event_t *)> fn);
lv_obj_t *button(lv_obj_t *parent, const char *text, lv_color_t bg, lv_color_t fg, const lv_font_t *font,
                 std::function<void()> click);
lv_obj_t *buttonLabel(lv_obj_t *b);
lv_obj_t *divider(lv_obj_t *parent);

// Scrolling column page; the returned object gets a keyboard spacer at its end via finishScrollPage().
lv_obj_t *scrollPage(lv_obj_t *parent);
void finishScrollPage(lv_obj_t *page);

// Full-screen layer with a title and a Back button. Returns the scrolling body. onClose runs when it closes.
lv_obj_t *openOverlay(const char *title, std::function<void()> onClose = nullptr, lv_obj_t **headerRight = nullptr);
void closeOverlay();
bool overlayOpen();

void toast(const char *msg);
void confirm(const char *title, const char *text, const char *okText, std::function<void()> ok);

// Text input with the on-screen keyboard.
void hideKeyboard();
lv_obj_t *textField(lv_obj_t *parent, const char *placeholder, const String &value, bool numeric,
                    std::function<void(const char *)> changed);

// Settings rows
lv_obj_t *section(lv_obj_t *parent, const char *title);
lv_obj_t *stepper(lv_obj_t *parent, const char *title, const char *hint, float *value, float step, float lo, float hi,
                  std::function<String(float)> fmt, std::function<void()> after = nullptr);
lv_obj_t *intStepper(lv_obj_t *parent, const char *title, const char *hint, int *value, int step, int lo, int hi,
                     std::function<String(int)> fmt, std::function<void()> after = nullptr);
lv_obj_t *switchRow(lv_obj_t *parent, const char *title, const char *hint, bool *value,
                    std::function<void()> after = nullptr);
lv_obj_t *dropdownRow(lv_obj_t *parent, const char *title, const char *options, int selected,
                      std::function<void(int)> changed);

// Level meter, -60..0 dB, with a threshold line.
lv_obj_t *meter(lv_obj_t *parent, lv_obj_t **thrMarker);
void setMeter(lv_obj_t *bar, lv_obj_t *marker, float db, float thrDb);

// Called before everything is rebuilt.
void resetCommon();

}  // namespace UI
