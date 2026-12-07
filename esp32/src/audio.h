// Microphone + beeper, ported from core/AudioEngine.kt and core/Detectors.kt.
//
// All timing is in sample counts of one 48 kHz I2S stream that runs speaker and mic together,
// so shot times do not depend on task scheduling or screen updates. The start beep is also
// located in the mic stream (Goertzel tone detection), which cancels speaker and mic latency.
#pragma once

#include <Arduino.h>

namespace Audio {

constexpr int SAMPLE_RATE = 48000;

enum EventType : uint8_t {
    EV_SHOT,          // sample, db
    EV_BEEP_HEARD,    // sample: where the start beep was found in the mic
    EV_BEEP_PLAYED,   // sample: where a scheduled beep started in the output; index: 0 = start, 1.. = par
    EV_LEVEL,         // db: peak level over the last 50 ms
};

struct Event {
    EventType type;
    int64_t sample;
    float db;
    int index;
};

bool begin();

int64_t currentSample();

// Shot detector settings (safe to change any time).
void setDetector(float thresholdDb, int echoRejectMs, bool echoLevelFilter);
void resetDetector();

// Codec settings.
void setMicGainDb(int db);
void setVolume(int percent);       // beeps, 0..100
void setVoiceVolume(int percent);  // voice-note playback, 0..100
void setBeepTone(int freqHz, int startDurMs);

// Beeps. Times are absolute sample numbers. index 0 = start beep (tone-tracked), 1.. = par beeps,
// -1 = test beep (no event). freqHz / durMs of 0 use the configured beep.
void scheduleBeep(int64_t atSample, int index, int freqHz = 0, int durMs = 0);
void cancelBeeps();
void playTestBeep();

// Expected sample offset between a beep leaving the I2S output and it showing up in the mic input,
// used when the mic did not hear the start beep.
int64_t loopLatencySamples();

bool pollEvent(Event &e);

// Voice notes: 8 kHz mono 16-bit. Recording copies the mic (with some gain) into a buffer that
// readRecording() drains; shot detection is paused meanwhile. Playback mixes writePlayback() data into the
// speaker output. Both stop when the buffers are empty / when told to.
constexpr int VOICE_RATE = 8000;
bool startRecording();
void stopRecording();
size_t readRecording(int16_t *dst, size_t maxSamples);
bool startPlayback();
size_t writePlayback(const int16_t *src, size_t samples);  // returns how many were taken
size_t playbackSpace();                                    // samples that fit now
size_t playbackQueued();
void stopPlayback();

// Debug/info
bool codecOk();
}  // namespace Audio
