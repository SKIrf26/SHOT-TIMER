// Screens. Each page is built into a container the frame (ui.cpp) owns.
#pragma once

#include "ui_common.h"

namespace UI {
// Internal hooks from ui_common.cpp
bool takeRebuild();
void saveSettingsIfIdle(bool force);
}  // namespace UI

// Shot timer, also used for USPSA and IPSC stages.
namespace TimerPage {
void build(lv_obj_t *pg);
void update();
void onBoot();
bool busy();  // a string is running: lock navigation
}  // namespace TimerPage

namespace CounterPage {
void build(lv_obj_t *pg);
void update();
void enter();
void leave();
void onBoot();
}  // namespace CounterPage

namespace IssfPage {
void build(lv_obj_t *pg);
void update();
void enter();
void leave();
void onBoot();
bool busy();
}  // namespace IssfPage

namespace HistoryPage {
void build(lv_obj_t *pg);
void update();
void refresh();
}  // namespace HistoryPage

namespace SettingsPage {
void build(lv_obj_t *pg);
void update();
}  // namespace SettingsPage

namespace Review {
void open(const ShotString &s, bool justShot = false);
}

namespace ModeMenu {
void open();
}
