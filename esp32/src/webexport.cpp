#include "webexport.h"

#include <WebServer.h>
#include <WiFi.h>

#include "board.h"
#include "storage.h"

namespace WebExport {

static WebServer *server = nullptr;
static bool on = false;
static String apName;
static const char *AP_PASS = "shottimer";
static uint32_t syncs = 0;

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

static void handleRoot() {
    String h;
    h.reserve(8192);
    h += F("<!DOCTYPE html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
           "<title>Stage Timer</title><style>"
           "body{font-family:system-ui,sans-serif;margin:16px;background:#fff;color:#111}"
           "h1{color:#BF360C;font-size:22px;margin:0 0 8px}"
           "a.b{display:inline-block;background:#BF360C;color:#fff;padding:10px 14px;border-radius:8px;text-decoration:none;margin:4px 8px 12px 0}"
           "table{border-collapse:collapse;width:100%}td,th{border-bottom:1px solid #ddd;padding:6px 4px;text-align:left;font-size:14px}"
           "td.n{font-family:ui-monospace,monospace;text-align:right}#clk{color:#2E7D32;font-size:13px}"
           "</style></head><body><h1>Stage Timer</h1><div id='clk'></div>"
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
    h += F("</table><script>"
           "fetch('/time?ms='+Date.now()+'&tz='+new Date().getTimezoneOffset(),{method:'POST'})"
           ".then(r=>{if(r.ok)document.getElementById('clk').textContent='Timer clock set from this device.'});"
           "</script></body></html>");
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

void start() {
    if (on) return;
    uint8_t mac[6];
    WiFi.mode(WIFI_AP);
    WiFi.softAPmacAddress(mac);
    char name[32];
    snprintf(name, sizeof name, "StageTimer-%02X%02X", mac[4], mac[5]);
    apName = name;
    WiFi.softAP(apName.c_str(), AP_PASS);
    server = new WebServer(80);
    server->on("/", HTTP_GET, handleRoot);
    server->on("/strings.csv", HTTP_GET, handleCsv);
    server->on("/strings.json", HTTP_GET, handleJson);
    server->on("/time", HTTP_POST, handleTime);
    server->on("/uspsa.csv", HTTP_GET, [] { sendCsv("stagetimer-uspsa.csv", practicalCsv(Storage::strings(), "uspsa")); });
    server->on("/ipsc.csv", HTTP_GET, [] { sendCsv("stagetimer-ipsc.csv", practicalCsv(Storage::strings(), "ipsc")); });
    server->on("/issf.csv", HTTP_GET, [] { sendCsv("stagetimer-issf.csv", issfCsv(Storage::strings())); });
    server->onNotFound([] { server->send(404, "text/plain", "not found"); });
    server->begin();
    on = true;
}

void stop() {
    if (!on) return;
    server->stop();
    delete server;
    server = nullptr;
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    on = false;
}

bool running() { return on; }

void loop() {
    if (on) server->handleClient();
}

String ssid() { return apName; }
String password() { return AP_PASS; }
String url() { return "http://" + WiFi.softAPIP().toString(); }
uint32_t clockSyncCount() { return syncs; }

}  // namespace WebExport
