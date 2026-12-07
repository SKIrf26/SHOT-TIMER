// Data model, ported from core/Models.kt of the Android app.
// JSON field names match the Android app so strings can move between them.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>

enum class StartMode : uint8_t { RANDOM = 0, FIXED, INSTANT, LISTEN };

// What the device is being used for. Picked from the mode menu.
enum class AppMode : uint8_t { TIMER = 0, COUNTER, USPSA, IPSC, ISSF, DRILLS };
const char *appModeLabel(AppMode m);
const char *appModeKey(AppMode m);  // "timer", "counter", "uspsa", "ipsc", "issf", "drills"

// ISSF 25 m events the series runner knows.
enum class IssfEvent : uint8_t { RAPID_FIRE = 0, PISTOL_PRECISION, PISTOL_DUEL, STANDARD };
const char *issfEventLabel(IssfEvent e);
const char *issfEventKey(IssfEvent e);
IssfEvent issfEventFromKey(const char *s);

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
    int micGainDb = 0;        // codec PGA gain 0..30 dB (3 dB steps). With thresholdDb: the "Live fire" mic profile
    // Other mic profiles (see Timer::MicProfile)
    float dryThresholdDb = -32.0f;  // dry-fire drills: hammer clicks
    int dryGainDb = 24;
    float counterThresholdDb = -12.0f;  // Shots counted
    int counterGainDb = 0;
    int voiceGainDb = 24;           // voice-note recording
    int beepVolume = 100;     // 0..100, start and par beeps
    int voiceVolume = 100;    // 0..100, voice-note playback
    int brightness = 100;     // 10..100
    bool longPressStop = true;
    bool introAnim = true;    // power-on intro animation

    // Modes
    AppMode appMode = AppMode::TIMER;
    String matchName;               // current match / session name for USPSA, IPSC and ISSF
    String uspsaDivision = "Carry Optics";
    String ipscDivision = "Production";
    bool uspsaMajor = false;
    bool ipscMajor = false;
    IssfEvent issfEvent = IssfEvent::RAPID_FIRE;
    int issfLoadSec = 60;           // load time before "Attention"; 0 = skip
    int counterGoal = 100;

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

    // Mode and match data
    String discipline = "timer";  // appModeKey()
    String matchName;
    // USPSA / IPSC
    String division;
    bool major = false;
    int hitA = 0, hitC = 0, hitD = 0, miss = 0, noShoot = 0, procedural = 0;
    bool scored = false;  // hits entered
    // ISSF series
    String issfEvent;      // issfEventKey()
    int seriesNo = 0;      // 1-based within the match
    float timeLimitSec = 0;
    int lateShots = 0;

    bool isPractical() const { return discipline == "uspsa" || discipline == "ipsc"; }
    // Comstock points: A5, C4/3, D2/1 (major/minor), -10 per miss, no-shoot and procedural. Never below 0.
    int comstockPoints() const;
    void applyComstock();  // sets points / hasPoints from the hits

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
// One row per stage, in the column order of PractiScore's stage results.
String practicalCsv(const std::vector<ShotString> &list, const char *discipline);
// One row per series.
String issfCsv(const std::vector<ShotString> &list);
String newId();
