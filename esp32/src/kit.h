// Range kit: gear profiles, "fix this later" flags, supplies and batteries, the packing list and the personal
// scorecard. Everything lives in one JSON file in the internal flash (LittleFS), so it works without an SD card.
// Voice notes for flags are WAV files next to it. The phone app reads and changes the same data via applyOp().
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>

#include "models.h"

namespace Kit {

struct Profile {
    uint32_t id;
    String name;
};

// A "fix this later" flag. stage is free text such as "Stage 4" or a drill name.
struct Issue {
    uint32_t id;
    int64_t at = 0;  // ms since epoch, 0 if the clock was not set
    uint32_t profile = 0;
    String item;     // "Mag 3", "Optic"
    String stage;
    String stringId; // the timer string it was flagged against, if any
    String text;
    bool voice = false;
    bool done = false;
};

// Something to keep stocked (pasters, staples) or charged (ear pro, camera).
struct Supply {
    uint32_t id;
    String name;
    bool battery = false;  // false: "running low"; true: "needs charging"
    bool flagged = false;
};

// Packing list item. profile 0 = always packed.
enum class PackState : uint8_t { NONE = 0, PACKED, BACK, MISSING, USED, LENT };
const char *packStateLabel(PackState s);
struct PackItem {
    uint32_t id;
    uint32_t profile = 0;
    String name;
    PackState state = PackState::NONE;
    String lentTo;
    String need;  // why it needs attention on the next list: "used up", "missing", "lent to Dave"
};

// Posted result for one timer string (the personal scorecard).
enum class ScoreState : uint8_t { NONE = 0, PENDING, POSTED };
struct Score {
    String stringId;
    ScoreState state = ScoreState::NONE;
    float hf = 0;      // posted hit factor
    float points = 0;  // posted stage points
    int place = 0;
    String note;
};

void begin();  // mounts the flash file system and loads the data
void loop();   // saves changes a moment later, and never while a string is running
uint32_t version();  // bumps on every change

const std::vector<Profile> &profiles();
uint32_t activeProfile();
String profileName(uint32_t id);  // "" for 0 / unknown
const std::vector<Issue> &issues();
const std::vector<Supply> &supplies();
const std::vector<PackItem> &pack();
const Score *score(const String &stringId);

// Changes. Every one bumps version() and schedules a save.
void selectProfile(uint32_t id);
uint32_t addProfile(const String &name);
uint32_t addIssue(const String &item, const String &text);  // against the current stage and profile
void setIssueDone(uint32_t id, bool done);
void setIssueVoice(uint32_t id, bool v);
void removeIssue(uint32_t id);
void toggleSupply(uint32_t id);
uint32_t addSupply(const String &name, bool battery);
void removeSupply(uint32_t id);
uint32_t addPackItem(const String &name, uint32_t profile);
void setPackState(uint32_t id, PackState s, const String &lentTo = "");
void removePackItem(uint32_t id);
void startNextList();  // turns missing / used up / lent items into reminders and clears the rest
void setScore(const Score &s);

// Items for the current profile (its own plus the "always" ones).
bool packApplies(const PackItem &p);

// The stage the next flag is filed against: the last string's stage (or drill) if it was in the last 6 hours.
String currentStage(String *stringId = nullptr);

// One combined restock and charging list: flagged supplies plus missing / used up / lent pack items.
std::vector<String> restockList();

// Scorecard: match names with strings, newest first, and the strings of one match in stage order.
std::vector<String> matches();
std::vector<const ShotString *> matchStrings(const String &match);
String scorecardCsv(const String &match);

// Phone app
void toJson(JsonObject o);
bool applyOp(JsonObjectConst op, String &err);  // {"op":"issue.add", ...}; see kit.cpp

// Voice notes (8 kHz mono WAV in flash, up to 20 s; recorded into RAM, then saved)
bool recording();
bool startRecording(uint32_t issueId);
void stopRecording();
uint32_t recordingMs();
bool savingVoice();             // writing a finished recording to flash
void forgetVoice(uint32_t issueId);  // stop playing / recording / saving this note
String lastCrash();             // why the timer last restarted, if it was an error ("" otherwise)
bool playing();
uint32_t playingId();
String voiceStatus();  // what the last play did, or why it could not
bool play(uint32_t issueId);
void stopPlaying();
String voicePath(uint32_t issueId);
}  // namespace Kit
