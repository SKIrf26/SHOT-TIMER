// LVGL screens: Timer, History, Settings, Review. Layout and wording follow the Android app.
#pragma once

#include <lvgl.h>

#include "models.h"

namespace UI {
void begin(lv_display_t *disp);
void tick();                 // call from the main loop
void onBootButton();         // physical BOOT button: start / stop
void openReview(const ShotString &s);
void toast(const char *msg);
}  // namespace UI
