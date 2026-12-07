// Screens. Each page is built into a container the frame (ui.cpp) owns.
#pragma once
#include "safe.h"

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

// Practice drills: lesson cards, then the drill runs on the shot timer screen with its own par.
struct Drill;
namespace DrillsPage {
void build(lv_obj_t *pg);
void update();
void enter();
void leave();
void onBoot();
const Drill *current();                                  // the drill being run, or nullptr
String verdict(const Drill &d, const ShotString &s);     // "PASS ..." / "Over par ..."
void applyOverrides();                                   // called right before a drill string starts
}  // namespace DrillsPage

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

namespace PhoneLink {
void open();
}

namespace ModeMenu {
void open();
}

// Range kit (page_kit.cpp)
namespace KitUI {
void flag();       // quick "fix this later" flag against the current stage
void issues();     // the fix-later list
void supplies();   // supplies and batteries
void pack();       // packing / pack-up list
void scorecard();  // personal scorecard
void pickProfile(std::function<void()> after);
void safeInventory();    // gun safe: firearms, accessories, gear
void safeKits();         // firearm + accessories + ammo kits, and which one counts rounds
void safeAmmo();         // ammo stock
void safeMaintenance();  // maintenance dashboard
void shotScan();         // scored paper targets from the phone app
void saveSession(const ShotString &s);  // logbook entry for a string: score, kit, note
void logbook();          // saved sessions
}  // namespace KitUI
