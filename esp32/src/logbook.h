// Logbook: saved sessions. "Save session" on the timer's results takes the date, time and shots from the string,
// then the shooter adds a score, the equipment kit and a note. The same entries are on the phone and are written
// to the SD card as logbook.csv after every change.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>

struct ShotString;

namespace Logbook {

struct Entry {
    uint32_t id;
    int64_t at = 0;      // when the string was shot
    String sid;          // the timer string
    String what;         // "Stage 3", "Bill Drill", "String 12"
    String mode;         // "Shot timer", "USPSA", ...
    float time = 0;      // elapsed time of the string, s
    int shots = 0;
    float first = 0;     // first shot, s
    bool hasScore = false;
    float score = 0;
    uint32_t kit = 0;    // gun safe kit (0: none)
    String kitName;      // kept in case the kit is deleted later
    uint32_t counted = 0;  // the kit its rounds were counted against
    String note;
};

void begin();  // after Kit::begin and Safe::begin
void loop();   // saves a moment after a change, never while a string is running
uint32_t version();

const std::vector<Entry> &entries();  // newest first
const Entry *get(uint32_t id);
const Entry *forString(const String &sid);

// A new entry for a string, filled from it (and from any score the timer already has). Not saved yet.
Entry draft(const ShotString &s);
// Saves a new or changed entry. When the kit changes, the string's rounds move to the new kit.
uint32_t save(const Entry &e);
void remove(uint32_t id);

String csv();

// Phone app
void toJson(JsonObject o);
bool applyOp(JsonObjectConst op, String &err);
}  // namespace Logbook
