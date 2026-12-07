#include "audio.h"

#include <driver/i2s_std.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/stream_buffer.h>
#include <freertos/task.h>
#include <math.h>

#include "board.h"
#include "es8311.h"

namespace Audio {

static constexpr int FRAME = 128;          // samples per processing frame (2.7 ms)
static constexpr int DMA_DESC = 3;
static constexpr float TONE_MIN_RMS = 0.003f;
static constexpr double TONE_RATIO = 0.35;
static constexpr int ECHO_WINDOW_MS = 500;
static constexpr float ECHO_DROP_DB = 8.0f;
static constexpr int PAR_BEEP_MAX_MS = 250;

static i2s_chan_handle_t txChan = nullptr;
static i2s_chan_handle_t rxChan = nullptr;
static es8311_handle_t codec = nullptr;
static bool codecReady = false;
static QueueHandle_t events = nullptr;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

static volatile int64_t samplesRead = 0;

// Voice notes (16 kHz): mic -> recBuf -> flash, flash -> playBuf -> speaker.
static StreamBufferHandle_t recBuf = nullptr, playBuf = nullptr;
static volatile bool recOn = false, playOn = false;
static volatile float beepGain = 1.0f, voiceGain = 1.0f;
static constexpr size_t VOICE_BUF_BYTES = 12 * 1024;  // 0.75 s each way at 8 kHz, in internal RAM

// ------------------------------------------------------------------ math helpers

static inline float dbToAmp(float db) { return 32768.0f * powf(10.0f, db / 20.0f); }
static inline float ampToDb(float amp) { return 20.0f * log10f(fmaxf(amp, 1.0f) / 32768.0f); }

// Goertzel tone detector. Returns ~1.0 for a pure tone at freq, ~0 for noise.
static double toneRatio(const int16_t *buf, int n, double freq) {
    double k = 2.0 * cos(2.0 * M_PI * freq / SAMPLE_RATE);
    double s1 = 0, s2 = 0, energy = 0;
    for (int i = 0; i < n; i++) {
        double x = buf[i] / 32768.0;
        double s = x + k * s1 - s2;
        s2 = s1;
        s1 = s;
        energy += x * x;
    }
    if (energy <= 1e-12) return 0.0;
    double power = s1 * s1 + s2 * s2 - k * s1 * s2;
    return power / (energy * n / 2.0);
}

// ------------------------------------------------------------------ shot detector
// A shot is registered when, in one frame:
//  - the peak level crosses the threshold, and
//  - the frame's RMS jumps well above the recent background (sharp onset; rejects
//    sustained noise and the reverberant tail of the previous shot), and
//  - enough time has passed since the previous shot (echo / recoil rejection).
// The reported time is the first sample in the frame that crosses the threshold.

static volatile float thresholdDb = -12.0f;
static volatile int echoRejectMs = 60;
static volatile bool echoLevelFilter = true;
static volatile bool resetRequested = false;
static constexpr double RISE_RATIO = 2.0;

struct Detector {
    int64_t lastShot = INT64_MIN / 4;
    float lastShotPeakDb = 0;
    double history[6] = {0};
    int histIndex = 0, histCount = 0;

    void reset() {
        lastShot = INT64_MIN / 4;
        for (double &h : history) h = 0;
        histIndex = histCount = 0;
    }

    bool process(const float *buf, int n, int64_t frameStart, float peak, double rms, bool suppressed, int64_t &onsetOut,
                 float &dbOut) {
        float thr = dbToAmp(thresholdDb);
        double background = 0;
        for (int i = 0; i < histCount; i++) background += history[i];
        if (histCount > 0) background /= histCount;

        int64_t reject = (int64_t)echoRejectMs * SAMPLE_RATE / 1000;
        bool hit = false;
        if (!suppressed && peak >= thr && rms >= background * RISE_RATIO && frameStart - lastShot >= reject) {
            int off = 0;
            for (int i = 0; i < n; i++)
                if (fabsf(buf[i]) >= thr) {
                    off = i;
                    break;
                }
            int64_t onset = frameStart + off;
            float peakDb = ampToDb(peak);
            int64_t gap = onset - lastShot;
            int64_t echoWindow = (int64_t)ECHO_WINDOW_MS * SAMPLE_RATE / 1000;
            bool quieterEcho = echoLevelFilter && gap < echoWindow && peakDb < lastShotPeakDb - ECHO_DROP_DB;
            if (gap >= reject && !quieterEcho) {
                lastShot = onset;
                lastShotPeakDb = peakDb;
                onsetOut = onset;
                dbOut = peakDb;
                hit = true;
            }
        }
        history[histIndex] = rms;
        histIndex = (histIndex + 1) % 6;
        if (histCount < 6) histCount++;
        return hit;
    }
};

static Detector detector;

// ------------------------------------------------------------------ beeps

struct Pending {
    int64_t at;
    int index;  // 0 start, 1.. par, -1 test
    int freq;   // 0 = configured
    int durMs;  // 0 = configured
    bool used;
};
static Pending pending[48];

struct BeepWindow {
    bool used;
    int64_t from, to, toneDeadline, durationSamples;
    bool watchTone;
    bool heard;
};
static BeepWindow windows[8];

static volatile int beepFreq = 2000;
static volatile int beepDurMs = 400;

// Currently playing output beep
static int64_t outStart = -1, outLen = 0;
static float outFreq = 2000;

static void post(EventType t, int64_t sample, float db, int index = 0) {
    Event e{t, sample, db, index};
    xQueueSend(events, &e, 0);
}

static void addWindow(int64_t from, int64_t durS, bool watchTone) {
    for (auto &w : windows) {
        if (!w.used) {
            w.used = true;
            w.from = from;
            w.to = from + durS + (int64_t)SAMPLE_RATE * 35 / 100;
            w.toneDeadline = from + (int64_t)SAMPLE_RATE * 8 / 10;
            w.durationSamples = durS;
            w.watchTone = watchTone;
            w.heard = false;
            return;
        }
    }
}

// Soft-clipped sine: louder than a pure sine, without the harshness of a square wave.
static inline int32_t beepSample(int64_t i, int64_t n, float freq) {
    static const float norm = tanhf(2.5f);
    const int64_t ramp = SAMPLE_RATE / 500;  // 2 ms
    int64_t edge = i < n - 1 - i ? i : n - 1 - i;
    float env = edge >= ramp ? 1.0f : (float)edge / ramp;
    float v = tanhf(2.5f * sinf(2.0f * (float)M_PI * freq * (float)i / SAMPLE_RATE)) / norm;
    return (int32_t)(v * env * 32000.0f);
}

// ------------------------------------------------------------------ audio task

static void audioTask(void *) {
    static int32_t rx[FRAME * 2];
    static int32_t tx[FRAME * 2];
    static int16_t raw[FRAME];
    static float filt[FRAME];

    // One-pole high-pass at ~250 Hz removes wind rumble and handling noise.
    const float rc = 1.0f / (2.0f * (float)M_PI * 250.0f);
    const float dt = 1.0f / SAMPLE_RATE;
    const float a = rc / (rc + dt);
    float prevX = 0, prevY = 0;
    const int levelEvery = SAMPLE_RATE / 20;
    int sinceLevel = 0;
    float levelPeak = 0;
    // The codec's mono ADC can arrive on either I2S slot: follow the one with more energy.
    float eL = 0, eR = 0;

    for (;;) {
        size_t got = 0;
        if (i2s_channel_read(rxChan, rx, sizeof rx, &got, portMAX_DELAY) != ESP_OK || got == 0) continue;
        int n = got / (2 * sizeof(int32_t));
        int64_t frameStart = samplesRead;

        if (resetRequested) {
            detector.reset();
            resetRequested = false;
        }

        // Mono 16-bit from the louder slot
        float fl = 0, fr = 0;
        for (int i = 0; i < n; i++) {
            fl += fabsf((float)(rx[2 * i] >> 16));
            fr += fabsf((float)(rx[2 * i + 1] >> 16));
        }
        eL = eL * 0.99f + fl * 0.01f;
        eR = eR * 0.99f + fr * 0.01f;
        int ch = eR > eL ? 1 : 0;

        float peak = 0;
        double energy = 0, rawEnergy = 0;
        for (int i = 0; i < n; i++) {
            int16_t s = (int16_t)(rx[2 * i + ch] >> 16);
            raw[i] = s;
            float x = (float)s;
            float y = a * (prevY + x - prevX);
            prevX = x;
            prevY = y;
            filt[i] = y;
            float ay = fabsf(y);
            if (ay > peak) peak = ay;
            energy += (double)y * y;
            double xr = x / 32768.0;
            rawEnergy += xr * xr;
        }
        double rms = sqrt(energy / n);
        double rawRms = sqrt(rawEnergy / n);

        // Start any beeps due in this frame
        portENTER_CRITICAL(&mux);
        for (auto &p : pending) {
            if (p.used && p.at < frameStart + n) {
                p.used = false;
                int64_t at = p.at < frameStart ? frameStart : p.at;
                int durMs = p.durMs > 0 ? p.durMs : p.index > 0 ? min((int)beepDurMs, PAR_BEEP_MAX_MS) : (int)beepDurMs;
                outStart = at;
                outLen = (int64_t)durMs * SAMPLE_RATE / 1000;
                outFreq = p.freq > 0 ? p.freq : beepFreq;
                portEXIT_CRITICAL(&mux);
                addWindow(at, outLen, p.index == 0);
                if (p.index >= 0) post(EV_BEEP_PLAYED, at, 0, p.index);
                portENTER_CRITICAL(&mux);
            }
        }
        portEXIT_CRITICAL(&mux);

        // Beep windows: suppress detection while our own beep plays, and find the start beep in the mic.
        bool suppressed = false;
        for (auto &w : windows) {
            if (!w.used) continue;
            if (w.watchTone && !w.heard && frameStart >= w.from && frameStart <= w.toneDeadline) {
                if (rawRms > TONE_MIN_RMS && toneRatio(raw, n, outFreq) > TONE_RATIO) {
                    int rawPeak = 0;
                    for (int i = 0; i < n; i++) rawPeak = max(rawPeak, abs((int)raw[i]));
                    int off = 0;
                    int lim = (int)(rawPeak * 0.3);
                    for (int i = 0; i < n; i++)
                        if (abs((int)raw[i]) >= lim) {
                            off = i;
                            break;
                        }
                    int64_t onset = frameStart + off;
                    w.heard = true;
                    w.to = onset + w.durationSamples + SAMPLE_RATE / 25;
                    post(EV_BEEP_HEARD, onset, 0);
                }
            }
            if (frameStart + n > w.from && frameStart <= w.to) suppressed = true;
            if (w.to < frameStart - SAMPLE_RATE) w.used = false;
        }

        if (recOn && recBuf) {
            // 48 kHz -> 8 kHz (average of six). Level comes from the Voice notes mic profile, plus a boost on save.
            static int32_t acc = 0;
            static int accN = 0;
            int16_t v[FRAME / 6 + 2];
            int m = 0;
            for (int i = 0; i < n; i++) {
                acc += raw[i];
                if (++accN == 6) {
                    int32_t x = acc / 6;
                    v[m++] = (int16_t)constrain(x, -32768, 32767);
                    acc = 0;
                    accN = 0;
                }
            }
            xStreamBufferSend(recBuf, v, m * sizeof(int16_t), 0);
            suppressed = true;
        }

        int64_t onset;
        float db;
        if (detector.process(filt, n, frameStart, peak, rms, suppressed, onset, db)) post(EV_SHOT, onset, db);

        samplesRead = frameStart + n;

        // Voice playback: 8 kHz -> 48 kHz by repeating each sample six times.
        static int16_t vq[48];
        static int vqN = 0, vqI = 0, vph = 0;
        static int16_t vcur = 0;
        bool voiceOn = playOn && playBuf;
        if (voiceOn) {
            if (vqI > 0) {
                memmove(vq, vq + vqI, (vqN - vqI) * sizeof(int16_t));
                vqN -= vqI;
                vqI = 0;
            }
            vqN += xStreamBufferReceive(playBuf, vq + vqN, (48 - vqN) * sizeof(int16_t), 0) / sizeof(int16_t);
        } else vqN = vqI = vph = 0;

        // Output: beep or silence, sample-aligned with the input frame just read.
        for (int i = 0; i < n; i++) {
            int64_t s = frameStart + i;
            int32_t v = 0;
            if (voiceOn) {
                if (vph == 0) vcur = vqI < vqN ? vq[vqI++] : 0;
                vph = (vph + 1) % 6;
                v = (int32_t)(vcur * voiceGain);
            }
            if (outStart >= 0 && s >= outStart && s < outStart + outLen) v = (int32_t)(beepSample(s - outStart, outLen, outFreq) * beepGain);
            tx[2 * i] = v << 16;
            tx[2 * i + 1] = v << 16;
        }
        if (outStart >= 0 && frameStart + n >= outStart + outLen) outStart = -1;
        size_t written;
        i2s_channel_write(txChan, tx, n * 2 * sizeof(int32_t), &written, portMAX_DELAY);

        if (peak > levelPeak) levelPeak = peak;
        sinceLevel += n;
        if (sinceLevel >= levelEvery) {
            post(EV_LEVEL, frameStart, ampToDb(levelPeak));
            levelPeak = 0;
            sinceLevel = 0;
        }
    }
}

// ------------------------------------------------------------------ setup

static bool codecBegin() {
    codec = es8311_create(0, ES8311_ADDRESS_0);
    es8311_clock_config_t clk = {};
    clk.mclk_inverted = false;
    clk.sclk_inverted = false;
    clk.mclk_from_mclk_pin = false;  // no MCLK wire on this board: codec clocks from BCLK
    clk.sample_frequency = SAMPLE_RATE;
    if (es8311_init(codec, &clk, ES8311_RESOLUTION_32, ES8311_RESOLUTION_32) != ESP_OK) return false;
    es8311_microphone_config(codec, false);
    Board::writeReg(I2CAddr::ES8311, 0x16, 0x00);  // ADC scale 0 dB
    Board::writeReg(I2CAddr::ES8311, 0x17, 0xBF);  // ADC volume 0 dB
    Board::writeReg(I2CAddr::ES8311, 0x18, 0x00);  // ALC off: keep shot transients intact
    return true;
}

bool startRecording() {
    if (!codecReady) return false;
    if (!recBuf) {
        uint8_t *mem = (uint8_t *)heap_caps_malloc(VOICE_BUF_BYTES + 1, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        static StaticStreamBuffer_t sb;
        if (!mem) return false;
        recBuf = xStreamBufferCreateStatic(VOICE_BUF_BYTES, 1, mem, &sb);
    }
    xStreamBufferReset(recBuf);
    recOn = true;
    return true;
}
void stopRecording() { recOn = false; }
size_t readRecording(int16_t *dst, size_t maxSamples) {
    if (!recBuf) return 0;
    return xStreamBufferReceive(recBuf, dst, maxSamples * sizeof(int16_t), 0) / sizeof(int16_t);
}
bool startPlayback() {
    if (!codecReady) return false;
    if (!playBuf) {
        uint8_t *mem = (uint8_t *)heap_caps_malloc(VOICE_BUF_BYTES + 1, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        static StaticStreamBuffer_t sb;
        if (!mem) return false;
        playBuf = xStreamBufferCreateStatic(VOICE_BUF_BYTES, 1, mem, &sb);
    }
    playOn = false;
    xStreamBufferReset(playBuf);
    playOn = true;
    return true;
}
size_t writePlayback(const int16_t *src, size_t samples) {
    if (!playBuf) return 0;
    return xStreamBufferSend(playBuf, src, samples * sizeof(int16_t), 0) / sizeof(int16_t);
}
size_t playbackSpace() { return playBuf ? xStreamBufferSpacesAvailable(playBuf) / sizeof(int16_t) : 0; }
size_t playbackQueued() { return playBuf ? xStreamBufferBytesAvailable(playBuf) / sizeof(int16_t) : 0; }
void stopPlayback() {
    playOn = false;
    if (playBuf) xStreamBufferReset(playBuf);
}

bool begin() {
    events = xQueueCreate(64, sizeof(Event));

    // I2S is started first: the codec needs BCLK running to take its clock settings.
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.dma_desc_num = DMA_DESC;
    chan.dma_frame_num = FRAME;
    chan.auto_clear = true;
    if (i2s_new_channel(&chan, &txChan, &rxChan) != ESP_OK) return false;

    i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg =
            {
                .mclk = I2S_GPIO_UNUSED,
                .bclk = (gpio_num_t)Pins::I2S_BCLK,
                .ws = (gpio_num_t)Pins::I2S_WS,
                .dout = (gpio_num_t)Pins::I2S_DOUT,
                .din = (gpio_num_t)Pins::I2S_DIN,
                .invert_flags = {false, false, false},
            },
    };
    std.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    if (i2s_channel_init_std_mode(txChan, &std) != ESP_OK) return false;
    if (i2s_channel_init_std_mode(rxChan, &std) != ESP_OK) return false;
    i2s_channel_enable(txChan);
    i2s_channel_enable(rxChan);

    codecReady = codecBegin();
    Board::setSpeakerAmp(true);

    // Core 0 is otherwise idle (no Wi-Fi most of the time); the UI runs on core 1.
    xTaskCreatePinnedToCore(audioTask, "audio", 6144, nullptr, configMAX_PRIORITIES - 2, nullptr, 0);
    return codecReady;
}

bool codecOk() { return codecReady; }

int64_t currentSample() { return samplesRead; }

int64_t loopLatencySamples() { return (int64_t)(DMA_DESC + 1) * FRAME; }

void setDetector(float thr, int echoMs, bool levelFilter) {
    thresholdDb = thr;
    echoRejectMs = echoMs;
    echoLevelFilter = levelFilter;
}

void resetDetector() { resetRequested = true; }

void setMicGainDb(int db) {
    if (!codecReady) return;
    int code = constrain(db / 3, 0, 10);  // PGA: 3 dB steps, 0..30 dB
    Board::writeReg(I2CAddr::ES8311, 0x14, 0x10 | code);
}

// The codec's DAC stays at 0 dB; the beeps and voice notes are scaled separately in the audio task, so each has its
// own volume. 100% = full scale; each 1% below is 0.4 dB quieter (10% = -36 dB).
static float percentToGain(int percent) {
    percent = constrain(percent, 0, 100);
    return percent == 0 ? 0.0f : powf(10.0f, -(100 - percent) * 0.4f / 20.0f);
}
static void codecFullScale() {
    if (codecReady) Board::writeReg(I2CAddr::ES8311, 0x32, 0xBF);
}
void setVolume(int percent) {
    codecFullScale();
    beepGain = percentToGain(percent);
}
void setVoiceVolume(int percent) {
    codecFullScale();
    voiceGain = percentToGain(percent);
}

void setBeepTone(int freqHz, int startDurMs) {
    beepFreq = constrain(freqHz, 500, 6000);
    beepDurMs = constrain(startDurMs, 50, 2000);
}

void scheduleBeep(int64_t atSample, int index, int freqHz, int durMs) {
    portENTER_CRITICAL(&mux);
    for (auto &p : pending) {
        if (!p.used) {
            p.used = true;
            p.at = atSample;
            p.index = index;
            p.freq = freqHz;
            p.durMs = durMs;
            break;
        }
    }
    portEXIT_CRITICAL(&mux);
}

void cancelBeeps() {
    portENTER_CRITICAL(&mux);
    for (auto &p : pending) p.used = false;
    portEXIT_CRITICAL(&mux);
}

void playTestBeep() { scheduleBeep(samplesRead, -1); }

bool pollEvent(Event &e) { return events && xQueueReceive(events, &e, 0) == pdTRUE; }

}  // namespace Audio
