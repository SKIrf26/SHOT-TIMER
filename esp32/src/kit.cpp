#include "kit.h"

#include <algorithm>
#include <string>

#include "board.h"
#include "kit_fs.h"
#include "storage.h"
#include "timer.h"

namespace Kit {

static const char *FILE_PATH = "/kit.json";

static std::vector<Profile> P;
static std::vector<Issue> I;
static std::vector<Supply> SUP;
static std::vector<PackItem> PK;
static std::vector<Score> SC;
static uint32_t active = 0, nextId = 1, ver = 1;
static bool dirty = false;
static uint32_t dirtyAt = 0;

static const char *PACK_KEYS[] = {"", "packed", "back", "missing", "used", "lent"};
static const char *PACK_LABELS[] = {"", "Packed", "Back in the bag", "Missing", "Used up", "Lent out"};
const char *packStateLabel(PackState s) { return PACK_LABELS[(int)s]; }
static PackState packFromKey(const char *k) {
    for (int i = 0; i < 6; i++)
        if (k && !strcmp(k, PACK_KEYS[i])) return (PackState)i;
    return PackState::NONE;
}
static const char *SCORE_KEYS[] = {"", "pending", "posted"};
static ScoreState scoreFromKey(const char *k) {
    for (int i = 0; i < 3; i++)
        if (k && !strcmp(k, SCORE_KEYS[i])) return (ScoreState)i;
    return ScoreState::NONE;
}

static void changed() {
    ver++;
    dirty = true;
    dirtyAt = millis();
}

template <class T> static T *find(std::vector<T> &v, uint32_t id) {
    for (auto &x : v)
        if (x.id == id) return &x;
    return nullptr;
}
template <class T> static bool erase(std::vector<T> &v, uint32_t id) {
    auto it = std::remove_if(v.begin(), v.end(), [id](const T &x) { return x.id == id; });
    bool any = it != v.end();
    v.erase(it, v.end());
    return any;
}

// ------------------------------------------------------------------ load / save

static void seed() {
    uint32_t pistol = addProfile("Pistol"), rifle = addProfile("Rifle");
    active = pistol;
    for (const char *n : {"Pasters", "Targets", "Staples", "Spare AA / AAA cells", "CR2032 cells"}) addSupply(n, false);
    for (const char *n : {"Ear protection", "Red dot / optic", "Weapon light", "Camera", "Shot timer"}) addSupply(n, true);
    for (const char *n : {"Eye protection", "Ear protection", "Ammo", "Target stands", "Stapler", "First aid kit",
                          "Water", "Shot timer"})
        addPackItem(n, 0);
    for (const char *n : {"Pistol", "Holster", "Mag pouches", "Magazines (4)", "Belt"}) addPackItem(n, pistol);
    for (const char *n : {"Rifle", "Magazines (3)", "Sling", "Rear bag", "Spotting scope"}) addPackItem(n, rifle);
}

static void fromJson(JsonObjectConst o) {
    P.clear();
    I.clear();
    SUP.clear();
    PK.clear();
    SC.clear();
    nextId = o["next"] | 1;
    active = o["active"] | 0;
    for (JsonObjectConst x : o["profiles"].as<JsonArrayConst>()) P.push_back({x["id"] | 0u, x["name"] | ""});
    for (JsonObjectConst x : o["issues"].as<JsonArrayConst>()) {
        Issue i;
        i.id = x["id"] | 0u;
        i.at = x["at"] | (int64_t)0;
        i.profile = x["profile"] | 0u;
        i.item = x["item"] | "";
        i.stage = x["stage"] | "";
        i.stringId = x["sid"] | "";
        i.text = x["text"] | "";
        i.voice = x["voice"] | false;
        i.done = x["done"] | false;
        I.push_back(i);
    }
    for (JsonObjectConst x : o["supplies"].as<JsonArrayConst>())
        SUP.push_back({x["id"] | 0u, x["name"] | "", x["battery"] | false, x["flagged"] | false});
    for (JsonObjectConst x : o["pack"].as<JsonArrayConst>()) {
        PackItem p;
        p.id = x["id"] | 0u;
        p.profile = x["profile"] | 0u;
        p.name = x["name"] | "";
        p.state = packFromKey(x["state"] | "");
        p.lentTo = x["lentTo"] | "";
        p.need = x["need"] | "";
        PK.push_back(p);
    }
    for (JsonObjectConst x : o["scores"].as<JsonArrayConst>()) {
        Score s;
        s.stringId = x["sid"] | "";
        s.state = scoreFromKey(x["state"] | "");
        s.hf = x["hf"] | 0.0f;
        s.points = x["points"] | 0.0f;
        s.place = x["place"] | 0;
        s.note = x["note"] | "";
        SC.push_back(s);
    }
    uint32_t hi = 0;
    for (auto &x : P) hi = max(hi, x.id);
    for (auto &x : I) hi = max(hi, x.id);
    for (auto &x : SUP) hi = max(hi, x.id);
    for (auto &x : PK) hi = max(hi, x.id);
    if (nextId <= hi) nextId = hi + 1;
}

void toJson(JsonObject o) {
    o["next"] = nextId;
    o["active"] = active;
    JsonArray a = o["profiles"].to<JsonArray>();
    for (auto &x : P) {
        JsonObject j = a.add<JsonObject>();
        j["id"] = x.id;
        j["name"] = x.name;
    }
    a = o["issues"].to<JsonArray>();
    for (auto &x : I) {
        JsonObject j = a.add<JsonObject>();
        j["id"] = x.id;
        j["at"] = x.at;
        j["profile"] = x.profile;
        j["item"] = x.item;
        j["stage"] = x.stage;
        j["sid"] = x.stringId;
        j["text"] = x.text;
        j["voice"] = x.voice;
        j["done"] = x.done;
    }
    a = o["supplies"].to<JsonArray>();
    for (auto &x : SUP) {
        JsonObject j = a.add<JsonObject>();
        j["id"] = x.id;
        j["name"] = x.name;
        j["battery"] = x.battery;
        j["flagged"] = x.flagged;
    }
    a = o["pack"].to<JsonArray>();
    for (auto &x : PK) {
        JsonObject j = a.add<JsonObject>();
        j["id"] = x.id;
        j["profile"] = x.profile;
        j["name"] = x.name;
        j["state"] = PACK_KEYS[(int)x.state];
        j["lentTo"] = x.lentTo;
        j["need"] = x.need;
    }
    a = o["scores"].to<JsonArray>();
    for (auto &x : SC) {
        JsonObject j = a.add<JsonObject>();
        j["sid"] = x.stringId;
        j["state"] = SCORE_KEYS[(int)x.state];
        j["hf"] = x.hf;
        j["points"] = x.points;
        j["place"] = x.place;
        j["note"] = x.note;
    }
}

static void save() {
    JsonDocument d;
    toJson(d.to<JsonObject>());
    std::string s;
    serializeJson(d, s);
    KitFs::write(FILE_PATH, String(s.c_str()));
    dirty = false;
}

void begin() {
    KitFs::begin();  // includes a guard that wipes the kit storage if it keeps failing at start-up
    String s = KitFs::read(FILE_PATH);
    JsonDocument d;
    if (s.length() && !deserializeJson(d, s.c_str())) fromJson(d.as<JsonObjectConst>());
    if (P.empty()) {
        seed();
        save();
    }
    // Voice notes: keep the good ones, repair notes cut short by a restart, drop broken or orphaned files.
    bool fixed = false;
    for (auto &i : I) {
        bool v = KitFs::voiceCheck(voicePath(i.id));
        if (v != i.voice) {
            i.voice = v;
            fixed = true;
        }
    }
    KitFs::removeOrphans([](uint32_t id) { return find(I, id) != nullptr; });
    if (fixed) save();
    KitFs::bootDone();
}

void loop() {
    KitFs::loop();
    if (dirty && millis() - dirtyAt > 800 && !Timer::state().isActive()) save();
}

uint32_t version() { return ver; }

// ------------------------------------------------------------------ getters

const std::vector<Profile> &profiles() { return P; }
uint32_t activeProfile() { return active; }
String profileName(uint32_t id) {
    for (auto &p : P)
        if (p.id == id) return p.name;
    return "";
}
const std::vector<Issue> &issues() { return I; }
const std::vector<Supply> &supplies() { return SUP; }
const std::vector<PackItem> &pack() { return PK; }
const Score *score(const String &sid) {
    for (auto &s : SC)
        if (s.stringId == sid) return &s;
    return nullptr;
}
bool packApplies(const PackItem &p) { return p.profile == 0 || p.profile == active; }

// ------------------------------------------------------------------ changes

void selectProfile(uint32_t id) {
    if (!find(P, id)) return;
    active = id;
    changed();
}

uint32_t addProfile(const String &name) {
    uint32_t id = nextId++;
    P.push_back({id, name});
    changed();
    return id;
}

String currentStage(String *sid) {
    const auto &all = Storage::strings();
    if (sid) *sid = "";
    if (all.empty()) return "";
    const ShotString &s = all.front();
    int64_t now = Board::nowMs();
    if (s.createdAt && now && now - s.createdAt > 6LL * 3600 * 1000) return "";
    if (sid) *sid = s.id;
    if (s.stageName.length()) return s.stageName;
    return "String " + String(s.number);
}

uint32_t addIssue(const String &item, const String &text) {
    Issue i;
    i.id = nextId++;
    i.at = Board::nowMs();
    i.profile = active;
    i.item = item;
    i.text = text;
    i.stage = currentStage(&i.stringId);
    I.insert(I.begin(), i);
    changed();
    return i.id;
}

void setIssueDone(uint32_t id, bool done) {
    if (Issue *i = find(I, id)) {
        i->done = done;
        changed();
    }
}
void setIssueVoice(uint32_t id, bool v) {
    if (Issue *i = find(I, id)) {
        i->voice = v;
        changed();
    }
}
void removeIssue(uint32_t id) {
    forgetVoice(id);
    if (erase(I, id)) {
        KitFs::remove(voicePath(id));
        changed();
    }
}

void toggleSupply(uint32_t id) {
    if (Supply *s = find(SUP, id)) {
        s->flagged = !s->flagged;
        changed();
    }
}
uint32_t addSupply(const String &name, bool battery) {
    uint32_t id = nextId++;
    SUP.push_back({id, name, battery, false});
    changed();
    return id;
}
void removeSupply(uint32_t id) {
    if (erase(SUP, id)) changed();
}

uint32_t addPackItem(const String &name, uint32_t profile) {
    PackItem p;
    p.id = nextId++;
    p.profile = profile;
    p.name = name;
    PK.push_back(p);
    changed();
    return p.id;
}
void setPackState(uint32_t id, PackState s, const String &lentTo) {
    if (PackItem *p = find(PK, id)) {
        p->state = s;
        if (s == PackState::LENT) p->lentTo = lentTo;
        if (s == PackState::PACKED || s == PackState::BACK) {
            p->need = "";
            p->lentTo = "";
        }
        changed();
    }
}
void removePackItem(uint32_t id) {
    if (erase(PK, id)) changed();
}

void startNextList() {
    for (auto &p : PK) {
        switch (p.state) {
            case PackState::MISSING: p.need = "Missing last time"; break;
            case PackState::USED: p.need = "Used up: restock"; break;
            case PackState::LENT: p.need = "Lent to " + (p.lentTo.length() ? p.lentTo : String("someone")); break;
            default: break;  // keep any older reminder until the item is packed
        }
        p.state = PackState::NONE;
    }
    changed();
}

void setScore(const Score &s) {
    for (auto &x : SC)
        if (x.stringId == s.stringId) {
            x = s;
            changed();
            return;
        }
    SC.push_back(s);
    changed();
}

std::vector<String> restockList() {
    std::vector<String> out;
    for (auto &s : SUP)
        if (s.flagged) out.push_back((s.battery ? "Charge: " : "Restock: ") + s.name);
    for (auto &p : PK) {
        if (p.state == PackState::MISSING || p.state == PackState::USED || p.state == PackState::LENT)
            out.push_back(p.name + " (" + (p.state == PackState::LENT ? "lent to " + p.lentTo : String(packStateLabel(p.state))) + ")");
        else if (p.need.length() && p.state != PackState::PACKED)
            out.push_back(p.name + " (" + p.need + ")");
    }
    return out;
}

// ------------------------------------------------------------------ scorecard

std::vector<String> matches() {
    std::vector<String> out;
    for (auto &s : Storage::strings()) {
        if (!s.matchName.length()) continue;
        if (std::find(out.begin(), out.end(), s.matchName) == out.end()) out.push_back(s.matchName);
    }
    return out;
}

std::vector<const ShotString *> matchStrings(const String &m) {
    std::vector<const ShotString *> out;
    for (auto &s : Storage::strings())
        if (s.matchName == m) out.push_back(&s);
    std::reverse(out.begin(), out.end());  // oldest (stage 1) first
    return out;
}

static String csvField(const String &s) {
    if (s.indexOf(',') < 0 && s.indexOf('"') < 0) return s;
    String q = s;
    q.replace("\"", "\"\"");
    return "\"" + q + "\"";
}

String scorecardCsv(const String &m) {
    String o = "match,stage,discipline,division,time_s,penalty_s,timer_points,timer_hf,score_status,posted_hf,"
               "posted_points,place,note\n";
    for (const ShotString *s : matchStrings(m)) {
        const Score *sc = score(s->id);
        o += csvField(m) + "," + csvField(s->stageName.length() ? s->stageName : "String " + String(s->number)) + "," +
             s->discipline + "," + csvField(s->division) + "," + String(s->rawTime(), 2) + "," +
             String(s->penaltySec, 2) + "," + (s->hasPoints ? String(s->points, 0) : "") + "," +
             (s->hasHitFactor() ? String(s->hitFactor(), 4) : "") + ",";
        if (sc && sc->state == ScoreState::POSTED)
            o += String("posted,") + String(sc->hf, 4) + "," + String(sc->points, 2) + "," +
                 (sc->place ? String(sc->place) : "") + "," + csvField(sc->note);
        else o += String(sc && sc->state == ScoreState::PENDING ? "pending" : "") + ",,,," + (sc ? csvField(sc->note) : "");
        o += "\n";
    }
    return o;
}

// ------------------------------------------------------------------ phone app

bool applyOp(JsonObjectConst o, String &err) {
    String op = o["op"] | "";
    uint32_t id = o["id"] | 0u;
    String name = o["name"] | "";
    name.trim();
    if (op == "profile.select") selectProfile(id);
    else if (op == "profile.add") {
        if (!name.length()) return err = "name", false;
        selectProfile(addProfile(name));
    } else if (op == "profile.rename") {
        if (Profile *p = find(P, id)) {
            p->name = name;
            changed();
        }
    } else if (op == "profile.del") {
        if (P.size() <= 1) return err = "Keep at least one profile", false;
        erase(P, id);
        for (auto &x : PK)
            if (x.profile == id) x.profile = 0;
        if (active == id) active = P.front().id;
        changed();
    } else if (op == "issue.add") {
        uint32_t nid = addIssue(o["item"] | "", o["text"] | "");
        if (o["stage"].is<const char *>())
            if (Issue *i = find(I, nid)) i->stage = o["stage"] | "";
    } else if (op == "issue.done") setIssueDone(id, o["done"] | true);
    else if (op == "issue.text") {
        if (Issue *i = find(I, id)) {
            i->text = o["text"] | "";
            changed();
        }
    } else if (op == "issue.del") removeIssue(id);
    else if (op == "supply.toggle") toggleSupply(id);
    else if (op == "supply.add") {
        if (!name.length()) return err = "name", false;
        addSupply(name, o["battery"] | false);
    } else if (op == "supply.del") removeSupply(id);
    else if (op == "pack.add") {
        if (!name.length()) return err = "name", false;
        addPackItem(name, o["profile"] | 0u);
    } else if (op == "pack.state") setPackState(id, packFromKey(o["state"] | ""), o["lentTo"] | "");
    else if (op == "pack.del") removePackItem(id);
    else if (op == "pack.next") startNextList();
    else if (op == "score.set") {
        Score s;
        s.stringId = o["sid"] | "";
        if (!Storage::get(s.stringId)) return err = "No such string", false;
        s.state = scoreFromKey(o["state"] | "");
        s.hf = o["hf"] | 0.0f;
        s.points = o["points"] | 0.0f;
        s.place = o["place"] | 0;
        s.note = o["note"] | "";
        setScore(s);
    } else return err = "Unknown op", false;
    return true;
}

String voicePath(uint32_t id) { return "/v" + String(id) + ".wav"; }

}  // namespace Kit
