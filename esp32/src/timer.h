// Runs one shot string at a time: delay -> beep -> listen -> stop. Ported from core/TimerController.kt.
#pragma once

#include <functional>

#include "audio.h"
#include "models.h"

enum class Phase : uint8_t { IDLE, WAITING, RUNNING, DONE };

struct TimerState {
    Phase phase = Phase::IDLE;
    std::vector<Shot> shots;
    double elapsedSec = 0;
    float levelDb = -90;
    float peakHoldDb = -90;
    bool monitoring = false;
    int testDetections = 0;
    bool hasLastTestDb = false;
    float lastTestDb = 0;
    int parsPlayed = 0;
    bool beepSynced = false;
    String error;
    uint32_t shotsVersion = 0;  // bumps when the shot list changes
    uint32_t version = 0;  // bumps on every change the UI should redraw

    bool isActive() const { return phase == Phase::WAITING || phase == Phase::RUNNING; }
};

namespace Timer {
void begin();
void updateSettings(const TimerSettings &s);

// Mic profiles: each function uses its own mic gain and shot threshold from the settings. The UI picks the
// profile for the mode in use; voice-note recording switches to VOICE while it records.
enum class MicProfile : uint8_t { LIVE = 0, DRY, COUNTER, VOICE };
void setMicProfile(MicProfile p);
MicProfile micProfile();
float activeThresholdDb();
int activeMicGainDb();
const char *micProfileName(MicProfile p);
const TimerSettings &settings();

void start();
void stop();
void reset();

void startMonitoring();
void stopMonitoring();
void resetPeak();
void testBeep();

// Call often from the UI loop: drains audio events and advances the run.
void tick();

const TimerState &state();
// The string that just finished (valid while phase == DONE).
const ShotString &lastString();

void onStringFinished(std::function<void(const ShotString &)> cb);
void setStringCounter(uint32_t n);

// While a sink is set (counter and ISSF modes), every audio event goes to it instead of the timer.
void setEventSink(std::function<void(const Audio::Event &)> sink);
}  // namespace Timer
