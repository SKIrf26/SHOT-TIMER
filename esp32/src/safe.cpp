#include "safe.h"

#include <algorithm>
#include <string>

#include "board.h"
#include "kit_fs.h"
#include "models.h"
#include "timer.h"

namespace Safe {

static const char *FILE_PATH = "/safe.json";
static const int MAX_LOG = 300;

static std::vector<Item> IT;
static std::vector<Ammo> AM;
static std::vector<SafeKit> KT;
static std::vector<Task> TK;
static std::vector<LogEntry> LG;
static uint32_t active = 0, nextId = 1, ver = 1;
static bool dirty = false;
static uint32_t dirtyAt = 0;

static const char *KIND_KEYS[] = {"firearm", "accessory", "gear"};
static const char *KIND_LABELS[] = {"Firearm", "Accessory", "Gear"};
const char *kindLabel(Kind k) { return KIND_LABELS[(int)k]; }
static Kind kindFromKey(const char *k) {
    for (int i = 0; i < 3; i++)
        if (k && !strcmp(k, KIND_KEYS[i])) return (Kind)i;
    return Kind::GEAR;
}

static void changed() {
    ver++;
    dirty = true;
    dirtyAt = millis();
}

template <class T> static T *findIn(std::vector<T> &v, uint32_t id) {
    for (auto &x : v)
        if (x.id == id) return &x;
    return nullptr;
}
template <class T> static bool eraseIn(std::vector<T> &v, uint32_t id) {
    auto it = std::remove_if(v.begin(), v.end(), [id](const T &x) { return x.id == id; });
    bool any = it != v.end();
    v.erase(it, v.end());
    return any;
}

// ------------------------------------------------------------------ load / save

static void fromJson(JsonObjectConst o) {
    IT.clear();
    AM.clear();
    KT.clear();
    TK.clear();
    LG.clear();
    nextId = o["next"] | 1;
    active = o["active"] | 0;
    for (JsonObjectConst x : o["items"].as<JsonArrayConst>()) {
        Item i;
        i.id = x["id"] | 0u;
        i.kind = kindFromKey(x["kind"] | "");
        i.name = x["name"] | "";
        i.make = x["make"] | "";
        i.model = x["model"] | "";
        i.serial = x["serial"] | "";
        i.caliber = x["cal"] | "";
        i.notes = x["notes"] | "";
        i.rounds = x["rounds"] | 0u;
        i.added = x["added"] | (int64_t)0;
        IT.push_back(i);
    }
    for (JsonObjectConst x : o["ammo"].as<JsonArrayConst>())
        AM.push_back({x["id"] | 0u, x["cal"] | "", x["name"] | "", x["count"] | 0, x["low"] | 0});
    for (JsonObjectConst x : o["kits"].as<JsonArrayConst>()) {
        SafeKit k;
        k.id = x["id"] | 0u;
        k.name = x["name"] | "";
        k.firearm = x["firearm"] | 0u;
        k.ammo = x["ammo"] | 0u;
        for (uint32_t v : x["items"].as<JsonArrayConst>()) k.items.push_back(v);
        KT.push_back(k);
    }
    for (JsonObjectConst x : o["tasks"].as<JsonArrayConst>()) {
        Task t;
        t.id = x["id"] | 0u;
        t.item = x["item"] | 0u;
        t.name = x["name"] | "";
        t.everyRounds = x["everyRounds"] | 0u;
        t.everyDays = x["everyDays"] | 0u;
        t.lastRounds = x["lastRounds"] | 0u;
        t.lastAt = x["lastAt"] | (int64_t)0;
        TK.push_back(t);
    }
    for (JsonObjectConst x : o["log"].as<JsonArrayConst>())
        LG.push_back({x["id"] | 0u, x["item"] | 0u, x["at"] | (int64_t)0, x["rounds"] | 0u, x["text"] | ""});
    uint32_t hi = 0;
    for (auto &x : IT) hi = std::max(hi, x.id);
    for (auto &x : AM) hi = std::max(hi, x.id);
    for (auto &x : KT) hi = std::max(hi, x.id);
    for (auto &x : TK) hi = std::max(hi, x.id);
    for (auto &x : LG) hi = std::max(hi, x.id);
    if (nextId <= hi) nextId = hi + 1;
}

static void store(JsonObject o, bool withStatus) {
    o["next"] = nextId;
    o["active"] = active;
    JsonArray a = o["items"].to<JsonArray>();
    for (auto &x : IT) {
        JsonObject j = a.add<JsonObject>();
        j["id"] = x.id;
        j["kind"] = KIND_KEYS[(int)x.kind];
        j["name"] = x.name;
        j["make"] = x.make;
        j["model"] = x.model;
        j["serial"] = x.serial;
        j["cal"] = x.caliber;
        j["notes"] = x.notes;
        j["rounds"] = x.rounds;
        j["added"] = x.added;
    }
    a = o["ammo"].to<JsonArray>();
    for (auto &x : AM) {
        JsonObject j = a.add<JsonObject>();
        j["id"] = x.id;
        j["cal"] = x.caliber;
        j["name"] = x.name;
        j["count"] = x.count;
        j["low"] = x.low;
    }
    a = o["kits"].to<JsonArray>();
    for (auto &x : KT) {
        JsonObject j = a.add<JsonObject>();
        j["id"] = x.id;
        j["name"] = x.name;
        j["firearm"] = x.firearm;
        j["ammo"] = x.ammo;
        JsonArray ia = j["items"].to<JsonArray>();
        for (uint32_t v : x.items) ia.add(v);
    }
    a = o["tasks"].to<JsonArray>();
    for (auto &x : TK) {
        JsonObject j = a.add<JsonObject>();
        j["id"] = x.id;
        j["item"] = x.item;
        j["name"] = x.name;
        j["everyRounds"] = x.everyRounds;
        j["everyDays"] = x.everyDays;
        j["lastRounds"] = x.lastRounds;
        j["lastAt"] = x.lastAt;
        if (withStatus) {
            TaskStatus s = status(x);
            static const char *D[] = {"ok", "soon", "due"};
            j["due"] = D[(int)s.due];
            j["progress"] = s.progress;
            j["roundsSince"] = s.roundsSince;
            j["daysSince"] = s.daysSince;
        }
    }
    a = o["log"].to<JsonArray>();
    for (auto &x : LG) {
        JsonObject j = a.add<JsonObject>();
        j["id"] = x.id;
        j["item"] = x.item;
        j["at"] = x.at;
        j["rounds"] = x.rounds;
        j["text"] = x.text;
    }
}

void toJson(JsonObject o) { store(o, true); }

static void save() {
    JsonDocument d;
    store(d.to<JsonObject>(), false);
    std::string s;
    serializeJson(d, s);
    KitFs::write(FILE_PATH, String(s.c_str()));
    dirty = false;
}

void begin() {
    String s = KitFs::read(FILE_PATH);
    JsonDocument d;
    if (s.length() && !deserializeJson(d, s.c_str())) fromJson(d.as<JsonObjectConst>());
}

void loop() {
    if (dirty && millis() - dirtyAt > 800 && !Timer::state().isActive()) save();
}

uint32_t version() { return ver; }

// ------------------------------------------------------------------ getters

const std::vector<Item> &items() { return IT; }
const std::vector<Ammo> &ammo() { return AM; }
const std::vector<SafeKit> &kits() { return KT; }
const std::vector<Task> &tasks() { return TK; }
const std::vector<LogEntry> &log() { return LG; }
const Item *item(uint32_t id) { return findIn(IT, id); }
const Ammo *ammoById(uint32_t id) { return findIn(AM, id); }
const SafeKit *kit(uint32_t id) { return findIn(KT, id); }
uint32_t activeKit() { return findIn(KT, active) ? active : 0; }

String itemTitle(const Item &i) {
    if (i.name.length()) return i.name;
    String t = i.make;
    if (i.model.length()) t += (t.length() ? " " : "") + i.model;
    return t.length() ? t : String(kindLabel(i.kind));
}
String ammoTitle(const Ammo &a) {
    String t = a.caliber;
    if (a.name.length()) t += (t.length() ? " " : "") + a.name;
    return t.length() ? t : String("Ammo");
}
String kitSummary(const SafeKit &k) {
    String s;
    if (const Item *f = item(k.firearm)) s = itemTitle(*f);
    String acc;
    for (uint32_t id : k.items)
        if (const Item *i = item(id)) acc += (acc.length() ? ", " : "") + itemTitle(*i);
    if (acc.length()) s += (s.length() ? " + " : "") + acc;
    if (const Ammo *a = ammoById(k.ammo)) s += (s.length() ? "  \xC2\xB7  " : "") + ammoTitle(*a);
    return s;
}

TaskStatus status(const Task &t) {
    TaskStatus s;
    const Item *i = item(t.item);
    uint32_t r = i ? i->rounds : 0;
    s.roundsSince = r > t.lastRounds ? r - t.lastRounds : 0;
    int64_t now = Board::nowMs();
    if (now > 0 && t.lastAt > 0 && now >= t.lastAt) s.daysSince = (int)((now - t.lastAt) / 86400000LL);
    if (t.everyRounds) s.progress = std::max(s.progress, (float)s.roundsSince / t.everyRounds);
    if (t.everyDays && s.daysSince >= 0) s.progress = std::max(s.progress, (float)s.daysSince / t.everyDays);
    s.due = s.progress >= 1.0f ? Due::DUE : s.progress >= 0.8f ? Due::SOON : Due::OK;
    return s;
}

int dueCount(Due atLeast) {
    int n = 0;
    for (auto &t : TK)
        if (status(t).due >= atLeast) n++;
    return n;
}

int lowAmmoCount() {
    int n = 0;
    for (auto &a : AM)
        if (a.low > 0 && a.count <= a.low) n++;
    return n;
}

std::vector<const Task *> tasksByDue() {
    std::vector<std::pair<float, const Task *>> v;
    for (auto &t : TK) v.push_back({status(t).progress, &t});
    std::stable_sort(v.begin(), v.end(), [](const std::pair<float, const Task *> &a, const std::pair<float, const Task *> &b) {
        return a.first > b.first;
    });
    std::vector<const Task *> out;
    for (auto &p : v) out.push_back(p.second);
    return out;
}

// ------------------------------------------------------------------ changes

uint32_t addItem(const Item &src) {
    Item i = src;
    i.id = nextId++;
    if (!i.added) i.added = Board::nowMs();
    IT.push_back(i);
    if (i.kind == Kind::FIREARM) {
        struct D {
            const char *n;
            uint32_t r, d;
        };
        for (D d : {D{"Clean", 500, 90}, D{"Lubricate", 250, 30}, D{"Recoil spring", 5000, 0}}) {
            Task t;
            t.item = i.id;
            t.name = d.n;
            t.everyRounds = d.r;
            t.everyDays = d.d;
            t.lastRounds = i.rounds;
            t.lastAt = Board::nowMs();
            addTask(t);
        }
    }
    changed();
    return i.id;
}

void updateItem(const Item &src) {
    if (Item *i = findIn(IT, src.id)) {
        *i = src;
        changed();
    }
}

void removeItem(uint32_t id) {
    if (!eraseIn(IT, id)) return;
    TK.erase(std::remove_if(TK.begin(), TK.end(), [id](const Task &t) { return t.item == id; }), TK.end());
    LG.erase(std::remove_if(LG.begin(), LG.end(), [id](const LogEntry &l) { return l.item == id; }), LG.end());
    for (auto &k : KT) {
        if (k.firearm == id) k.firearm = 0;
        k.items.erase(std::remove(k.items.begin(), k.items.end(), id), k.items.end());
    }
    changed();
}

void addRounds(uint32_t itemId, int32_t n) {
    if (Item *i = findIn(IT, itemId)) {
        int64_t r = (int64_t)i->rounds + n;
        i->rounds = r < 0 ? 0 : (uint32_t)r;
        changed();
    }
}

uint32_t addAmmo(const Ammo &src) {
    Ammo a = src;
    a.id = nextId++;
    AM.push_back(a);
    changed();
    return a.id;
}
void updateAmmo(const Ammo &src) {
    if (Ammo *a = findIn(AM, src.id)) {
        *a = src;
        changed();
    }
}
void adjustAmmo(uint32_t id, int32_t delta) {
    if (Ammo *a = findIn(AM, id)) {
        a->count = std::max<int32_t>(0, a->count + delta);
        changed();
    }
}
void removeAmmo(uint32_t id) {
    if (!eraseIn(AM, id)) return;
    for (auto &k : KT)
        if (k.ammo == id) k.ammo = 0;
    changed();
}

uint32_t saveKit(const SafeKit &src) {
    if (SafeKit *k = findIn(KT, src.id)) {
        *k = src;
        changed();
        return k->id;
    }
    SafeKit k = src;
    k.id = nextId++;
    KT.push_back(k);
    if (!activeKit()) active = k.id;
    changed();
    return k.id;
}
void removeKit(uint32_t id) {
    if (eraseIn(KT, id)) changed();
}
void selectKit(uint32_t id) {
    active = findIn(KT, id) ? id : 0;
    changed();
}

uint32_t addTask(const Task &src) {
    Task t = src;
    t.id = nextId++;
    if (const Item *i = item(t.item))
        if (!src.lastRounds) t.lastRounds = i->rounds;
    if (!t.lastAt) t.lastAt = Board::nowMs();
    TK.push_back(t);
    changed();
    return t.id;
}
void updateTask(const Task &src) {
    if (Task *t = findIn(TK, src.id)) {
        *t = src;
        changed();
    }
}
void removeTask(uint32_t id) {
    if (eraseIn(TK, id)) changed();
}

static void pushLog(uint32_t itemId, const String &text) {
    const Item *i = item(itemId);
    LG.insert(LG.begin(), {nextId++, itemId, Board::nowMs(), i ? i->rounds : 0u, text});
    if ((int)LG.size() > MAX_LOG) LG.pop_back();
}

void completeTask(uint32_t id, const String &note) {
    Task *t = findIn(TK, id);
    if (!t) return;
    const Item *i = item(t->item);
    t->lastRounds = i ? i->rounds : 0;
    t->lastAt = Board::nowMs();
    pushLog(t->item, note.length() ? t->name + ": " + note : t->name);
    changed();
}

void addLog(uint32_t itemId, const String &text) {
    pushLog(itemId, text);
    changed();
}
void removeLog(uint32_t id) {
    if (eraseIn(LG, id)) changed();
}

// ------------------------------------------------------------------ round counting

static void applyKit(uint32_t kitId, int n) {  // n < 0 takes rounds back off
    const SafeKit *k = kit(kitId);
    if (!k || !n) return;
    addRounds(k->firearm, n);
    for (uint32_t id : k->items)
        if (const Item *i = item(id))
            if (i->kind == Kind::ACCESSORY) addRounds(id, n);
    if (k->ammo) adjustAmmo(k->ammo, -n);
}

void countShots(int n) {
    if (n > 0) applyKit(activeKit(), n);
}

// Which kit the last few strings were counted against, so Save session can move them to another kit.
struct Counted {
    String sid;
    uint32_t kit;
};
static Counted recent[16];
static int recentAt = 0;

void countString(const ShotString &s) {
    // Dry-fire drills switch the mic to the dry-fire profile: those shots are not rounds.
    if (Timer::micProfile() != Timer::MicProfile::LIVE || !activeKit() || s.shots.empty()) return;
    countShots((int)s.shots.size());
    recent[recentAt] = {s.id, activeKit()};
    recentAt = (recentAt + 1) % 16;
}

uint32_t countedKitFor(const String &sid) {
    for (auto &r : recent)
        if (r.sid.length() && r.sid == sid) return kit(r.kit) ? r.kit : 0;
    return 0;
}

void moveRounds(uint32_t from, uint32_t to, int n) {
    if (from == to || n <= 0) return;
    applyKit(from, -n);
    applyKit(to, n);
}

// ------------------------------------------------------------------ spreadsheets

const char *const CSV_NAMES[5] = {"inventory", "ammo", "kits", "maintenance", "log"};

static String q(const String &s) {
    if (s.indexOf(',') < 0 && s.indexOf('"') < 0 && s.indexOf('\n') < 0) return s;
    String x = s;
    x.replace("\"", "\"\"");
    return "\"" + x + "\"";
}
static String day(int64_t ms) {
    if (ms <= 0) return "";
    time_t t = (time_t)(ms / 1000);
    struct tm tm;
    gmtime_r(&t, &tm);
    char b[16];
    snprintf(b, sizeof b, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    return b;
}
static String itemName(uint32_t id) {
    const Item *i = item(id);
    return i ? itemTitle(*i) : String("");
}

String csv(const String &w) {
    String o;
    if (w == "inventory") {
        o = "type,name,make,model,serial,caliber,rounds,added,notes,maintenance_due\n";
        for (auto &i : IT) {
            String due;
            for (auto &t : TK)
                if (t.item == i.id && status(t).due != Due::OK)
                    due += (due.length() ? "; " : "") + t.name + (status(t).due == Due::DUE ? " (due)" : " (soon)");
            o += String(kindLabel(i.kind)) + "," + q(i.name) + "," + q(i.make) + "," + q(i.model) + "," + q(i.serial) + "," +
                 q(i.caliber) + "," + i.rounds + "," + day(i.added) + "," + q(i.notes) + "," + q(due) + "\n";
        }
    } else if (w == "ammo") {
        o = "caliber,load,count,low_at,status\n";
        for (auto &a : AM)
            o += q(a.caliber) + "," + q(a.name) + "," + a.count + "," + a.low + "," +
                 (a.low > 0 && a.count <= a.low ? "low" : "ok") + "\n";
    } else if (w == "kits") {
        o = "kit,firearm,accessories,ammo,active\n";
        for (auto &k : KT) {
            String acc;
            for (uint32_t id : k.items) acc += (acc.length() ? "; " : "") + itemName(id);
            const Ammo *a = ammoById(k.ammo);
            o += q(k.name) + "," + q(itemName(k.firearm)) + "," + q(acc) + "," + q(a ? ammoTitle(*a) : String("")) + "," +
                 (k.id == activeKit() ? "yes" : "") + "\n";
        }
    } else if (w == "maintenance") {
        o = "item,task,every_rounds,every_days,rounds_since,days_since,last_done,status\n";
        for (const Task *t : tasksByDue()) {
            TaskStatus s = status(*t);
            static const char *D[] = {"ok", "due soon", "due"};
            o += q(itemName(t->item)) + "," + q(t->name) + "," + (t->everyRounds ? String(t->everyRounds) : "") + "," +
                 (t->everyDays ? String(t->everyDays) : "") + "," + s.roundsSince + "," +
                 (s.daysSince >= 0 ? String(s.daysSince) : "") + "," + day(t->lastAt) + "," + D[(int)s.due] + "\n";
        }
    } else if (w == "log") {
        o = "date,item,rounds,work\n";
        for (auto &l : LG) o += day(l.at) + "," + q(itemName(l.item)) + "," + l.rounds + "," + q(l.text) + "\n";
    }
    return o;
}

// ------------------------------------------------------------------ phone app

static String str(JsonObjectConst o, const char *k) {
    String s = o[k] | "";
    s.trim();
    return s;
}

bool applyOp(JsonObjectConst o, String &err) {
    String op = o["op"] | "";
    uint32_t id = o["id"] | 0u;
    if (op == "item.add" || op == "item.set") {
        Item i;
        if (op == "item.set") {
            const Item *cur = item(id);
            if (!cur) return err = "No such item", false;
            i = *cur;
        }
        if (o["kind"].is<const char *>()) i.kind = kindFromKey(o["kind"]);
        for (auto f : {std::make_pair("name", &i.name), std::make_pair("make", &i.make), std::make_pair("model", &i.model),
                       std::make_pair("serial", &i.serial), std::make_pair("cal", &i.caliber),
                       std::make_pair("notes", &i.notes)})
            if (o[f.first].is<const char *>()) *f.second = str(o, f.first);
        if (o["rounds"].is<int>()) i.rounds = std::max(0, o["rounds"].as<int>());
        if (!itemTitle(i).length() || (!i.name.length() && !i.make.length() && !i.model.length()))
            return err = "Give it a name", false;
        if (op == "item.add") addItem(i);
        else updateItem(i);
    } else if (op == "item.del") removeItem(id);
    else if (op == "item.rounds") addRounds(id, o["add"] | 0);
    else if (op == "ammo.add" || op == "ammo.set") {
        Ammo a{0, "", "", 0, 0};
        if (op == "ammo.set") {
            const Ammo *cur = ammoById(id);
            if (!cur) return err = "No such ammo", false;
            a = *cur;
        }
        if (o["cal"].is<const char *>()) a.caliber = str(o, "cal");
        if (o["name"].is<const char *>()) a.name = str(o, "name");
        if (o["count"].is<int>()) a.count = std::max(0, o["count"].as<int>());
        if (o["low"].is<int>()) a.low = std::max(0, o["low"].as<int>());
        if (!a.caliber.length() && !a.name.length()) return err = "Give it a caliber or name", false;
        if (op == "ammo.add") addAmmo(a);
        else updateAmmo(a);
    } else if (op == "ammo.adj") adjustAmmo(id, o["add"] | 0);
    else if (op == "ammo.del") removeAmmo(id);
    else if (op == "kit.save") {
        SafeKit k;
        k.id = id;
        k.name = str(o, "name");
        k.firearm = o["firearm"] | 0u;
        k.ammo = o["ammo"] | 0u;
        for (uint32_t v : o["items"].as<JsonArrayConst>())
            if (item(v)) k.items.push_back(v);
        if (!k.name.length()) {
            if (const Item *f = item(k.firearm)) k.name = itemTitle(*f) + " kit";
            else return err = "Give the kit a name", false;
        }
        saveKit(k);
    } else if (op == "kit.del") removeKit(id);
    else if (op == "kit.select") selectKit(id);
    else if (op == "task.add" || op == "task.set") {
        Task t;
        if (op == "task.set") {
            Task *cur = findIn(TK, id);
            if (!cur) return err = "No such task", false;
            t = *cur;
        } else t.item = o["item"] | 0u;
        if (!item(t.item)) return err = "Pick an item", false;
        if (o["name"].is<const char *>()) t.name = str(o, "name");
        if (o["everyRounds"].is<int>()) t.everyRounds = std::max(0, o["everyRounds"].as<int>());
        if (o["everyDays"].is<int>()) t.everyDays = std::max(0, o["everyDays"].as<int>());
        if (!t.name.length()) return err = "Name the task", false;
        if (!t.everyRounds && !t.everyDays) return err = "Set rounds or days", false;
        if (op == "task.add") addTask(t);
        else updateTask(t);
    } else if (op == "task.done") completeTask(id, str(o, "note"));
    else if (op == "task.del") removeTask(id);
    else if (op == "log.add") {
        if (!item(o["item"] | 0u)) return err = "Pick an item", false;
        String t = str(o, "text");
        if (!t.length()) return err = "Say what was done", false;
        addLog(o["item"] | 0u, t);
    } else if (op == "log.del") removeLog(id);
    else return err = "Unknown op", false;
    return true;
}

}  // namespace Safe
