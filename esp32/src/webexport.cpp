#include "webexport.h"

#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <esp_heap_caps.h>
#include <WiFi.h>

#include "board.h"
#include "drill_art.h"
#include "kit.h"
#include "safe.h"
#include "logbook.h"
#include "scan.h"
#include <LittleFS.h>
#include "drills.h"
#include "storage.h"
#include "timer.h"
#include "ui_common.h"
#include "webpage.h"
#include "webpage_gz.h"

namespace WebExport {

static WebServer *server = nullptr;
static DNSServer *dns = nullptr;  // answers every name with the timer, so phones open the page by themselves
static bool on = false;
static Link state = Link::OFF;
static String apName;
static const char *AP_PASS = "shottimer";
static uint32_t syncs = 0;
static bool apFailed = false;  // the timer's own Wi-Fi did not start
bool apStartFailed() { return apFailed; }
uint32_t freeRamKb() { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024; }

class StringPrint : public Print {
   public:
    String s;
    size_t write(uint8_t c) override {
        s += (char)c;
        return 1;
    }
    size_t write(const uint8_t *b, size_t n) override {
        s.concat((const char *)b, n);
        return n;
    }
};

static String esc(const String &in) {
    String o;
    for (size_t i = 0; i < in.length(); i++) {
        char c = in[i];
        if (c == '<') o += "&lt;";
        else if (c == '>') o += "&gt;";
        else if (c == '&') o += "&amp;";
        else if (c == '"') o += "&quot;";
        else o += c;
    }
    return o;
}

static void handleHistoryPage() {
    String h;
    h.reserve(8192);
    h += F("<!DOCTYPE html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
           "<title>Stage Timer history</title><style>"
           "body{font-family:system-ui,sans-serif;margin:16px;background:#fff;color:#111}"
           "h1{color:#BF360C;font-size:22px;margin:0 0 8px}"
           "a.b{display:inline-block;background:#BF360C;color:#fff;padding:10px 14px;border-radius:8px;text-decoration:none;margin:4px 8px 12px 0}"
           "table{border-collapse:collapse;width:100%}td,th{border-bottom:1px solid #ddd;padding:6px 4px;text-align:left;font-size:14px}"
           "td.n{font-family:ui-monospace,monospace;text-align:right}#clk{color:#2E7D32;font-size:13px}"
           "</style></head><body><h1>Stage Timer</h1><a class='b' href='/'>&larr; Back</a>"
           "<a class='b' href='/strings.csv'>All strings (CSV)</a><a class='b' href='/strings.json'>All strings (JSON)</a>"
           "<a class='b' href='/uspsa.csv'>USPSA stages</a><a class='b' href='/ipsc.csv'>IPSC stages</a>"
           "<a class='b' href='/issf.csv'>ISSF series</a>"
           "<table><tr><th>String</th><th>Mode</th><th>Date</th><th>Shots</th><th>Time</th><th>First</th><th>HF / score</th></tr>");
    for (const ShotString &s : Storage::strings()) {
        String score = s.discipline == "issf" ? (s.hasPoints ? Fmt::num(s.points) : String(""))
                       : s.hasHitFactor()  ? String(s.hitFactor(), 4)
                                           : String("");
        h += "<tr><td>" + esc(s.title()) + "</td><td>" + esc(s.discipline) + "</td><td>" + esc(s.dateText()) +
             "</td><td class='n'>" + String(s.shots.size()) + "</td><td class='n'>" + Fmt::t(s.rawTime()) +
             "</td><td class='n'>" + Fmt::tOpt(s.hasFirst(), s.firstShot()) + "</td><td class='n'>" + score +
             "</td></tr>";
    }
    if (Storage::strings().empty()) h += F("<tr><td colspan='7'>No strings yet.</td></tr>");
    h += F("</table></body></html>");
    server->send(200, "text/html", h);
}

static void handleCsv() {
    server->sendHeader("Content-Disposition", "attachment; filename=stagetimer-history.csv");
    server->send(200, "text/csv", Storage::csv());
}

static void handleJson() {
    StringPrint p;
    Storage::writeAllJson(p);
    server->sendHeader("Content-Disposition", "attachment; filename=stagetimer-strings.json");
    server->send(200, "application/json", p.s);
}

static void sendCsv(const char *name, const String &body) {
    server->sendHeader("Content-Disposition", String("attachment; filename=") + name);
    server->send(200, "text/csv", body);
}

static void handleTime() {
    if (!server->hasArg("ms")) {
        server->send(400, "text/plain", "missing ms");
        return;
    }
    int64_t ms = atoll(server->arg("ms").c_str());
    int tz = server->arg("tz").toInt();
    if (ms > 1700000000000LL) {
        Board::setClock(ms, tz);
        Storage::setTzOffsetMin(tz);
        syncs++;
    }
    server->send(200, "text/plain", "ok");
}


// ------------------------------------------------------------------ phone app

static void sendJson(JsonDocument &doc, int code = 200) {
    String out;
    serializeJson(doc, out);
    server->sendHeader("Cache-Control", "no-store");
    server->send(code, "application/json", out);
}

static void handleApp() {
    server->sendHeader("Cache-Control", "no-store");
    if (server->header("Accept-Encoding").indexOf("gzip") >= 0) {
        server->sendHeader("Content-Encoding", "gzip");
        server->send_P(200, "text/html", (const char *)WEB_PAGE_GZ, WEB_PAGE_GZ_LEN);
    } else server->send_P(200, "text/html", WEB_PAGE);
}

static void handleInfo() {
    JsonDocument d;
    d["ssid"] = ssid();
    d["link"] = state == Link::AP ? "ap" : "phone";
    d["ver"] = STAGETIMER_VERSION;
    d["ram"] = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);       // for troubleshooting the phone link
    d["ramMin"] = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
    d["battery"] = Board::battery().percent;
    d["active"] = Timer::state().isActive();
    d["mode"] = appModeKey(UI::S().appMode);
    if (Kit::lastCrash().length()) d["crash"] = Kit::lastCrash();
    if (UI::S().introAnim) {
        JsonArray a = d["intro"].to<JsonArray>();
        a.add((int)ART_INTRO_SHOOTER);
        a.add((int)ART_INTRO_TARGET);
    }
    sendJson(d);
}

static void handleNotFound();

// Range kit: everything the phone needs in one document, plus the scorecard rows per match.
static void handleKit() {
    JsonDocument d;
    JsonObject o = d.to<JsonObject>();
    Kit::toJson(o);
    o["stage"] = Kit::currentStage();
    JsonArray r = o["restock"].to<JsonArray>();
    for (auto &s : Kit::restockList()) r.add(s);
    JsonArray ms = o["matches"].to<JsonArray>();
    for (auto &m : Kit::matches()) {
        JsonObject mo = ms.add<JsonObject>();
        mo["name"] = m;
        JsonArray st = mo["stages"].to<JsonArray>();
        for (const ShotString *s : Kit::matchStrings(m)) {
            JsonObject so = st.add<JsonObject>();
            so["sid"] = s->id;
            so["stage"] = s->stageName.length() ? s->stageName : "String " + String(s->number);
            so["disc"] = s->discipline;
            so["time"] = s->rawTime();
            if (s->hasPoints) so["pts"] = s->points;
            if (s->hasHitFactor()) so["hf"] = s->hitFactor();
        }
    }
    sendJson(d);
}

static void handleKitOp() {
    JsonDocument in;
    if (deserializeJson(in, server->arg("plain")) || !in.is<JsonObject>()) {
        server->send(400, "text/plain", "bad json");
        return;
    }
    String err;
    if (!Kit::applyOp(in.as<JsonObjectConst>(), err)) {
        server->send(400, "text/plain", err);
        return;
    }
    handleKit();
}

// Gun safe: items, ammo, kits, maintenance tasks (with their due status) and the work log.
static void handleSafe() {
    JsonDocument d;
    Safe::toJson(d.to<JsonObject>());
    sendJson(d);
}

static void handleSafeOp() {
    JsonDocument in;
    if (deserializeJson(in, server->arg("plain")) || !in.is<JsonObject>()) {
        server->send(400, "text/plain", "bad json");
        return;
    }
    String err;
    if (!Safe::applyOp(in.as<JsonObjectConst>(), err)) {
        server->send(400, "text/plain", err);
        return;
    }
    handleSafe();
}

// Shot Scan: the phone scores the photo, the timer keeps the result and the picture.
static void handleScans() {
    JsonDocument d;
    d["onCard"] = Scan::onCard();
    int n;
    const Scan::TargetType *tt = Scan::targetTypes(n);
    JsonArray ta = d["types"].to<JsonArray>();
    for (int i = 0; i < n; i++) {
        JsonObject t = ta.add<JsonObject>();
        t["key"] = tt[i].key;
        t["name"] = tt[i].name;
        t["ten"] = tt[i].ten;
        t["step"] = tt[i].step;
        t["rings"] = tt[i].rings;
        t["black"] = tt[i].black;
        t["inner"] = tt[i].innerTen;
        t["cal"] = tt[i].caliber;
    }
    JsonArray a = d["scans"].to<JsonArray>();
    for (auto &s : Scan::list()) {
        JsonObject j = a.add<JsonObject>();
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
    sendJson(d);
}

static bool jsonBody(JsonDocument &in) {
    if (deserializeJson(in, server->arg("plain")) || !in.is<JsonObject>()) {
        server->send(400, "text/plain", "bad json");
        return false;
    }
    return true;
}

static void handleScanGet() {
    String j = Scan::rawJson(server->arg("id").toInt());
    if (!j.length()) return (void)server->send(404, "text/plain", "No such scan");
    server->sendHeader("Cache-Control", "no-store");
    server->send(200, "application/json", j);
}

static void handleScanSave() {
    JsonDocument in;
    if (!jsonBody(in)) return;
    String err;
    uint32_t id = Scan::save(in.as<JsonObjectConst>(), err);
    if (!id) return (void)server->send(500, "text/plain", err);
    server->send(200, "application/json", String("{\"id\":") + id + "}");
}

static bool photoOk = false;
static void handlePhotoUpload() {
    HTTPRaw &r = server->raw();
    if (r.status == RAW_START) photoOk = Scan::photoBegin(server->arg("id").toInt());
    else if (r.status == RAW_WRITE && photoOk) photoOk = Scan::photoWrite(r.buf, r.currentSize);
    else if (r.status == RAW_END) photoOk = Scan::photoEnd(photoOk);
    else if (r.status == RAW_ABORTED) photoOk = Scan::photoEnd(false);
}

static void handlePhotoGet() {
    String p = Scan::photoPath(server->arg("id").toInt());
    File f = Scan::fs().open(p, FILE_READ);
    if (!f) return (void)server->send(404, "text/plain", "No photo");
    server->sendHeader("Cache-Control", "max-age=86400");
    server->streamFile(f, "image/jpeg");
    f.close();
}

static void handleLog() {
    JsonDocument d;
    Logbook::toJson(d.to<JsonObject>());
    sendJson(d);
}

static void handleLogOp() {
    JsonDocument in;
    if (!jsonBody(in)) return;
    String err;
    if (!Logbook::applyOp(in.as<JsonObjectConst>(), err)) return (void)server->send(400, "text/plain", err);
    handleLog();
}

static void handleVoice() {
    String u = server->uri();  // /voice/123.wav
    uint32_t id = u.substring(7).toInt();
    String path = Kit::voicePath(id);
    if (!id || !LittleFS.exists(path)) return handleNotFound();
    File f = LittleFS.open(path, FILE_READ);
    server->streamFile(f, "audio/wav");
    f.close();
}

static void handleGetSettings() {
    JsonDocument d;
    UI::S().toJson(d.to<JsonObject>());
    sendJson(d);
}

static void handlePostSettings() {
    JsonDocument in;
    if (deserializeJson(in, server->arg("plain")) || !in.is<JsonObject>()) {
        server->send(400, "text/plain", "bad json");
        return;
    }
    if (Timer::state().isActive()) {
        server->send(409, "text/plain", "a string is running");
        return;
    }
    // Start from the current settings so a partial update keeps everything else.
    JsonDocument cur;
    UI::S().toJson(cur.to<JsonObject>());
    for (JsonPairConst kv : in.as<JsonObjectConst>()) cur[kv.key()] = kv.value();
    TimerSettings ns = UI::S();
    ns.fromJson(cur.as<JsonObjectConst>());
    ns.thresholdDb = constrain(ns.thresholdDb, -60.0f, 0.0f);
    ns.beepVolume = constrain(ns.beepVolume, 0, 100);
    ns.voiceVolume = constrain(ns.voiceVolume, 0, 100);
    ns.dryThresholdDb = constrain(ns.dryThresholdDb, -60.0f, 0.0f);
    ns.counterThresholdDb = constrain(ns.counterThresholdDb, -60.0f, 0.0f);
    ns.micGainDb = constrain(ns.micGainDb, 0, 30);
    ns.dryGainDb = constrain(ns.dryGainDb, 0, 30);
    ns.counterGainDb = constrain(ns.counterGainDb, 0, 30);
    ns.voiceGainDb = constrain(ns.voiceGainDb, 0, 30);
    ns.brightness = constrain(ns.brightness, 10, 100);
    ns.beepFreqHz = constrain(ns.beepFreqHz, 300, 5000);
    ns.beepDurationMs = constrain(ns.beepDurationMs, 50, 2000);
    UI::S() = ns;
    UI::settingsChanged();
    UI::requestRebuild();
    Board::setBacklight(ns.brightness);
    handleGetSettings();
}

static void handleDrills() {
    JsonDocument d;
    JsonArray arr = d.to<JsonArray>();
    for (int k = 0; k < 2; k++) {
        DrillKind kind = (DrillKind)k;
        int n;
        const Drill *list = Drills::list(kind, n);
        for (int i = 0; i < n; i++) {
            const Drill &x = list[i];
            JsonObject o = arr.add<JsonObject>();
            o["k"] = k == 0 ? "pistol" : "rifle";
            o["n"] = x.name;
            o["s"] = x.summary;
            o["dist"] = x.distance;
            o["tgt"] = x.target;
            o["rds"] = x.rounds;
            o["start"] = x.start;
            o["par"] = x.par;
            o["goal"] = x.goal;
            o["tip"] = x.tip;
            o["tipArt"] = (int)ART_TIP;
            o["v"] = Drills::videoUrl(kind, x);
            JsonArray st = o["steps"].to<JsonArray>();
            JsonArray art = o["art"].to<JsonArray>();
            art.add(Drills::art(kind, i, 0));
            for (int s = 0; s < 7 && x.steps[s]; s++) {
                st.add(x.steps[s]);
                art.add(Drills::art(kind, i, s + 1));
            }
        }
    }
    server->sendHeader("Cache-Control", "max-age=3600");
    String out;
    serializeJson(d, out);
    server->send(200, "application/json", out);
}

// Lesson picture as a 4-bit BMP, light art on the app's dark card colour.
static void handleArt() {
    String uri = server->uri();  // /art/12.bmp
    int id = uri.substring(5).toInt();
    const size_t layer = (ART_W + 1) / 2 * ART_H;
    uint8_t *ink = (uint8_t *)malloc(layer), *acc = (uint8_t *)malloc(layer);
    if (!ink || !acc || !Drills::unpackArt(id, 0, ink)) {
        free(ink);
        free(acc);
        server->send(404, "text/plain", "no picture");
        return;
    }
    bool hasAcc = Drills::unpackArt(id, 1, acc);
    const int stride = ((ART_W * 4 + 31) / 32) * 4;
    const uint32_t dataOff = 14 + 40 + 16 * 4, size = dataOff + stride * ART_H;
    uint8_t hdr[dataOff] = {0};
    auto u16 = [&](int o, uint16_t v) { hdr[o] = v; hdr[o + 1] = v >> 8; };
    auto u32 = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) hdr[o + i] = v >> (8 * i); };
    hdr[0] = 'B';
    hdr[1] = 'M';
    u32(2, size);
    u32(10, dataOff);
    u32(14, 40);
    u32(18, ART_W);
    u32(22, ART_H);  // bottom-up rows
    u16(26, 1);
    u16(28, 4);
    u32(34, stride * ART_H);
    u32(46, 16);
    // Palette: 0 = card, 1..7 = ink blends, 8..15 = accent blends.
    const uint8_t bg[3] = {0x1b, 0x1f, 0x24}, inkC[3] = {0xec, 0xef, 0xf2}, accC[3] = {0xff, 0x6b, 0x1a};
    for (int i = 0; i < 16; i++) {
        const uint8_t *c = i < 8 ? inkC : accC;
        int a = i == 0 ? 0 : i < 8 ? i * 255 / 7 : (i - 7) * 255 / 8;
        for (int ch = 0; ch < 3; ch++) hdr[54 + i * 4 + 2 - ch] = bg[ch] + (c[ch] - bg[ch]) * a / 255;
    }
    server->setContentLength(size);
    server->sendHeader("Cache-Control", "max-age=86400");
    server->send(200, "image/bmp", "");
    server->sendContent((const char *)hdr, dataOff);
    uint8_t row[stride];
    for (int y = ART_H - 1; y >= 0; y--) {
        memset(row, 0, stride);
        for (int x = 0; x < ART_W; x++) {
            int bi = y * ((ART_W + 1) / 2) + x / 2;
            int ai = (x & 1) ? (ink[bi] & 15) : (ink[bi] >> 4);
            int aa = hasAcc ? ((x & 1) ? (acc[bi] & 15) : (acc[bi] >> 4)) : 0;
            int idx = 0;
            if (aa && aa >= ai) idx = 8 + (aa * 7 + 7) / 15;
            else if (ai) idx = 1 + (ai * 6 + 7) / 15;
            if (idx > 15) idx = 15;
            row[x / 2] |= (x & 1) ? idx : (idx << 4);
        }
        server->sendContent((const char *)row, stride);
    }
    free(ink);
    free(acc);
}

static void handleHistoryApi() {
    JsonDocument d;
    JsonArray arr = d.to<JsonArray>();
    int n = 0;
    for (const ShotString &s : Storage::strings()) {
        if (++n > 100) break;
        JsonObject o = arr.add<JsonObject>();
        o["t"] = s.title();
        o["m"] = s.discipline;
        o["d"] = s.dateText();
        o["n"] = s.shots.size();
        String r;
        if (s.isPractical() && s.hasHitFactor()) r = "HF " + String(s.hitFactor(), 3);
        else if (s.discipline == "issf" && s.hasPoints) r = Fmt::num(s.points) + " pts";
        else r = Fmt::t(s.rawTime()) + " s";
        o["r"] = r;
    }
    sendJson(d);
}

// Anything unknown (phone connectivity checks included) goes to the app, which makes the phone show it.
String url();
static void handleNotFound() {
    server->sendHeader("Location", url() + "/", true);
    server->send(302, "text/plain", "");
}

static String joinSsid;
static uint32_t joinStarted = 0;

static void startServer() {
    server = new WebServer(80);
    static const char *hdrs[] = {"Accept-Encoding"};
    server->collectHeaders(hdrs, 1);
    server->on("/", HTTP_GET, handleApp);
    server->on("/history", HTTP_GET, handleHistoryPage);
    server->on("/api/info", HTTP_GET, handleInfo);
    server->on("/api/settings", HTTP_GET, handleGetSettings);
    server->on("/api/settings", HTTP_POST, handlePostSettings);
    server->on("/api/drills", HTTP_GET, handleDrills);
    server->on("/api/history", HTTP_GET, handleHistoryApi);
    server->on("/api/hotspot", HTTP_GET, [] {
        JsonDocument d;
        d["ssid"] = Storage::hotspotSsid();
        d["saved"] = Storage::hotspotPass().length() > 0;
        sendJson(d);
    });
    server->on("/api/hotspot", HTTP_POST, [] {
        JsonDocument in;
        if (deserializeJson(in, server->arg("plain"))) {
            server->send(400, "text/plain", "bad json");
            return;
        }
        String ss = in["ssid"] | "", pw = in["pass"] | "";
        ss.trim();
        if (!pw.length() && ss == Storage::hotspotSsid()) pw = Storage::hotspotPass();  // keep the saved one
        Storage::setHotspot(ss, pw);
        UI::settingsChanged();  // refresh the screens that show it
        server->send(200, "text/plain", "ok");
    });
    server->on("/api/kit", HTTP_GET, handleKit);
    server->on("/api/kit", HTTP_POST, handleKitOp);
    server->on("/api/scans", HTTP_GET, handleScans);
    server->on("/api/scan", HTTP_GET, handleScanGet);
    server->on("/api/scan", HTTP_POST, handleScanSave);
    server->on("/api/scan/notes", HTTP_POST, [] {
        JsonDocument in;
        if (!jsonBody(in)) return;
        bool ok = Scan::setNotes(in["id"] | 0u, in["notes"] | "", in["name"] | "");
        server->send(ok ? 200 : 404, "text/plain", ok ? "ok" : "No such scan");
    });
    server->on("/api/scan/del", HTTP_POST, [] {
        JsonDocument in;
        if (!jsonBody(in)) return;
        bool ok = Scan::remove(in["id"] | 0u);
        server->send(ok ? 200 : 404, "text/plain", ok ? "ok" : "No such scan");
    });
    server->on(
        "/api/scan/photo", HTTP_POST,
        [] { server->send(photoOk ? 200 : 500, "text/plain", photoOk ? "ok" : (Scan::onCard() ? "Could not save the photo" : "Not enough room in the timer's memory for the photo. Insert an SD card.")); },
        handlePhotoUpload);
    server->on("/scan/photo", HTTP_GET, handlePhotoGet);
    server->on("/scans.csv", HTTP_GET, [] { sendCsv("shot-scan.csv", Scan::csv()); });
    server->on("/scan.csv", HTTP_GET, [] {
        uint32_t id = server->arg("id").toInt();
        sendCsv(("shot-scan-" + String(id) + ".csv").c_str(), Scan::holesCsv(id));
    });
    server->on("/api/log", HTTP_GET, handleLog);
    server->on("/api/log", HTTP_POST, handleLogOp);
    server->on("/logbook.csv", HTTP_GET, [] { sendCsv("logbook.csv", Logbook::csv()); });
    server->on("/api/safe", HTTP_GET, handleSafe);
    server->on("/api/safe", HTTP_POST, handleSafeOp);
    server->on("/safe.csv", HTTP_GET, [] {
        String t = server->arg("t");
        bool known = false;
        for (const char *n : Safe::CSV_NAMES) known |= t == n;
        if (!known) t = "inventory";
        sendCsv(("safe-" + t + ".csv").c_str(), Safe::csv(t));
    });
    server->on("/scorecard.csv", HTTP_GET, [] {
        String m = server->arg("match");
        String name = "scorecard-" + m + ".csv";
        name.replace(" ", "_");
        name.replace("/", "-");
        name.replace("\"", "");
        sendCsv(name.c_str(), Kit::scorecardCsv(m));
    });
    server->on("/api/beep", HTTP_POST, [] {
        if (!Timer::state().isActive()) Timer::testBeep();
        server->send(200, "text/plain", "ok");
    });
    server->on("/strings.csv", HTTP_GET, handleCsv);
    server->on("/strings.json", HTTP_GET, handleJson);
    server->on("/time", HTTP_POST, handleTime);
    server->on("/uspsa.csv", HTTP_GET, [] { sendCsv("stagetimer-uspsa.csv", practicalCsv(Storage::strings(), "uspsa")); });
    server->on("/ipsc.csv", HTTP_GET, [] { sendCsv("stagetimer-ipsc.csv", practicalCsv(Storage::strings(), "ipsc")); });
    server->on("/issf.csv", HTTP_GET, [] { sendCsv("stagetimer-issf.csv", issfCsv(Storage::strings())); });
    server->onNotFound([] {
        if (server->uri().startsWith("/art/")) handleArt();
        else if (server->uri().startsWith("/voice/")) handleVoice();
        else handleNotFound();
    });
    server->begin();
}

void start() {
    if (state != Link::OFF) stop();
    uint8_t mac[6];
    WiFi.mode(WIFI_AP);
    WiFi.softAPmacAddress(mac);
    char name[32];
    snprintf(name, sizeof name, "StageTimer-%02X%02X", mac[4], mac[5]);
    apName = name;
    if (!WiFi.softAP(apName.c_str(), AP_PASS)) {  // usually out of internal memory
        WiFi.mode(WIFI_OFF);
        state = Link::FAILED;
        apFailed = true;
        return;
    }
    apFailed = false;
    dns = new DNSServer();
    dns->setErrorReplyCode(DNSReplyCode::NoError);
    dns->start(53, "*", WiFi.softAPIP());
    startServer();
    state = Link::AP;
    on = true;
}

void join(const String &ss, const String &pw) {
    if (state != Link::OFF) stop();
    apFailed = false;
    joinSsid = ss;
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("stagetimer");
    WiFi.begin(ss.c_str(), pw.c_str());
    joinStarted = millis();
    state = Link::JOINING;
    on = true;
}

void stop() {
    if (state == Link::OFF) return;
    if (server) {
        server->stop();
        delete server;
        server = nullptr;
    }
    if (dns) {
        dns->stop();
        delete dns;
        dns = nullptr;
    }
    MDNS.end();
    if (state == Link::AP) WiFi.softAPdisconnect(true);
    else WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    state = Link::OFF;
    on = false;
}

bool running() { return state != Link::OFF; }
Link link() { return state; }

void loop() {
    if (state == Link::JOINING) {
        if (WiFi.status() == WL_CONNECTED) {
            startServer();
            if (MDNS.begin("stagetimer")) MDNS.addService("http", "tcp", 80);
            state = Link::JOINED;
        } else if (millis() - joinStarted > 25000) {
            WiFi.disconnect(true);
            WiFi.mode(WIFI_OFF);
            state = Link::FAILED;
        }
        return;
    }
    if (state == Link::JOINED && WiFi.status() != WL_CONNECTED) {
        // Phone hotspot went away: keep trying quietly; the screen shows it.
        return;
    }
    if (dns) dns->processNextRequest();
    if (server) server->handleClient();
}

String ssid() { return state == Link::AP ? apName : joinSsid; }
String password() { return AP_PASS; }
String url() {
    IPAddress ip = state == Link::AP ? WiFi.softAPIP() : WiFi.localIP();
    return "http://" + ip.toString();
}
uint32_t clockSyncCount() { return syncs; }

}  // namespace WebExport
