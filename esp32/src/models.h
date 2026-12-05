// Data model, ported from core/Models.kt of the Android app.
// JSON field names match the Android app so strings can move between them.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>

enum class StartMode : uint8_t { RANDOM = 0, FIXED, INSTANT, LISTEN };

const char *startModeName(StartMode m);   // "RANDOM", ... (as in the Android enum)
const char *startModeLabel(StartMode m);  // "Random delay", ...
StartMode startModeFromName(const char *s);

struct TimerSettings {
    StartMode startMode = StartMode::RANDOM;
    float delayMinSec = 2.0f;
    float delayMaxSec = 5.0f;
    float fixedDelaySec = 3.0f;
    // Shot detection threshold in dBFS. Lower = more sensitive.
    float thresholdDb = -12.0f;
    // After a shot, ignore new onsets for this long (echo / recoil rejection).
    int echoRejectMs = 60;
    // Ignore sounds much quieter than the last shot that arrive within half a second (berm echoes).
    bool echoLevelFilter = true;
    int beepFreqHz = 2000;
    int beepDurationMs = 400;
    bool parEnabled = false;
    std::vector<float> parTimesSec;
    // Stop automatically after this many seconds with no shots. 0 = off.
    int autoStopSec = 0;
    // Stop automatically after this many shots. 0 = off.
    int maxShots = 0;
    bool outdoorTheme = true;

    // ESP32-only settings
    int micGainDb = 0;        // codec PGA gain: 0, 6, 12, 18, 24, 30
    int beepVolume = 100;     // 0..100
    int brightness = 100;     // 10..100
    bool longPressStop = true;

    String summary() const;
    void toJson(JsonObject o) const;
    void fromJson(JsonObjectConst o);
};

struct Shot {
    double timeSec;
    float peakDb;
};

struct ShotString {
    String id;
    int64_t createdAt = 0;  // ms since epoch, 0 if the clock was not set
    String device = "esp32";
    StartMode mode = StartMode::RANDOM;
    std::vector<Shot> shots;
    std::vector<float> parTimesSec;
    String stageName;
    bool hasPoints = false;
    double points = 0;
    double penaltySec = 0;
    String notes;
    bool beepSynced = true;
    uint32_t number = 0;  // running number, for display when there is no date

    double rawTime() const { return shots.empty() ? 0.0 : shots.back().timeSec; }
    bool hasFirst() const { return !shots.empty(); }
    double firstShot() const { return shots.empty() ? 0.0 : shots.front().timeSec; }
    size_t splitCount() const { return shots.size() > 1 ? shots.size() - 1 : 0; }
    double split(size_t i) const { return shots[i + 1].timeSec - shots[i].timeSec; }  // i < splitCount()
    double bestSplit() const;
    double worstSplit() const;
    double avgSplit() const;
    double finalTime() const { return rawTime() + penaltySec; }
    bool hasHitFactor() const { return hasPoints && rawTime() > 0; }
    double hitFactor() const { return hasHitFactor() ? points / rawTime() : 0; }

    String title() const;  // stage name, or "String N"
    String dateText() const;

    void toJson(JsonObject o) const;
    void fromJson(JsonObjectConst o);
};

namespace Fmt {
String t(double v);          // two decimals
String tOpt(bool has, double v);  // "--" when !has
String num(double v);        // no trailing zeros
String db(float v);
String date(int64_t ms);
std::vector<float> parseNumbers(const String &text);
String joinNumbers(const std::vector<float> &v);
}  // namespace Fmt

String stringsToCsv(const std::vector<ShotString> &list);
String newId();
