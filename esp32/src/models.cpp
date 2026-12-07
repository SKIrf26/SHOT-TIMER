#include "models.h"

#include <algorithm>
#include <esp_random.h>
#include <sys/time.h>
#include <time.h>

static const char *MODE_NAMES[] = {"RANDOM", "FIXED", "INSTANT", "LISTEN"};
static const char *MODE_LABELS[] = {"Random delay", "Fixed delay", "Instant", "Listen only (no beep)"};

const char *startModeName(StartMode m) { return MODE_NAMES[(int)m]; }
const char *startModeLabel(StartMode m) { return MODE_LABELS[(int)m]; }

StartMode startModeFromName(const char *s) {
    if (s) {
        for (int i = 0; i < 4; i++)
            if (strcmp(s, MODE_NAMES[i]) == 0) return (StartMode)i;
    }
    return StartMode::RANDOM;
}

static const char *APP_LABELS[] = {"Shot timer", "Shots fired counter", "USPSA stage", "IPSC stage", "ISSF series", "Practice drills"};
static const char *APP_KEYS[] = {"timer", "counter", "uspsa", "ipsc", "issf", "drills"};
const char *appModeLabel(AppMode m) { return APP_LABELS[(int)m]; }
const char *appModeKey(AppMode m) { return APP_KEYS[(int)m]; }

static const char *ISSF_LABELS[] = {"Rapid fire pistol", "25m pistol, precision", "25m pistol, rapid (duel)",
                                    "Standard pistol"};
static const char *ISSF_KEYS[] = {"rapid_fire", "pistol_precision", "pistol_duel", "standard"};
const char *issfEventLabel(IssfEvent e) { return ISSF_LABELS[(int)e]; }
const char *issfEventKey(IssfEvent e) { return ISSF_KEYS[(int)e]; }
IssfEvent issfEventFromKey(const char *s) {
    if (s)
        for (int i = 0; i < 4; i++)
            if (strcmp(s, ISSF_KEYS[i]) == 0) return (IssfEvent)i;
    return IssfEvent::RAPID_FIRE;
}

// ------------------------------------------------------------------ Fmt

namespace Fmt {
String t(double v) {
    char b[24];
    snprintf(b, sizeof b, "%.2f", v);
    return String(b);
}

String tOpt(bool has, double v) { return has ? t(v) : String("--"); }

String num(double v) {
    char b[24];
    snprintf(b, sizeof b, "%.2f", v);
    String s(b);
    while (s.endsWith("0")) s.remove(s.length() - 1);
    if (s.endsWith(".")) s.remove(s.length() - 1);
    return s;
}

String db(float v) {
    char b[16];
    snprintf(b, sizeof b, "%.0f", v);
    return String(b);
}

String date(int64_t ms) {
    if (ms <= 0) return String("");
    time_t secs = (time_t)(ms / 1000);
    struct tm tmv;
    localtime_r(&secs, &tmv);
    char b[40];
    strftime(b, sizeof b, "%a %b %e, %l:%M %p", &tmv);
    String s(b);
    s.replace("  ", " ");
    return s;
}

std::vector<float> parseNumbers(const String &text) {
    std::vector<float> out;
    String cur;
    auto flush = [&]() {
        cur.trim();
        if (cur.length()) {
            cur.replace(',', '.');
            float v = cur.toFloat();
            if (v > 0) out.push_back(v);
        }
        cur = "";
    };
    for (size_t i = 0; i < text.length(); i++) {
        char c = text[i];
        if (c == ',' || c == ';' || c == ' ' || c == '\n' || c == '/') flush();
        else cur += c;
    }
    flush();
    std::sort(out.begin(), out.end());
    return out;
}

String joinNumbers(const std::vector<float> &v) {
    String s;
    for (size_t i = 0; i < v.size(); i++) {
        if (i) s += ", ";
        s += num(v[i]);
    }
    return s;
}
}  // namespace Fmt

// ------------------------------------------------------------------ settings

String TimerSettings::summary() const {
    String s;
    switch (startMode) {
        case StartMode::RANDOM: s = "Random " + Fmt::num(delayMinSec) + "-" + Fmt::num(delayMaxSec) + " s"; break;
        case StartMode::FIXED: s = "Delay " + Fmt::num(fixedDelaySec) + " s"; break;
        case StartMode::INSTANT: s = "Instant start"; break;
        case StartMode::LISTEN: s = "Listen only"; break;
    }
    if (parEnabled && !parTimesSec.empty() && startMode != StartMode::LISTEN) {
        s += " · Par ";
        for (size_t i = 0; i < parTimesSec.size(); i++) {
            if (i) s += "/";
            s += Fmt::t(parTimesSec[i]);
        }
    }
    s += " · Sens " + Fmt::db(thresholdDb) + " dB";
    if (autoStopSec > 0) s += " · Auto-stop " + String(autoStopSec) + "s";
    return s;
}

void TimerSettings::toJson(JsonObject o) const {
    o["mode"] = startModeName(startMode);
    o["delayMin"] = delayMinSec;
    o["delayMax"] = delayMaxSec;
    o["delayFixed"] = fixedDelaySec;
    o["threshold"] = thresholdDb;
    o["echo"] = echoRejectMs;
    o["echoLevel"] = echoLevelFilter;
    o["beepFreq"] = beepFreqHz;
    o["beepDur"] = beepDurationMs;
    o["parOn"] = parEnabled;
    o["pars"] = Fmt::joinNumbers(parTimesSec);
    o["autoStop"] = autoStopSec;
    o["maxShots"] = maxShots;
    o["outdoor"] = outdoorTheme;
    o["micGain"] = micGainDb;
    o["volume"] = beepVolume;
    o["voiceVol"] = voiceVolume;
    o["dryThr"] = dryThresholdDb;
    o["dryGain"] = dryGainDb;
    o["cntThr"] = counterThresholdDb;
    o["cntGain"] = counterGainDb;
    o["voiceGain"] = voiceGainDb;
    o["brightness"] = brightness;
    o["longStop"] = longPressStop;
    o["intro"] = introAnim;
    o["appMode"] = (int)appMode;
    o["match"] = matchName;
    o["uspsaDiv"] = uspsaDivision;
    o["ipscDiv"] = ipscDivision;
    o["uspsaMajor"] = uspsaMajor;
    o["ipscMajor"] = ipscMajor;
    o["issfEvent"] = issfEventKey(issfEvent);
    o["issfLoad"] = issfLoadSec;
    o["counterGoal"] = counterGoal;
}

void TimerSettings::fromJson(JsonObjectConst o) {
    TimerSettings d;
    startMode = startModeFromName(o["mode"] | startModeName(d.startMode));
    delayMinSec = o["delayMin"] | d.delayMinSec;
    delayMaxSec = o["delayMax"] | d.delayMaxSec;
    fixedDelaySec = o["delayFixed"] | d.fixedDelaySec;
    thresholdDb = o["threshold"] | d.thresholdDb;
    echoRejectMs = o["echo"] | d.echoRejectMs;
    echoLevelFilter = o["echoLevel"] | d.echoLevelFilter;
    beepFreqHz = o["beepFreq"] | d.beepFreqHz;
    beepDurationMs = o["beepDur"] | d.beepDurationMs;
    parEnabled = o["parOn"] | d.parEnabled;
    parTimesSec = Fmt::parseNumbers(String((const char *)(o["pars"] | "")));
    autoStopSec = o["autoStop"] | d.autoStopSec;
    maxShots = o["maxShots"] | d.maxShots;
    outdoorTheme = o["outdoor"] | d.outdoorTheme;
    micGainDb = o["micGain"] | d.micGainDb;
    beepVolume = o["volume"] | d.beepVolume;
    voiceVolume = o["voiceVol"] | d.voiceVolume;
    dryThresholdDb = o["dryThr"] | d.dryThresholdDb;
    dryGainDb = o["dryGain"] | d.dryGainDb;
    counterThresholdDb = o["cntThr"] | d.counterThresholdDb;
    counterGainDb = o["cntGain"] | d.counterGainDb;
    voiceGainDb = o["voiceGain"] | d.voiceGainDb;
    brightness = o["brightness"] | d.brightness;
    longPressStop = o["longStop"] | d.longPressStop;
    introAnim = o["intro"] | d.introAnim;
    int am = o["appMode"] | 0;
    appMode = (am >= 0 && am <= 5) ? (AppMode)am : AppMode::TIMER;
    matchName = String((const char *)(o["match"] | ""));
    uspsaDivision = String((const char *)(o["uspsaDiv"] | d.uspsaDivision.c_str()));
    ipscDivision = String((const char *)(o["ipscDiv"] | d.ipscDivision.c_str()));
    uspsaMajor = o["uspsaMajor"] | d.uspsaMajor;
    ipscMajor = o["ipscMajor"] | d.ipscMajor;
    issfEvent = issfEventFromKey(o["issfEvent"] | "rapid_fire");
    issfLoadSec = o["issfLoad"] | d.issfLoadSec;
    counterGoal = o["counterGoal"] | d.counterGoal;
}

// ------------------------------------------------------------------ strings

double ShotString::bestSplit() const {
    double b = 1e9;
    for (size_t i = 0; i < splitCount(); i++) b = std::min(b, split(i));
    return splitCount() ? b : 0;
}

double ShotString::worstSplit() const {
    double w = 0;
    for (size_t i = 0; i < splitCount(); i++) w = std::max(w, split(i));
    return w;
}

double ShotString::avgSplit() const {
    if (!splitCount()) return 0;
    double s = 0;
    for (size_t i = 0; i < splitCount(); i++) s += split(i);
    return s / splitCount();
}

String ShotString::title() const {
    if (stageName.length()) return stageName;
    return "String " + String(number);
}

String ShotString::dateText() const { return Fmt::date(createdAt); }

void ShotString::toJson(JsonObject o) const {
    o["id"] = id;
    o["createdAt"] = createdAt;
    o["device"] = device;
    o["mode"] = startModeName(mode);
    JsonArray arr = o["shots"].to<JsonArray>();
    for (const Shot &s : shots) {
        JsonObject so = arr.add<JsonObject>();
        so["t"] = serialized(String(s.timeSec, 4));
        so["db"] = serialized(String(s.peakDb, 1));
    }
    JsonArray par = o["par"].to<JsonArray>();
    for (float p : parTimesSec) par.add(p);
    o["stage"] = stageName;
    if (hasPoints) o["points"] = points;
    o["penalty"] = penaltySec;
    o["notes"] = notes;
    o["synced"] = beepSynced;
    o["number"] = number;
    o["discipline"] = discipline;
    if (matchName.length()) o["match"] = matchName;
    if (isPractical()) {
        o["division"] = division;
        o["pf"] = major ? "Major" : "Minor";
        o["scored"] = scored;
        JsonObject h = o["hits"].to<JsonObject>();
        h["A"] = hitA;
        h["C"] = hitC;
        h["D"] = hitD;
        h["M"] = miss;
        h["NS"] = noShoot;
        h["Proc"] = procedural;
    }
    if (discipline == "issf") {
        JsonObject i = o["issf"].to<JsonObject>();
        i["event"] = issfEvent;
        i["series"] = seriesNo;
        i["limit"] = timeLimitSec;
        i["late"] = lateShots;
    }
}

void ShotString::fromJson(JsonObjectConst o) {
    id = String((const char *)(o["id"] | ""));
    if (!id.length()) id = newId();
    createdAt = o["createdAt"] | (int64_t)0;
    device = String((const char *)(o["device"] | "esp32"));
    mode = startModeFromName(o["mode"] | "RANDOM");
    shots.clear();
    for (JsonObjectConst s : o["shots"].as<JsonArrayConst>()) shots.push_back({s["t"] | 0.0, s["db"] | 0.0f});
    parTimesSec.clear();
    for (float p : o["par"].as<JsonArrayConst>()) parTimesSec.push_back(p);
    stageName = String((const char *)(o["stage"] | ""));
    hasPoints = o["points"].is<double>();
    points = o["points"] | 0.0;
    penaltySec = o["penalty"] | 0.0;
    notes = String((const char *)(o["notes"] | ""));
    beepSynced = o["synced"] | true;
    number = o["number"] | 0u;
    discipline = String((const char *)(o["discipline"] | "timer"));
    matchName = String((const char *)(o["match"] | ""));
    division = String((const char *)(o["division"] | ""));
    major = strcmp(o["pf"] | "Minor", "Major") == 0;
    scored = o["scored"] | false;
    JsonObjectConst h = o["hits"];
    hitA = h["A"] | 0;
    hitC = h["C"] | 0;
    hitD = h["D"] | 0;
    miss = h["M"] | 0;
    noShoot = h["NS"] | 0;
    procedural = h["Proc"] | 0;
    JsonObjectConst i = o["issf"];
    issfEvent = String((const char *)(i["event"] | ""));
    seriesNo = i["series"] | 0;
    timeLimitSec = i["limit"] | 0.0f;
    lateShots = i["late"] | 0;
}

int ShotString::comstockPoints() const {
    int p = hitA * 5 + hitC * (major ? 4 : 3) + hitD * (major ? 2 : 1) - 10 * (miss + noShoot + procedural);
    return p < 0 ? 0 : p;
}

void ShotString::applyComstock() {
    points = comstockPoints();
    hasPoints = true;
    scored = true;
}

// Same columns as the Android app's CSV export.
String stringsToCsv(const std::vector<ShotString> &list) {
    String sb = "date,stage,device,shot,time_s,split_s,peak_db,total_s,penalty_s,final_s,points,hit_factor\n";
    auto q = [](const String &s) {
        String r = s;
        r.replace("\"", "\"\"");
        return "\"" + r + "\"";
    };
    for (const ShotString &str : list) {
        String hf = str.hasHitFactor() ? String(str.hitFactor(), 4) : String("");
        String pts = str.hasPoints ? Fmt::num(str.points) : String("");
        String date = str.createdAt > 0 ? Fmt::date(str.createdAt) : str.title();
        if (str.shots.empty()) {
            sb += q(date) + "," + q(str.stageName) + "," + str.device + ",0,,,,0.00," + Fmt::num(str.penaltySec) + "," +
                  Fmt::t(str.finalTime()) + "," + pts + "," + hf + "\n";
        }
        for (size_t i = 0; i < str.shots.size(); i++) {
            const Shot &s = str.shots[i];
            String split = i == 0 ? String("") : Fmt::t(s.timeSec - str.shots[i - 1].timeSec);
            sb += q(date) + "," + q(str.stageName) + "," + str.device + "," + String(i + 1) + "," + Fmt::t(s.timeSec) +
                  "," + split + "," + Fmt::db(s.peakDb) + ",";
            sb += Fmt::t(str.rawTime()) + "," + Fmt::num(str.penaltySec) + "," + Fmt::t(str.finalTime()) + "," + pts +
                  "," + hf + "\n";
        }
    }
    return sb;
}

static String csvQ(const String &s) {
    String r = s;
    r.replace("\"", "\"\"");
    return "\"" + r + "\"";
}

static String splitsText(const ShotString &s) {
    String out;
    for (size_t i = 0; i < s.shots.size(); i++) {
        if (i) out += " ";
        out += Fmt::t(i == 0 ? s.shots[0].timeSec : s.shots[i].timeSec - s.shots[i - 1].timeSec);
    }
    return out;
}

String practicalCsv(const std::vector<ShotString> &list, const char *discipline) {
    String sb = "date,match,stage,division,power_factor,time,a,c,d,m,ns,proc,points,hit_factor,shots,first_shot,splits\n";
    // Oldest first reads better in a spreadsheet.
    for (auto it = list.rbegin(); it != list.rend(); ++it) {
        const ShotString &s = *it;
        if (s.discipline != discipline) continue;
        String date = s.createdAt > 0 ? Fmt::date(s.createdAt) : String("");
        String hf = s.hasHitFactor() ? String(s.hitFactor(), 4) : String("");
        sb += csvQ(date) + "," + csvQ(s.matchName) + "," + csvQ(s.title()) + "," + csvQ(s.division) + "," +
              (s.major ? "Major" : "Minor") + "," + Fmt::t(s.finalTime()) + ",";
        if (s.scored)
            sb += String(s.hitA) + "," + s.hitC + "," + s.hitD + "," + s.miss + "," + s.noShoot + "," + s.procedural +
                  "," + String(s.comstockPoints()) + "," + hf + ",";
        else sb += ",,,,,,,,";
        sb += String(s.shots.size()) + "," + Fmt::tOpt(s.hasFirst(), s.firstShot()) + "," + csvQ(splitsText(s)) + "\n";
    }
    return sb;
}

String issfCsv(const std::vector<ShotString> &list) {
    String sb = "date,match,event,series,time_limit_s,shots,late_shots,score,shot_times\n";
    for (auto it = list.rbegin(); it != list.rend(); ++it) {
        const ShotString &s = *it;
        if (s.discipline != "issf") continue;
        String date = s.createdAt > 0 ? Fmt::date(s.createdAt) : String("");
        String times;
        for (size_t i = 0; i < s.shots.size(); i++) {
            if (i) times += " ";
            times += Fmt::t(s.shots[i].timeSec);
        }
        sb += csvQ(date) + "," + csvQ(s.matchName) + "," + csvQ(issfEventLabel(issfEventFromKey(s.issfEvent.c_str()))) +
              "," + String(s.seriesNo) + "," + Fmt::num(s.timeLimitSec) + "," + String(s.shots.size()) + "," +
              String(s.lateShots) + "," + (s.hasPoints ? Fmt::num(s.points) : String("")) + "," + csvQ(times) + "\n";
    }
    return sb;
}

String newId() {
    char b[40];
    uint32_t r[4];
    for (auto &x : r) x = esp_random();
    snprintf(b, sizeof b, "%08lx-%04lx-4%03lx-%04lx-%08lx%04lx", (unsigned long)r[0], (unsigned long)(r[1] >> 16),
             (unsigned long)(r[1] & 0xfff), (unsigned long)((r[2] >> 16) & 0x3fff | 0x8000), (unsigned long)r[3],
             (unsigned long)(r[2] & 0xffff));
    return String(b);
}
