#include "storage.h"

#include <FS.h>
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>

#include "board.h"

namespace Storage {

static const char *DIR = "/stagetimer";
static const char *FILE_PATH = "/stagetimer/strings.json";
static const char *TMP_PATH = "/stagetimer/strings.tmp";
static const char *CSV_PATH = "/stagetimer/history.csv";
static constexpr size_t MAX_STRINGS = 500;

static bool sd = false;
static std::vector<ShotString> list;
static Preferences prefs;
static uint32_t ver = 1;

uint32_t version() { return ver; }

bool sdOk() { return sd; }

static void load() {
    list.clear();
    if (!sd || !SD.exists(FILE_PATH)) return;
    File f = SD.open(FILE_PATH, FILE_READ);
    if (!f) return;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return;
    for (JsonObjectConst o : doc.as<JsonArrayConst>()) {
        ShotString s;
        s.fromJson(o);
        list.push_back(s);
        if (list.size() >= MAX_STRINGS) break;
    }
    // Strings saved without a running number (e.g. copied from the phone) get one.
    uint32_t n = 0;
    for (auto &s : list) n = std::max(n, s.number);
    for (auto it = list.rbegin(); it != list.rend(); ++it)
        if (it->number == 0) it->number = ++n;
}

void writeAllJson(Print &out) {
    out.print('[');
    for (size_t i = 0; i < list.size(); i++) {
        if (i) out.print(',');
        JsonDocument doc;
        list[i].toJson(doc.to<JsonObject>());
        serializeJson(doc, out);
    }
    out.print(']');
}

static void commit() {
    ver++;
    if (!sd) return;
    File f = SD.open(TMP_PATH, FILE_WRITE);
    if (!f) return;
    writeAllJson(f);
    f.close();
    SD.remove(FILE_PATH);
    SD.rename(TMP_PATH, FILE_PATH);
}

void begin() {
    prefs.begin("stagetimer", false);
    sd = SD.begin(Pins::SD_CS, SPI, 20000000);
    if (sd && !SD.exists(DIR)) SD.mkdir(DIR);
    load();
}

TimerSettings loadSettings() {
    TimerSettings s;
    String json = prefs.getString("settings", "");
    if (json.length()) {
        JsonDocument doc;
        if (!deserializeJson(doc, json)) s.fromJson(doc.as<JsonObjectConst>());
    }
    return s;
}

void saveSettings(const TimerSettings &s) {
    JsonDocument doc;
    s.toJson(doc.to<JsonObject>());
    String json;
    serializeJson(doc, json);
    if (prefs.getString("settings", "") != json) prefs.putString("settings", json);
}

int tzOffsetMin() { return prefs.getInt("tz", 0); }
void setTzOffsetMin(int m) { prefs.putInt("tz", m); }

const std::vector<ShotString> &strings() { return list; }

const ShotString *get(const String &id) {
    for (auto &s : list)
        if (s.id == id) return &s;
    return nullptr;
}

void save(const ShotString &s) {
    for (auto &x : list) {
        if (x.id == s.id) {
            x = s;
            commit();
            return;
        }
    }
    list.insert(list.begin(), s);
    if (list.size() > MAX_STRINGS) list.pop_back();
    commit();
}

void remove(const String &id) {
    for (auto it = list.begin(); it != list.end(); ++it) {
        if (it->id == id) {
            list.erase(it);
            commit();
            return;
        }
    }
}

uint32_t highestNumber() {
    uint32_t n = 0;
    for (auto &s : list) n = std::max(n, s.number);
    return n;
}

String csv() { return stringsToCsv(list); }

static bool writeFile(const char *path, const String &text) {
    File f = SD.open(path, FILE_WRITE);
    if (!f) return false;
    f.print(text);
    f.close();
    return true;
}

bool exportCsv() {
    if (!sd) return false;
    bool ok = writeFile(CSV_PATH, csv());
    ok &= writeFile("/stagetimer/uspsa.csv", practicalCsv(list, "uspsa"));
    ok &= writeFile("/stagetimer/ipsc.csv", practicalCsv(list, "ipsc"));
    ok &= writeFile("/stagetimer/issf.csv", issfCsv(list));
    return ok;
}

bool writeExport(const char *name, const String &text) {
    if (!sd) return false;
    return writeFile((String(DIR) + "/" + name).c_str(), text);
}

String hotspotSsid() { return prefs.getString("hsSsid", ""); }
String hotspotPass() { return prefs.getString("hsPass", ""); }
void setHotspot(const String &ssid, const String &pass) {
    prefs.putString("hsSsid", ssid);
    prefs.putString("hsPass", pass);
}

uint32_t lifetimeShots() { return prefs.getUInt("lifetime", 0); }
void setLifetimeShots(uint32_t n) { prefs.putUInt("lifetime", n); }

}  // namespace Storage
