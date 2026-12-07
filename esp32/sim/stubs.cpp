// Fake hardware and services for the host simulator.
#include <sys/time.h>
#include <time.h>
#include <chrono>

#include "audio.h"
#include "board.h"
#include "sim.h"
#include "storage.h"
#include "timer.h"
#include "webexport.h"

static auto t0 = std::chrono::steady_clock::now();
uint32_t simClockOffset = 0;
uint32_t millis() {
    return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0)
               .count() + simClockOffset;
}
void delay(uint32_t) {}

namespace Board {
void begin() {}
void setBacklight(int) {}
void setSpeakerAmp(bool) {}
bool readTouch(int16_t &, int16_t &) { return false; }
Battery battery() { return {sim.battery, false, false}; }
bool rtcValid() { return true; }
void setClock(int64_t, int) {}
void applyTimezone(int) {}
int64_t nowMs() { return 1764900000000LL; }
bool bootButtonPressed() { return false; }
bool writeReg(uint8_t, uint8_t, uint8_t) { return true; }
bool readRegs(uint8_t, uint8_t, uint8_t *, size_t) { return false; }
}  // namespace Board

namespace Audio {
bool begin() { return true; }
int64_t currentSample() { return 0; }
void setDetector(float, int, bool) {}
void resetDetector() {}
void setMicGainDb(int) {}
void setVolume(int) {}
void setBeepTone(int, int) {}
void scheduleBeep(int64_t, int, int, int) {}
void cancelBeeps() {}
void playTestBeep() {}
int64_t loopLatencySamples() { return 0; }
bool pollEvent(Event &) { return false; }
bool codecOk() { return true; }
}  // namespace Audio

SimState sim;

namespace Timer {
static TimerSettings cur;
static ShotString last;
static std::function<void(const ShotString &)> finished;
static std::function<void(const Audio::Event &)> sink;
void begin() {}
void updateSettings(const TimerSettings &s) { cur = s; }
const TimerSettings &settings() { return cur; }
void start() {
    sim.timer.phase = Phase::RUNNING;
    sim.timer.version++;
}
void stop() {
    sim.timer.phase = Phase::DONE;
    sim.timer.version++;
}
void reset() {}
void startMonitoring() { sim.timer.monitoring = true; }
void stopMonitoring() { sim.timer.monitoring = false; }
void resetPeak() {}
void testBeep() {}
void tick() {}
const TimerState &state() { return sim.timer; }
const ShotString &lastString() { return last; }
void onStringFinished(std::function<void(const ShotString &)> cb) { finished = cb; }
void setStringCounter(uint32_t) {}
void setEventSink(std::function<void(const Audio::Event &)> s) { sink = s; }
static MicProfile prof = MicProfile::LIVE;
void setMicProfile(MicProfile p) { prof = p; }
MicProfile micProfile() { return prof; }
float activeThresholdDb() {
    return prof == MicProfile::DRY ? cur.dryThresholdDb : prof == MicProfile::COUNTER ? cur.counterThresholdDb : cur.thresholdDb;
}
int activeMicGainDb() { return cur.micGainDb; }
const char *micProfileName(MicProfile p) {
    static const char *N[] = {"Live fire", "Dry fire", "Shots counted", "Voice notes"};
    return N[(int)p];
}
}  // namespace Timer

void simFinishString(const std::vector<double> &times, StartMode mode) {
    TimerState &st = sim.timer;
    st.shots.clear();
    for (double t : times) st.shots.push_back({t, -8});
    st.phase = Phase::DONE;
    st.beepSynced = true;
    st.shotsVersion++;
    st.version++;
    ShotString s;
    s.id = newId();
    s.createdAt = Board::nowMs();
    s.mode = mode;
    s.shots = st.shots;
    s.parTimesSec = Timer::cur.parEnabled ? Timer::cur.parTimesSec : std::vector<float>{};
    s.number = ++sim.counter;
    Timer::last = s;
    if (Timer::finished) Timer::finished(s);
}

void simShot(float db) {
    if (Timer::sink) Timer::sink({Audio::EV_SHOT, 0, db, 0});
}

namespace Storage {
static std::vector<ShotString> list;
static uint32_t ver = 1;
static TimerSettings settings;
void begin() {}
bool sdOk() { return true; }
TimerSettings loadSettings() { return settings; }
void saveSettings(const TimerSettings &s) { settings = s; }
int tzOffsetMin() { return 300; }
void setTzOffsetMin(int) {}
const std::vector<ShotString> &strings() { return list; }
const ShotString *get(const String &id) {
    for (auto &s : list)
        if (s.id == id) return &s;
    return nullptr;
}
void save(const ShotString &s) {
    for (auto &x : list)
        if (x.id == s.id) {
            x = s;
            ver++;
            return;
        }
    list.insert(list.begin(), s);
    ver++;
}
void remove(const String &id) {
    list.erase(std::remove_if(list.begin(), list.end(), [&](const ShotString &s) { return s.id == id; }), list.end());
    ver++;
}
uint32_t highestNumber() { return sim.counter; }
uint32_t version() { return ver; }
bool exportCsv() { return true; }
bool writeExport(const char *, const String &) { return true; }
String csv() { return ""; }
String hotspotSsid() { return "Ski's iPhone"; }
String hotspotPass() { return "secret12"; }
void setHotspot(const String &, const String &) {}
uint32_t lifetimeShots() { return 1234; }
void setLifetimeShots(uint32_t) {}
void writeAllJson(Print &) {}
}  // namespace Storage

namespace WebExport {
static Link L = Link::OFF;
void start() { sim.wifi = true; L = Link::AP; }
void join(const String &, const String &) { sim.wifi = true; L = Link::JOINED; }
void stop() { sim.wifi = false; L = Link::OFF; }
bool running() { return sim.wifi; }
Link link() { return L; }
void loop() {}
String ssid() { return L == Link::AP ? "StageTimer-3F2A" : "Ski's iPhone"; }
String password() { return "shottimer"; }
String url() { return L == Link::AP ? "http://192.168.4.1" : "http://172.20.10.4"; }
uint32_t clockSyncCount() { return 0; }
bool apStartFailed() { return false; }
uint32_t freeRamKb() { return 80; }
}  // namespace WebExport

extern "C" char *itoa(int v, char *s, int radix) { return ltoa(v, s, radix); }
extern "C" char *utoa(unsigned v, char *s, int radix) { return ultoa(v, s, radix); }

#include "kit.h"
#include "kit_fs.h"
namespace KitFs {
bool begin() { return true; }
void loop() {}
String read(const String &) { return ""; }
bool write(const String &, const String &) { return true; }
bool remove(const String &) { return true; }
void bootDone() {}
bool voiceCheck(const String &) { return true; }
void removeOrphans(const std::function<bool(uint32_t)> &) {}
bool format() { return true; }
}  // namespace KitFs
namespace Kit {
bool recording() { return false; }
bool startRecording(uint32_t) { return false; }
void stopRecording() {}
uint32_t recordingMs() { return 0; }
bool playing() { return false; }
uint32_t playingId() { return 0; }
String voiceStatus() { return ""; }
bool savingVoice() { return false; }
void forgetVoice(uint32_t) {}
String lastCrash() { return ""; }
bool play(uint32_t) { return false; }
void stopPlaying() {}
}  // namespace Kit

#include "scan.h"
#include <cmath>
namespace Scan {
static std::vector<Summary> L;
static uint32_t ver = 1;
static std::vector<Detail> D;
static void sample() {
    if (!L.empty()) return;
    const char *names[] = {"Tuesday 25 m", "Club precision", "Practice 1", "Slow fire", "Morning card", "League night"};
    int scores[] = {91, 88, 84, 86, 79, 82};
    for (int i = 0; i < 6; i++) {
        Detail d;
        d.s.id = 6 - i;
        d.s.at = Board::nowMs() - (int64_t)i * 4 * 86400000LL;
        d.s.name = names[i];
        d.s.target = "issf25p";
        d.caliber = 5.6f;
        float pts[][2] = {{3, -8}, {-12, 4}, {20, 18}, {-4, -30}, {9, 2}, {-26, 22}, {14, -14}, {0, 11}, {-7, -5}, {38, 31}};
        for (auto &p : pts) {
            Hole h;
            h.x = 3 * p[0] * (1 + i * 0.12f);
            h.y = 3 * p[1] * (1 + i * 0.12f);
            float edge = hypotf(h.x, h.y) - 2.8f;
            const TargetType &t = *targetType("issf25p");
            for (int r = 10; r > 0; r--) {
                float R = (t.ten + (10 - r) * t.step) / 2;
                if (fabsf(edge - R) < 2.5f) h.close = true;
                if (!h.score && edge <= R) h.score = r;
            }
            h.inner = edge <= 12.5f;
            d.holes.push_back(h);
            d.s.score += h.score;
            d.s.x += h.inner;
            d.mpiX += h.x / 10;
            d.mpiY += h.y / 10;
        }
        d.s.score = scores[i];
        d.s.max = 100;
        d.s.shots = 10;
        d.s.group = 80 + i * 9;
        d.s.photo = true;
        d.notes = i == 0 ? "Sight picture better after the break. Pulling low left on the last two." : "";
        D.push_back(d);
        L.push_back(d.s);
    }
}
uint32_t version() { return ver; }
bool onCard() { return true; }
const std::vector<Summary> &list() { sample(); return L; }
bool load(uint32_t id, Detail &d) {
    sample();
    for (auto &x : D)
        if (x.s.id == id) return d = x, true;
    return false;
}
bool remove(uint32_t id) {
    L.erase(std::remove_if(L.begin(), L.end(), [id](const Summary &s) { return s.id == id; }), L.end());
    ver++;
    return true;
}
String csv() { return ""; }
String holesCsv(uint32_t) { return ""; }
}  // namespace Scan
