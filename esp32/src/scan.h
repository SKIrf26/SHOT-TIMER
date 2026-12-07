// Shot Scan: paper targets photographed and scored in the phone app, kept on the timer for review and backup.
// The phone finds the holes and works out the score; the timer stores each scan (its holes, score and notes as
// JSON, plus the photo as JPEG) on the SD card, or in the internal flash when there is no card.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#ifndef SIM
#include <FS.h>
#endif
#include <vector>

namespace Scan {

// Ring targets the phone and the timer both know. Sizes in mm (diameters).
struct TargetType {
    const char *key;
    const char *name;
    float ten;        // 10-ring diameter
    float step;       // each ring further out adds this to the diameter
    int rings;        // scoring rings (10 down to 11 - rings)
    float black;      // aiming mark diameter
    float innerTen;   // X / inner ten diameter (0: none)
    float caliber;    // default bullet diameter
};
const TargetType *targetTypes(int &n);
const TargetType *targetType(const String &key);  // falls back to the first

struct Hole {
    float x = 0, y = 0;  // mm from the centre, +x right, +y down
    int score = 0;
    bool inner = false;  // X / inner ten
    bool close = false;  // within a whisker of the next ring
};

struct Summary {
    uint32_t id;
    int64_t at = 0;
    String name;
    String target;
    int score = 0, max = 0, x = 0, shots = 0;
    float group = 0;  // extreme spread, mm
    bool photo = false;
};

struct Detail {
    Summary s;
    float caliber = 0;
    float mpiX = 0, mpiY = 0;  // mean point of impact, mm
    String notes;
    std::vector<Hole> holes;
};

void begin();  // after Storage and KitFs: picks the SD card, or the internal flash
uint32_t version();
bool onCard();  // stored on the SD card (else internal flash)
const std::vector<Summary> &list();  // newest first
bool load(uint32_t id, Detail &d);
String rawJson(uint32_t id);  // the stored JSON, for the phone

// From the phone app. Returns the new id, 0 on failure (err says why).
uint32_t save(JsonObjectConst in, String &err);
bool setNotes(uint32_t id, const String &notes, const String &name);
bool remove(uint32_t id);

// Photos (JPEG), written in chunks while they upload.
bool photoBegin(uint32_t id);
bool photoWrite(const uint8_t *b, size_t n);
bool photoEnd(bool ok);
#ifndef SIM
fs::FS &fs();
#endif
String photoPath(uint32_t id);

String csv();                // one row per scan
String holesCsv(uint32_t id);  // one row per hole
}  // namespace Scan
