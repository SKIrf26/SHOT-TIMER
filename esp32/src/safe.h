// Gun safe: firearms, accessories and other gear, ammo stock, kits (a firearm with its accessories and ammo) and
// maintenance by round count and by time. One JSON file in the internal flash next to the range kit. Strings fired
// with a kit selected add their rounds to that kit's firearm and accessories and take them off its ammo.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>

struct ShotString;

namespace Safe {

enum class Kind : uint8_t { FIREARM = 0, ACCESSORY, GEAR };
const char *kindLabel(Kind k);  // "Firearm", "Accessory", "Gear"

struct Item {
    uint32_t id;
    Kind kind = Kind::FIREARM;
    String name;     // "Glock 34", "RMR", "Belt"
    String make;     // "Glock"
    String model;    // "34 Gen5 MOS"
    String serial;
    String caliber;  // "9mm"
    String notes;
    uint32_t rounds = 0;  // rounds fired with it (firearms and accessories such as optics or suppressors)
    int64_t added = 0;
};

struct Ammo {
    uint32_t id;
    String caliber;  // "9mm"
    String name;     // "124 gr FMJ, S&B"
    int32_t count = 0;
    int32_t low = 0;  // warn at or below this (0: never)
};

// A firearm saved together with its accessories and ammo.
struct SafeKit {
    uint32_t id;
    String name;
    uint32_t firearm = 0;
    std::vector<uint32_t> items;  // accessories and gear
    uint32_t ammo = 0;
};

// Recurring maintenance for one item: due after so many rounds or days, whichever comes first.
struct Task {
    uint32_t id;
    uint32_t item;
    String name;  // "Clean", "Recoil spring"
    uint32_t everyRounds = 0;  // 0: not by rounds
    uint32_t everyDays = 0;    // 0: not by time
    uint32_t lastRounds = 0;   // the item's round count when it was last done
    int64_t lastAt = 0;        // when it was last done (0: never / clock not set)
};

struct LogEntry {
    uint32_t id;
    uint32_t item;
    int64_t at = 0;
    uint32_t rounds = 0;  // the item's round count at the time
    String text;          // "Clean", "Replaced extractor"
};

enum class Due : uint8_t { OK = 0, SOON, DUE };
struct TaskStatus {
    Due due = Due::OK;
    float progress = 0;  // 1.0 = due
    uint32_t roundsSince = 0;
    int daysSince = -1;  // -1 when unknown
};

void begin();  // after Kit::begin (shares its flash file system)
void loop();   // saves changes a moment later, never while a string is running
uint32_t version();

const std::vector<Item> &items();
const std::vector<Ammo> &ammo();
const std::vector<SafeKit> &kits();
const std::vector<Task> &tasks();
const std::vector<LogEntry> &log();  // newest first
const Item *item(uint32_t id);
const Ammo *ammoById(uint32_t id);
const SafeKit *kit(uint32_t id);
uint32_t activeKit();  // rounds are counted against this kit (0: off)
String itemTitle(const Item &i);   // name, or make + model
String ammoTitle(const Ammo &a);   // "9mm 124 gr FMJ"
String kitSummary(const SafeKit &k);  // "Glock 34 + RMR, Holster · 9mm 124 gr"

TaskStatus status(const Task &t);
int dueCount(Due atLeast);  // tasks at least this due
int lowAmmoCount();
// Tasks sorted most due first.
std::vector<const Task *> tasksByDue();

// Changes
uint32_t addItem(const Item &i);  // firearms get Clean / Lubricate / Recoil spring tasks
void updateItem(const Item &i);
void removeItem(uint32_t id);     // also its tasks, kit links and log
void addRounds(uint32_t itemId, int32_t n);
uint32_t addAmmo(const Ammo &a);
void updateAmmo(const Ammo &a);
void adjustAmmo(uint32_t id, int32_t delta);
void removeAmmo(uint32_t id);
uint32_t saveKit(const SafeKit &k);  // id 0: new
void removeKit(uint32_t id);
void selectKit(uint32_t id);
uint32_t addTask(const Task &t);
void updateTask(const Task &t);
void removeTask(uint32_t id);
void completeTask(uint32_t id, const String &note = "");  // logs it and restarts the interval
void addLog(uint32_t itemId, const String &text);
void removeLog(uint32_t id);

// Round counting from the timer: live-fire strings and the shot counter.
void countString(const ShotString &s);
void countShots(int n);
uint32_t countedKitFor(const String &stringId);  // the kit a recent string's rounds went to (0: none)
// Moves rounds between kits (firearm, accessories, ammo). 0 as from: only add; 0 as to: only take off.
void moveRounds(uint32_t fromKit, uint32_t toKit, int n);

// Spreadsheets (CSV): "inventory", "ammo", "kits", "maintenance", "log".
String csv(const String &which);
extern const char *const CSV_NAMES[5];

// Phone app
void toJson(JsonObject o);
bool applyOp(JsonObjectConst op, String &err);
}  // namespace Safe
