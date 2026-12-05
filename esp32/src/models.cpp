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
    o["brightness"] = brightness;
    o["longStop"] = longPressStop;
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
    brightness = o["brightness"] | d.brightness;
    longPressStop = o["longStop"] | d.longPressStop;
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

String newId() {
    char b[40];
    uint32_t r[4];
    for (auto &x : r) x = esp_random();
    snprintf(b, sizeof b, "%08lx-%04lx-4%03lx-%04lx-%08lx%04lx", (unsigned long)r[0], (unsigned long)(r[1] >> 16),
             (unsigned long)(r[1] & 0xfff), (unsigned long)((r[2] >> 16) & 0x3fff | 0x8000), (unsigned long)r[3],
             (unsigned long)(r[2] & 0xffff));
    return String(b);
}
