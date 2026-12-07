// LittleFS on the "spiffs" flash partition (8 MB), plus the voice-note recorder and player.
#include "kit_fs.h"

#include <LittleFS.h>
#include <Preferences.h>
#include <esp_core_dump.h>
#include <esp_system.h>
#include <algorithm>
#include <math.h>
#include <functional>
#include <vector>

#include "audio.h"
#include "kit.h"
#include "timer.h"

namespace KitFs {

static bool ok = false;
static String crash;

// Why the timer last restarted, with the crash backtrace when there is one (also printed on the serial port and
// kept in /crash.txt for the phone app).
static void readCrash() {
    const char *why = nullptr;
    switch (esp_reset_reason()) {
        case ESP_RST_PANIC: why = "a crash"; break;
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT: why = "a watchdog timeout"; break;
        case ESP_RST_BROWNOUT: why = "a power dip (brownout)"; break;
        default: break;
    }
    if (!why) return;
    crash = String("Restarted after ") + why+ ".";
    esp_core_dump_summary_t *s = (esp_core_dump_summary_t *)calloc(1, sizeof(esp_core_dump_summary_t));
    if (s && esp_core_dump_image_check() == ESP_OK && esp_core_dump_get_summary(s) == ESP_OK) {
        crash += String(" Task ") + s->exc_task + ", PC 0x" + String(s->exc_pc, HEX) + ", backtrace";
        for (uint32_t i = 0; i < s->exc_bt_info.depth && i < 16; i++) crash += " 0x" + String(s->exc_bt_info.bt[i], HEX);
        esp_core_dump_image_erase();
    }
    free(s);
    Serial.println(crash);
}

bool begin() {
    readCrash();
    // Start-up guard: count starts that haven't finished loading. Two in a row means the storage itself is the
    // problem, so erase it rather than fail forever.
    Preferences p;
    p.begin("kitfs");
    int tries = p.getInt("boot", 0);
    p.putInt("boot", tries + 1);
    p.end();
    ok = LittleFS.begin(true, "/kit", 10, "spiffs");  // formats on first use
    if (ok && tries >= 2) {
        LittleFS.format();
        crash += " The range kit storage kept failing and was reset.";
    }
    if (ok && crash.length()) write("/crash.txt", crash);
    return ok;
}

void bootDone() {
    Preferences p;
    p.begin("kitfs");
    p.putInt("boot", 0);
    p.end();
}

String read(const String &path) {
    if (!ok || !LittleFS.exists(path)) return "";
    File f = LittleFS.open(path, FILE_READ);
    if (!f) return "";
    String s = f.readString();
    f.close();
    return s;
}

bool write(const String &path, const String &data) {
    if (!ok) return false;
    String tmp = path + ".tmp";
    File f = LittleFS.open(tmp, FILE_WRITE);
    if (!f) return false;
    size_t n = f.print(data);
    f.close();
    if (n != data.length()) return false;
    LittleFS.remove(path);
    return LittleFS.rename(tmp, path);
}

bool remove(const String &path) { return ok && LittleFS.exists(path) && LittleFS.remove(path); }

// ------------------------------------------------------------------ voice notes
//
// The mic is recorded into RAM and only written to flash after it stops, a few KB per loop pass. Writing to flash
// while recording (version 1.4.0) kept the flash busy non-stop, which starves the other CPU core until the task
// watchdog restarts the timer. Playback likewise reads the whole note into RAM first.

static constexpr uint32_t MAX_REC_MS = 20000;
static constexpr size_t MAX_SAMPLES = Audio::VOICE_RATE * MAX_REC_MS / 1000;  // 160000 = 320 KB
static constexpr size_t SAVE_CHUNK = 4096;                                      // bytes per loop pass
static int16_t *pcm = nullptr;  // shared RAM buffer (PSRAM)
static size_t pcmN = 0, pcmPos = 0;
enum class VoiceState : uint8_t { IDLE, RECORDING, SAVING, PLAYING };
static VoiceState vs = VoiceState::IDLE;
static uint32_t voiceId = 0, recStart = 0;
static File saveFile;
static Timer::MicProfile recPrevProfile = Timer::MicProfile::LIVE;

static String status;     // last playback message for the screen
static int rawPeakDb = -99;

// Raises a note so its loudest part is near full scale (at most 30x): the mic is set up for gunshots, so speech
// comes in quiet. Returns the peak before the boost in dBFS.
static int normalise(int16_t *p, size_t n) {
    int peak = 1;
    for (size_t i = 0; i < n; i++) peak = std::max(peak, abs((int)p[i]));
    int db = (int)lroundf(20.0f * log10f(peak / 32768.0f));
    float g = std::min(28000.0f / peak, 30.0f);
    if (g > 1.05f)
        for (size_t i = 0; i < n; i++) p[i] = (int16_t)constrain((int32_t)lroundf(p[i] * g), -32767, 32767);
    return db;
}

static bool ensurePcm() {
    if (!pcm) pcm = (int16_t *)heap_caps_malloc(MAX_SAMPLES * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return pcm != nullptr;
}

static void wavHeader(uint8_t *h, uint32_t dataBytes) {
    const uint32_t rate = Audio::VOICE_RATE;
    static const uint8_t base[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0,
                                     1,   0,   1,   0,   0, 0, 0, 0, 0,   0,   0,   0,   2,   0,   16,  0,   'd', 'a', 't', 'a'};
    memcpy(h, base, 44);
    auto put32 = [&](int at, uint32_t v) {
        for (int i = 0; i < 4; i++) h[at + i] = (v >> (8 * i)) & 0xFF;
    };
    put32(4, 36 + dataBytes);
    put32(24, rate);
    put32(28, rate * 2);
    put32(40, dataBytes);
}

static void drainMic() {
    while (pcmN < MAX_SAMPLES) {
        size_t n = Audio::readRecording(pcm + pcmN, std::min((size_t)512, MAX_SAMPLES - pcmN));
        if (!n) break;
        pcmN += n;
    }
}

static void finishSave(bool ok) {
    if (saveFile) saveFile.close();
    if (!ok) LittleFS.remove(Kit::voicePath(voiceId));
    Kit::setIssueVoice(voiceId, ok);
    vs = VoiceState::IDLE;
}

void loop() {
    switch (vs) {
        case VoiceState::RECORDING:
            drainMic();
            if (millis() - recStart > MAX_REC_MS || pcmN >= MAX_SAMPLES) Kit::stopRecording();
            break;
        case VoiceState::SAVING: {
            size_t total = pcmN * 2, left = total - pcmPos;
            size_t n = std::min(left, SAVE_CHUNK);
            if (n && saveFile.write((uint8_t *)pcm + pcmPos, n) != n) return finishSave(false);
            pcmPos += n;
            if (pcmPos >= total) finishSave(true);
            break;
        }
        case VoiceState::PLAYING:
            while (pcmPos < pcmN && Audio::playbackSpace() >= 256) pcmPos += Audio::writePlayback(pcm + pcmPos, std::min((size_t)256, pcmN - pcmPos));
            if (pcmPos >= pcmN && Audio::playbackQueued() == 0) Kit::stopPlaying();
            break;
        default: break;
    }
}

// A note is good if it has a WAV header that matches its size. A note cut short by a restart (1.4.0 wrote the
// header last) is repaired from the file size when the data looks complete enough to keep.
bool voiceCheck(const String &path) {
    if (!ok || !LittleFS.exists(path)) return false;
    File f = LittleFS.open(path, FILE_READ);
    if (!f) return false;
    size_t size = f.size();
    uint8_t h[44] = {0};
    bool hdr = f.read(h, 44) == 44 && !memcmp(h, "RIFF", 4) && !memcmp(h + 36, "data", 4);
    f.close();
    uint32_t data = hdr ? (h[40] | h[41] << 8 | h[42] << 16 | (uint32_t)h[43] << 24) : 0;
    uint32_t rate = hdr ? (h[24] | h[25] << 8 | h[26] << 16 | (uint32_t)h[27] << 24) : 0;
    if (size < 44 + 2000 || size > 44 + 2 * 16000 * 25) {  // under ~0.1 s or bigger than any note we make
        LittleFS.remove(path);
        return false;
    }
    if (hdr && data && data <= size - 44 && (rate == 8000 || rate == 16000)) return true;
    // Repair: 1.4.0 recorded 16 kHz and wrote zeros where the header goes until it stopped.
    File w = LittleFS.open(path, "r+");
    if (!w) return false;
    uint8_t nh[44];
    wavHeader(nh, (size - 44) & ~1u);
    if (!hdr) {
        nh[24] = 16000 & 0xFF, nh[25] = 16000 >> 8, nh[26] = 0, nh[27] = 0;
        uint32_t br = 32000;
        for (int i = 0; i < 4; i++) nh[28 + i] = (br >> (8 * i)) & 0xFF;
    }
    w.seek(0);
    bool good = w.write(nh, 44) == 44;
    w.close();
    return good;
}

void removeOrphans(const std::function<bool(uint32_t)> &keep) {
    if (!ok) return;
    std::vector<String> gone;
    File root = LittleFS.open("/");
    if (!root) return;
    for (File f = root.openNextFile(); f; f = root.openNextFile()) {
        String n = f.name();
        if (n.startsWith("/")) n = n.substring(1);
        bool voice = n.startsWith("v") && n.endsWith(".wav");
        if ((voice && !keep(n.substring(1).toInt())) || n.endsWith(".tmp")) gone.push_back("/" + n);
        f.close();
    }
    root.close();
    for (auto &p : gone) LittleFS.remove(p);
}

bool format() {
    LittleFS.end();
    bool r = LittleFS.format();
    ok = LittleFS.begin(true, "/kit", 10, "spiffs");
    return r && ok;
}

}  // namespace KitFs

namespace Kit {
using namespace KitFs;

bool recording() { return vs == VoiceState::RECORDING; }
bool savingVoice() { return vs == VoiceState::SAVING; }
uint32_t recordingMs() { return recording() ? millis() - recStart : 0; }

bool startRecording(uint32_t issueId) {
    if (!ok || vs != VoiceState::IDLE || Timer::state().isActive() || !ensurePcm()) return false;
    pcmN = 0;
    recPrevProfile = Timer::micProfile();
    Timer::setMicProfile(Timer::MicProfile::VOICE);
    if (!Audio::startRecording()) {
        Timer::setMicProfile(recPrevProfile);
        return false;
    }
    voiceId = issueId;
    recStart = millis();
    vs = VoiceState::RECORDING;
    return true;
}

void stopRecording() {
    if (vs != VoiceState::RECORDING) return;
    Audio::stopRecording();
    Timer::setMicProfile(recPrevProfile);
    drainMic();
    if (pcmN < Audio::VOICE_RATE / 4) {  // under a quarter second: nothing worth keeping
        vs = VoiceState::IDLE;
        return;
    }
    saveFile = LittleFS.open(voicePath(voiceId), FILE_WRITE);
    if (!saveFile) {
        vs = VoiceState::IDLE;
        return;
    }
    rawPeakDb = normalise(pcm, pcmN);
    uint8_t h[44];
    wavHeader(h, pcmN * 2);
    saveFile.write(h, 44);
    pcmPos = 0;
    vs = VoiceState::SAVING;  // the loop writes it out a few KB at a time
}

// Drops a recording or save in progress for this note (used before deleting it).
static void cancelVoice(uint32_t issueId) {
    if (voiceId != issueId) return;
    if (vs == VoiceState::RECORDING) {
        Audio::stopRecording();
        Timer::setMicProfile(recPrevProfile);
        vs = VoiceState::IDLE;
    } else if (vs == VoiceState::SAVING) {
        if (saveFile) saveFile.close();
        vs = VoiceState::IDLE;
    }
}

bool playing() { return vs == VoiceState::PLAYING; }
String lastCrash() { return crash; }
String voiceStatus() { return status; }
uint32_t playingId() { return vs == VoiceState::PLAYING ? voiceId : 0; }

static bool fail(const char *why) {
    status = why;
    Serial.printf("voice: %s\n", why);
    return false;
}

bool play(uint32_t issueId) {
    stopPlaying();
    if (!ok) return fail("Can't play: the note storage isn't available.");
    if (vs == VoiceState::RECORDING) return fail("Can't play while recording.");
    if (vs == VoiceState::SAVING) return fail("Still saving the note. Try again in a moment.");
    if (Timer::state().isActive()) return fail("Can't play while a string is running.");
    if (!ensurePcm()) return fail("Can't play: not enough memory.");
    String path = voicePath(issueId);
    if (!voiceCheck(path)) return fail("Can't play: this note is damaged or missing.");
    File f = LittleFS.open(path, FILE_READ);
    if (!f) return fail("Can't play: the note won't open.");
    uint8_t h[44];
    f.read(h, 44);
    uint32_t rate = h[24] | h[25] << 8 | h[26] << 16 | (uint32_t)h[27] << 24;
    if (rate == 16000) {  // a 1.4.0 note: read and halve the rate on the way in
        int16_t tmp[256];
        pcmN = 0;
        size_t got;
        while (pcmN < MAX_SAMPLES && (got = f.read((uint8_t *)tmp, sizeof tmp)) > 0)
            for (size_t i = 0; i + 1 < got / 2 && pcmN < MAX_SAMPLES; i += 2) pcm[pcmN++] = (tmp[i] + tmp[i + 1]) / 2;
    } else pcmN = f.read((uint8_t *)pcm, std::min((size_t)(f.size() - 44), MAX_SAMPLES * 2)) / 2;
    f.close();
    if (!pcmN) return fail("Can't play: the note is empty.");
    int peak = normalise(pcm, pcmN);
    if (!Audio::startPlayback()) return fail("Can't play: the speaker isn't ready (audio chip not found).");
    pcmPos = 0;
    voiceId = issueId;
    vs = VoiceState::PLAYING;
    status = "Playing " + String((pcmN + Audio::VOICE_RATE / 2) / Audio::VOICE_RATE) + " s note (level " + String(peak) +
             " dB" + (peak < -45 ? ", very quiet: the mic may not have picked it up" : "") + ")";
    Serial.println("voice: " + status);
    return true;
}

void stopPlaying() {
    if (vs != VoiceState::PLAYING) return;
    Audio::stopPlayback();
    vs = VoiceState::IDLE;
}

void forgetVoice(uint32_t issueId) {
    if (vs == VoiceState::PLAYING && voiceId == issueId) stopPlaying();
    cancelVoice(issueId);
}

}  // namespace Kit
