#include "scan.h"

#include <LittleFS.h>
#include <SD.h>

#include <algorithm>
#include <cmath>
#include <string>

#include "board.h"
#include "storage.h"

namespace Scan {

static const size_t MAX_SCANS = 300;

static bool card = false, ready = false;
static String dir;
static std::vector<Summary> L;
static uint32_t nextId = 1, ver = 1;
static File photo;
static uint32_t photoId = 0;

fs::FS &fs() { return card ? (fs::FS &)SD : (fs::FS &)LittleFS; }
bool onCard() { return card; }
uint32_t version() { return ver; }
const std::vector<Summary> &list() { return L; }
static String jsonPath(uint32_t id) { return dir + "/" + String(id) + ".json"; }
String photoPath(uint32_t id) { return dir + "/" + String(id) + ".jpg"; }
static String indexPath() { return dir + "/index.json"; }

static void summaryToJson(const Summary &s, JsonObject j) {
    j["id"] = s.id;
    j["at"] = s.at;
    j["name"] = s.name;
    j["target"] = s.target;
    j["score"] = s.score;
    j["max"] = s.max;
    j["x"] = s.x;
    j["shots"] = s.shots;
    j["group"] = s.group;
    j["photo"] = s.photo;
}
static void summaryFromJson(Summary &s, JsonObjectConst j) {
    s.id = j["id"] | 0u;
    s.at = j["at"] | (int64_t)0;
    s.name = j["name"] | "";
    s.target = j["target"] | "";
    s.score = j["score"] | 0;
    s.max = j["max"] | 0;
    s.x = j["x"] | 0;
    s.shots = j["shots"] | 0;
    s.group = j["group"] | 0.0f;
    s.photo = j["photo"] | false;
}

static bool writeFile(const String &path, const std::string &data) {
    String tmp = path + ".tmp";
    File f = fs().open(tmp, FILE_WRITE);
    if (!f) return false;
    bool ok = f.write((const uint8_t *)data.data(), data.size()) == data.size();
    f.close();
    if (!ok) return false;
    fs().remove(path);
    return fs().rename(tmp, path);
}

static void saveIndex() {
    JsonDocument d;
    JsonArray a = d.to<JsonArray>();
    for (auto &s : L) summaryToJson(s, a.add<JsonObject>());
    std::string out;
    serializeJson(d, out);
    writeFile(indexPath(), out);
    ver++;
}

void begin() {
    card = Storage::sdOk();
    dir = card ? "/stagetimer/scans" : "/scans";
    if (!fs().exists(dir)) fs().mkdir(dir);
    ready = fs().exists(dir);
    L.clear();
    File f = fs().open(indexPath(), FILE_READ);
    if (f) {
        JsonDocument d;
        if (!deserializeJson(d, f))
            for (JsonObjectConst j : d.as<JsonArrayConst>()) {
                Summary s;
                summaryFromJson(s, j);
                if (s.id) L.push_back(s);
            }
        f.close();
    }
    for (auto &s : L) nextId = std::max(nextId, s.id + 1);
}

// Scores the holes again from their positions, so the timer and the phone always agree.
static void scoreHoles(const TargetType &t, float cal, std::vector<Hole> &hs) {
    float closeMm = std::max(0.25f, t.step * 0.05f);
    for (auto &h : hs) {
        float edge = sqrtf(h.x * h.x + h.y * h.y) - cal / 2;  // the hole's edge nearest the centre
        h.score = 0;
        h.close = false;
        for (int r = 10; r > 10 - t.rings; r--) {
            float R = (t.ten + (10 - r) * t.step) / 2;
            if (fabsf(edge - R) < closeMm) h.close = true;
            if (!h.score && edge <= R) h.score = r;
        }
        h.inner = t.innerTen > 0 && edge <= t.innerTen / 2;
        if (t.innerTen > 0 && fabsf(edge - t.innerTen / 2) < closeMm) h.close = true;
    }
}

uint32_t save(JsonObjectConst in, String &err) {
    if (!ready) return err = card ? "SD card not writable" : "No storage", 0;
    const TargetType &t = *targetType(in["target"] | "");
    Detail d;
    d.caliber = in["caliber"] | t.caliber;
    if (d.caliber < 1 || d.caliber > 20) d.caliber = t.caliber;
    for (JsonObjectConst h : in["holes"].as<JsonArrayConst>()) {
        Hole x;
        x.x = h["x"] | 0.0f;
        x.y = h["y"] | 0.0f;
        d.holes.push_back(x);
        if (d.holes.size() >= 200) break;
    }
    scoreHoles(t, d.caliber, d.holes);
    Summary &s = d.s;
    s.id = nextId++;
    s.at = in["at"] | (int64_t)0;
    if (!s.at) s.at = Board::nowMs();
    s.name = in["name"] | "";
    s.name.trim();
    if (!s.name.length()) s.name = "Target " + String(s.id);
    s.target = t.key;
    s.shots = d.holes.size();
    s.max = s.shots * 10;
    float sx = 0, sy = 0;
    for (auto &h : d.holes) {
        s.score += h.score;
        s.x += h.inner;
        sx += h.x;
        sy += h.y;
    }
    if (s.shots) d.mpiX = sx / s.shots, d.mpiY = sy / s.shots;
    for (size_t i = 0; i < d.holes.size(); i++)
        for (size_t j = i + 1; j < d.holes.size(); j++)
            s.group = std::max(s.group, hypotf(d.holes[i].x - d.holes[j].x, d.holes[i].y - d.holes[j].y) + d.caliber);
    d.notes = in["notes"] | "";

    JsonDocument o;
    summaryToJson(s, o.to<JsonObject>());
    o["caliber"] = d.caliber;
    o["mpiX"] = d.mpiX;
    o["mpiY"] = d.mpiY;
    o["notes"] = d.notes;
    if (in["calib"].is<JsonObjectConst>()) o["calib"] = in["calib"];  // where the rings sit on the photo
    JsonArray ha = o["holes"].to<JsonArray>();
    for (auto &h : d.holes) {
        JsonObject j = ha.add<JsonObject>();
        j["x"] = roundf(h.x * 100) / 100;
        j["y"] = roundf(h.y * 100) / 100;
        j["s"] = h.score;
        if (h.inner) j["in"] = true;
        if (h.close) j["close"] = true;
    }
    std::string out;
    serializeJson(o, out);
    if (!writeFile(jsonPath(s.id), out)) return err = "Could not write the scan", 0;
    L.insert(L.begin(), s);
    while (L.size() > MAX_SCANS) {
        fs().remove(jsonPath(L.back().id));
        fs().remove(photoPath(L.back().id));
        L.pop_back();
    }
    saveIndex();
    return s.id;
}

String rawJson(uint32_t id) {
    File f = fs().open(jsonPath(id), FILE_READ);
    if (!f) return "";
    String s = f.readString();
    f.close();
    return s;
}

bool load(uint32_t id, Detail &d) {
    String raw = rawJson(id);
    JsonDocument o;
    if (!raw.length() || deserializeJson(o, raw.c_str())) return false;
    summaryFromJson(d.s, o.as<JsonObjectConst>());
    for (auto &s : L)
        if (s.id == id) d.s.photo = s.photo;
    d.caliber = o["caliber"] | 0.0f;
    d.mpiX = o["mpiX"] | 0.0f;
    d.mpiY = o["mpiY"] | 0.0f;
    d.notes = o["notes"] | "";
    d.holes.clear();
    for (JsonObjectConst j : o["holes"].as<JsonArrayConst>()) {
        Hole h;
        h.x = j["x"] | 0.0f;
        h.y = j["y"] | 0.0f;
        h.score = j["s"] | 0;
        h.inner = j["in"] | false;
        h.close = j["close"] | false;
        d.holes.push_back(h);
    }
    return true;
}

bool setNotes(uint32_t id, const String &notes, const String &name) {
    String raw = rawJson(id);
    JsonDocument o;
    if (!raw.length() || deserializeJson(o, raw.c_str())) return false;
    o["notes"] = notes;
    String n = name;
    n.trim();
    if (n.length()) o["name"] = n;
    std::string out;
    serializeJson(o, out);
    if (!writeFile(jsonPath(id), out)) return false;
    for (auto &s : L)
        if (s.id == id && n.length()) s.name = n;
    saveIndex();
    return true;
}

bool remove(uint32_t id) {
    auto it = std::find_if(L.begin(), L.end(), [id](const Summary &s) { return s.id == id; });
    if (it == L.end()) return false;
    L.erase(it);
    fs().remove(jsonPath(id));
    fs().remove(photoPath(id));
    saveIndex();
    return true;
}

bool photoBegin(uint32_t id) {
    if (photo) photo.close();
    photoId = 0;
    if (std::none_of(L.begin(), L.end(), [id](const Summary &s) { return s.id == id; })) return false;
    if (!card && LittleFS.totalBytes() - LittleFS.usedBytes() < 1024 * 1024) return false;  // keep room for the kit
    photo = fs().open(photoPath(id) + ".tmp", FILE_WRITE);
    if (!photo) return false;
    photoId = id;
    return true;
}
bool photoWrite(const uint8_t *b, size_t n) {
    if (!photo) return false;
    if (photo.write(b, n) != n) {
        photo.close();
        fs().remove(photoPath(photoId) + ".tmp");
        return false;
    }
    return true;
}
bool photoEnd(bool ok) {
    if (!photo) return false;
    photo.close();
    String tmp = photoPath(photoId) + ".tmp";
    if (!ok) {
        fs().remove(tmp);
        return false;
    }
    fs().remove(photoPath(photoId));
    bool r = fs().rename(tmp, photoPath(photoId));
    for (auto &s : L)
        if (s.id == photoId) s.photo = r;
    saveIndex();
    return r;
}

static String q(const String &s) {
    if (s.indexOf(',') < 0 && s.indexOf('"') < 0 && s.indexOf('\n') < 0) return s;
    String x = s;
    x.replace("\"", "\"\"");
    return "\"" + x + "\"";
}
static String when(int64_t ms) {
    if (ms <= 0) return "";
    time_t t = (time_t)(ms / 1000);
    struct tm tm;
    gmtime_r(&t, &tm);
    char b[24];
    snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min);
    return b;
}

String csv() {
    String o = "id,date_utc,name,target,shots,score,max,percent,x_count,group_mm\n";
    for (auto &s : L)
        o += String(s.id) + "," + when(s.at) + "," + q(s.name) + "," + q(targetType(s.target)->name) + "," + s.shots + "," +
             s.score + "," + s.max + "," + (s.max ? String(100.0f * s.score / s.max, 1) : "") + "," + s.x + "," +
             String(s.group, 1) + "\n";
    return o;
}

String holesCsv(uint32_t id) {
    Detail d;
    if (!load(id, d)) return "";
    String o = "scan,name,shot,x_mm,y_mm,distance_mm,score,inner_ten,close_call\n";
    int n = 0;
    for (auto &h : d.holes)
        o += String(id) + "," + q(d.s.name) + "," + (++n) + "," + String(h.x, 2) + "," + String(h.y, 2) + "," +
             String(hypotf(h.x, h.y), 2) + "," + h.score + "," + (h.inner ? "yes" : "") + "," + (h.close ? "yes" : "") + "\n";
    return o;
}

}  // namespace Scan
