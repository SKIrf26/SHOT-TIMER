#include "logbook.h"

#include <algorithm>
#include <string>

#include "board.h"
#include "kit_fs.h"
#include "models.h"
#include "safe.h"
#include "storage.h"
#include "timer.h"

namespace Logbook {

static const char *FILE_PATH = "/logbook.json";
static const size_t MAX_ENTRIES = 1000;

static std::vector<Entry> L;
static uint32_t nextId = 1, ver = 1;
static bool dirty = false;
static uint32_t dirtyAt = 0;

static void changed() {
    ver++;
    dirty = true;
    dirtyAt = millis();
}

uint32_t version() { return ver; }
const std::vector<Entry> &entries() { return L; }
const Entry *get(uint32_t id) {
    for (auto &e : L)
        if (e.id == id) return &e;
    return nullptr;
}
const Entry *forString(const String &sid) {
    if (!sid.length()) return nullptr;
    for (auto &e : L)
        if (e.sid == sid) return &e;
    return nullptr;
}

static void entryJson(const Entry &e, JsonObject j) {
    j["id"] = e.id;
    j["at"] = e.at;
    j["sid"] = e.sid;
    j["what"] = e.what;
    j["mode"] = e.mode;
    j["time"] = e.time;
    j["shots"] = e.shots;
    j["first"] = e.first;
    if (e.hasScore) j["score"] = e.score;
    j["kit"] = e.kit;
    j["kitName"] = e.kitName;
    j["counted"] = e.counted;
    j["note"] = e.note;
}

void toJson(JsonObject o) {
    JsonArray a = o["entries"].to<JsonArray>();
    for (auto &e : L) entryJson(e, a.add<JsonObject>());
    JsonArray k = o["kits"].to<JsonArray>();
    for (auto &x : Safe::kits()) {
        JsonObject j = k.add<JsonObject>();
        j["id"] = x.id;
        j["name"] = x.name;
    }
    o["activeKit"] = Safe::activeKit();
}

static void save() {
    JsonDocument d;
    JsonArray a = d["entries"].to<JsonArray>();
    for (auto &e : L) entryJson(e, a.add<JsonObject>());
    d["next"] = nextId;
    std::string s;
    serializeJson(d, s);
    KitFs::write(FILE_PATH, String(s.c_str()));
    if (Storage::sdOk()) Storage::writeExport("logbook.csv", csv());  // ready to copy off the card
    dirty = false;
}

void begin() {
    String s = KitFs::read(FILE_PATH);
    JsonDocument d;
    if (!s.length() || deserializeJson(d, s.c_str())) return;
    nextId = d["next"] | 1;
    for (JsonObjectConst j : d["entries"].as<JsonArrayConst>()) {
        Entry e;
        e.id = j["id"] | 0u;
        e.at = j["at"] | (int64_t)0;
        e.sid = j["sid"] | "";
        e.what = j["what"] | "";
        e.mode = j["mode"] | "";
        e.time = j["time"] | 0.0f;
        e.shots = j["shots"] | 0;
        e.first = j["first"] | 0.0f;
        e.hasScore = j["score"].is<float>();
        e.score = j["score"] | 0.0f;
        e.kit = j["kit"] | 0u;
        e.kitName = j["kitName"] | "";
        e.counted = j["counted"] | 0u;
        e.note = j["note"] | "";
        if (e.id) L.push_back(e);
        nextId = std::max(nextId, e.id + 1);
    }
}

void loop() {
    if (dirty && millis() - dirtyAt > 800 && !Timer::state().isActive()) save();
}

static const char *modeLabel(const String &key) {
    for (int m = 0; m <= (int)AppMode::DRILLS; m++)
        if (key == appModeKey((AppMode)m)) return appModeLabel((AppMode)m);
    return "Shot timer";
}

Entry draft(const ShotString &s) {
    Entry e;
    e.id = 0;
    e.at = s.createdAt ? s.createdAt : Board::nowMs();
    e.sid = s.id;
    e.what = s.stageName.length() ? s.stageName : "String " + String(s.number);
    e.mode = modeLabel(s.discipline);
    e.time = s.rawTime();
    e.shots = s.shots.size();
    e.first = s.hasFirst() ? s.firstShot() : 0;
    if (s.hasPoints) {
        e.hasScore = true;
        e.score = s.points;
    }
    e.counted = Safe::countedKitFor(s.id);
    e.kit = e.counted ? e.counted : Safe::activeKit();
    return e;
}

uint32_t save(const Entry &src) {
    Entry e = src;
    if (const Safe::SafeKit *k = Safe::kit(e.kit)) e.kitName = k->name;
    else if (!e.kit) e.kitName = "";
    // Rounds follow the kit: move them from the kit they were counted against to the one picked.
    if (e.kit != e.counted && e.shots > 0) {
        if (e.counted) {
            Safe::moveRounds(e.counted, e.kit, e.shots);
            e.counted = e.kit;
        } else if (e.kit && !src.id && Timer::micProfile() == Timer::MicProfile::LIVE) {
            // Not counted yet (counting was off): a live-fire string counts against the kit picked here.
            Safe::moveRounds(0, e.kit, e.shots);
            e.counted = e.kit;
        }
    }
    if (Entry *cur = const_cast<Entry *>(get(e.id))) *cur = e;
    else {
        e.id = nextId++;
        L.insert(L.begin(), e);
        if (L.size() > MAX_ENTRIES) L.pop_back();
    }
    changed();
    return e.id;
}

void remove(uint32_t id) {
    auto it = std::remove_if(L.begin(), L.end(), [id](const Entry &e) { return e.id == id; });
    if (it == L.end()) return;
    L.erase(it, L.end());
    changed();
}

static String q(const String &s) {
    if (s.indexOf(',') < 0 && s.indexOf('"') < 0 && s.indexOf('\n') < 0) return s;
    String x = s;
    x.replace("\"", "\"\"");
    return "\"" + x + "\"";
}

String csv() {
    String o = "date_utc,time_utc,what,mode,elapsed_s,shots,first_shot_s,score,kit,note\n";
    for (auto &e : L) {
        String d, t;
        if (e.at > 0) {
            time_t tt = (time_t)(e.at / 1000);
            struct tm tm;
            gmtime_r(&tt, &tm);
            char b[16];
            snprintf(b, sizeof b, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
            d = b;
            snprintf(b, sizeof b, "%02d:%02d", tm.tm_hour, tm.tm_min);
            t = b;
        }
        o += d + "," + t + "," + q(e.what) + "," + q(e.mode) + "," + String(e.time, 2) + "," + e.shots + "," +
             (e.shots ? String(e.first, 2) : "") + "," + (e.hasScore ? String(e.score, 2) : "") + "," + q(e.kitName) + "," +
             q(e.note) + "\n";
    }
    return o;
}

bool applyOp(JsonObjectConst o, String &err) {
    String op = o["op"] | "";
    uint32_t id = o["id"] | 0u;
    const Entry *cur = get(id);
    if (op == "log.del") {
        if (!cur) return err = "No such entry", false;
        remove(id);
        return true;
    }
    if (op == "log.set") {
        if (!cur) return err = "No such entry", false;
        Entry e = *cur;
        if (o["score"].is<float>()) {
            e.hasScore = true;
            e.score = o["score"];
        } else if (o["clearScore"] | false) e.hasScore = false;
        if (o["kit"].is<unsigned>()) e.kit = o["kit"];
        if (o["note"].is<const char *>()) e.note = o["note"].as<const char *>();
        save(e);
        return true;
    }
    return err = "Unknown op", false;
}

}  // namespace Logbook
