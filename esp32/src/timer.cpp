#include "timer.h"

#include <algorithm>
#include <esp_random.h>

#include "audio.h"
#include "board.h"

namespace Timer {

static TimerSettings cur;
static TimerSettings run;
static TimerState st;
static ShotString last;
static std::function<void(const ShotString &)> finishedCb;
static uint32_t stringCounter = 0;

struct RawShot {
    int64_t sample;
    float db;
};
static std::vector<RawShot> rawShots;
static int64_t refSample = INT64_MAX;
static int64_t startAt = 0;      // sample where the start signal is due
static int64_t lastActivity = 0; // sample of the start or the last shot
static bool synced = false;
static bool monitorRequested = false;
static std::function<void(const Audio::Event &)> sink;

void setEventSink(std::function<void(const Audio::Event &)> s) { sink = s; }

static void changed() { st.version++; }

static void computeShots() {
    st.shotsVersion++;
    st.shots.clear();
    if (refSample == INT64_MAX) return;
    std::vector<RawShot> sorted = rawShots;
    std::sort(sorted.begin(), sorted.end(), [](const RawShot &a, const RawShot &b) { return a.sample < b.sample; });
    for (const RawShot &r : sorted)
        if (r.sample >= refSample) st.shots.push_back({(double)(r.sample - refSample) / Audio::SAMPLE_RATE, r.db});
}

void begin() {}

static MicProfile prof = MicProfile::LIVE;

float activeThresholdDb() {
    switch (prof) {
        case MicProfile::DRY: return cur.dryThresholdDb;
        case MicProfile::COUNTER: return cur.counterThresholdDb;
        case MicProfile::VOICE: return 0;  // nothing counts as a shot while recording a note
        default: return cur.thresholdDb;
    }
}
int activeMicGainDb() {
    switch (prof) {
        case MicProfile::DRY: return cur.dryGainDb;
        case MicProfile::COUNTER: return cur.counterGainDb;
        case MicProfile::VOICE: return cur.voiceGainDb;
        default: return cur.micGainDb;
    }
}
const char *micProfileName(MicProfile p) {
    static const char *N[] = {"Live fire", "Dry fire", "Shots counted", "Voice notes"};
    return N[(int)p];
}
MicProfile micProfile() { return prof; }
void setMicProfile(MicProfile p) {
    if (p == prof) return;
    prof = p;
    Audio::setDetector(activeThresholdDb(), cur.echoRejectMs, cur.echoLevelFilter);
    Audio::setMicGainDb(activeMicGainDb());
}

void updateSettings(const TimerSettings &s) {
    cur = s;
    Audio::setDetector(activeThresholdDb(), s.echoRejectMs, s.echoLevelFilter);
    Audio::setMicGainDb(activeMicGainDb());
    Audio::setVolume(s.beepVolume);
    Audio::setVoiceVolume(s.voiceVolume);
    Audio::setBeepTone(s.beepFreqHz, s.beepDurationMs);
}

const TimerSettings &settings() { return cur; }
const TimerState &state() { return st; }
const ShotString &lastString() { return last; }
void onStringFinished(std::function<void(const ShotString &)> cb) { finishedCb = cb; }

void start() {
    if (st.isActive()) return;
    run = cur;
    updateSettings(run);
    if (!Audio::codecOk()) st.error = "Audio codec not responding. Times may not record.";
    else st.error = "";

    double delaySec;
    switch (run.startMode) {
        case StartMode::RANDOM: {
            double lo = std::min(run.delayMinSec, run.delayMaxSec);
            double hi = std::max(run.delayMinSec, run.delayMaxSec);
            delaySec = lo + (esp_random() / 4294967296.0) * (hi - lo);
            break;
        }
        case StartMode::FIXED: delaySec = run.fixedDelaySec; break;
        default: delaySec = 0.3; break;
    }
    delaySec = std::max(delaySec, 0.3);

    rawShots.clear();
    synced = false;
    refSample = INT64_MAX;
    Audio::resetDetector();
    Audio::cancelBeeps();
    startAt = Audio::currentSample() + (int64_t)(delaySec * Audio::SAMPLE_RATE);
    if (run.startMode != StartMode::LISTEN) {
        Audio::scheduleBeep(startAt, 0);
        if (run.parEnabled && !run.parTimesSec.empty()) {
            std::vector<float> pars = run.parTimesSec;
            std::sort(pars.begin(), pars.end());
            for (size_t i = 0; i < pars.size(); i++)
                Audio::scheduleBeep(startAt + (int64_t)(pars[i] * Audio::SAMPLE_RATE), (int)i + 1);
        }
    }
    st.phase = Phase::WAITING;
    st.shots.clear();
    st.shotsVersion++;
    st.elapsedSec = 0;
    st.parsPlayed = 0;
    st.beepSynced = false;
    changed();
}

static void finish() {
    if (st.phase != Phase::RUNNING) return;
    Audio::cancelBeeps();
    computeShots();
    last = ShotString();
    last.id = newId();
    last.createdAt = Board::nowMs();
    last.mode = run.startMode;
    last.shots = st.shots;
    if (run.parEnabled && run.startMode != StartMode::LISTEN) last.parTimesSec = run.parTimesSec;
    last.beepSynced = synced;
    last.number = ++stringCounter;
    st.phase = Phase::DONE;
    st.beepSynced = synced;
    changed();
    if (finishedCb) finishedCb(last);
}

void stop() {
    switch (st.phase) {
        case Phase::WAITING:
            Audio::cancelBeeps();
            st.phase = Phase::IDLE;
            changed();
            break;
        case Phase::RUNNING: finish(); break;
        default: break;
    }
}

void reset() {
    if (st.isActive()) return;
    st.phase = Phase::IDLE;
    st.shots.clear();
    st.shotsVersion++;
    st.elapsedSec = 0;
    changed();
}

void startMonitoring() {
    monitorRequested = true;
    st.monitoring = true;
    st.peakHoldDb = -90;
    st.testDetections = 0;
    st.hasLastTestDb = false;
    changed();
}

void stopMonitoring() {
    monitorRequested = false;
    st.monitoring = false;
    changed();
}

void resetPeak() {
    st.peakHoldDb = -90;
    st.testDetections = 0;
    st.hasLastTestDb = false;
    changed();
}

void testBeep() {
    updateSettings(cur);
    Audio::playTestBeep();
}

// Called by main with the running number of the newest saved string, so numbers keep counting after a reboot.
void setStringCounter(uint32_t n) { stringCounter = n; }

void tick() {
    Audio::Event e;
    while (Audio::pollEvent(e)) {
        if (sink) {
            if (e.type == Audio::EV_LEVEL) {
                st.levelDb = e.db;
                if (e.db > st.peakHoldDb) st.peakHoldDb = e.db;
                changed();
            }
            sink(e);
            continue;
        }
        switch (e.type) {
            case Audio::EV_SHOT:
                if (st.isActive()) {
                    rawShots.push_back({e.sample, e.db});
                    if (st.phase == Phase::RUNNING) {
                        lastActivity = e.sample;
                        computeShots();
                        changed();
                    }
                } else if (monitorRequested) {
                    st.testDetections++;
                    st.hasLastTestDb = true;
                    st.lastTestDb = e.db;
                    changed();
                }
                break;
            case Audio::EV_BEEP_PLAYED:
                if (st.phase == Phase::WAITING && e.index == 0) {
                    // Provisional reference until the mic hears the beep.
                    refSample = e.sample + Audio::loopLatencySamples();
                    lastActivity = e.sample;
                    st.phase = Phase::RUNNING;
                    computeShots();
                    changed();
                } else if (st.phase == Phase::RUNNING && e.index > 0) {
                    st.parsPlayed = e.index;
                    changed();
                }
                break;
            case Audio::EV_BEEP_HEARD:
                if (st.isActive()) {
                    refSample = e.sample;
                    synced = true;
                    st.beepSynced = true;
                    computeShots();
                    changed();
                }
                break;
            case Audio::EV_LEVEL:
                st.levelDb = e.db;
                if (e.db > st.peakHoldDb) st.peakHoldDb = e.db;
                changed();
                break;
        }
    }

    int64_t now = Audio::currentSample();
    if (st.phase == Phase::WAITING && run.startMode == StartMode::LISTEN && now >= startAt) {
        refSample = startAt;
        lastActivity = startAt;
        synced = true;
        st.beepSynced = true;
        st.phase = Phase::RUNNING;
        computeShots();
        changed();
    }
    if (st.phase == Phase::RUNNING) {
        double el = (double)(now - refSample) / Audio::SAMPLE_RATE;
        if (el < 0) el = 0;
        if ((int)(el * 100) != (int)(st.elapsedSec * 100)) {
            st.elapsedSec = el;
            changed();
        }
        if (run.autoStopSec > 0 && now - lastActivity > (int64_t)run.autoStopSec * Audio::SAMPLE_RATE) finish();
        else if (run.maxShots > 0 && (int)st.shots.size() >= run.maxShots) finish();
    }
}

}  // namespace Timer
