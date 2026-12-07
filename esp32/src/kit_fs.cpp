// LittleFS on the "spiffs" flash partition (8 MB), plus the voice-note recorder and player.
#include "kit_fs.h"

#include <LittleFS.h>

#include "audio.h"
#include "kit.h"
#include "timer.h"

namespace KitFs {

static bool ok = false;

bool begin() {
    ok = LittleFS.begin(true, "/kit", 10, "spiffs");  // formats on first use
    return ok;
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

static constexpr uint32_t MAX_REC_MS = 20000;
static File recFile, playFile;
static uint32_t recId = 0, recStart = 0, recBytes = 0;
static bool playActive = false;

static void wavHeader(File &f, uint32_t dataBytes) {
    const uint32_t rate = Audio::VOICE_RATE, byteRate = rate * 2;
    uint8_t h[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0};
    auto put32 = [&](int at, uint32_t v) {
        for (int i = 0; i < 4; i++) h[at + i] = (v >> (8 * i)) & 0xFF;
    };
    put32(4, 36 + dataBytes);
    put32(24, rate);
    put32(28, byteRate);
    h[32] = 2;
    h[34] = 16;
    memcpy(h + 36, "data", 4);
    put32(40, dataBytes);
    f.seek(0);
    f.write(h, 44);
}

static void drainRecording() {
    int16_t buf[512];
    size_t n;
    while ((n = Audio::readRecording(buf, 512)) > 0) {
        recFile.write((uint8_t *)buf, n * 2);
        recBytes += n * 2;
    }
}

void loop() {
    if (recFile) {
        drainRecording();
        if (millis() - recStart > MAX_REC_MS) Kit::stopRecording();
    }
    if (playActive) {
        int16_t buf[512];
        while (playFile && playFile.available() && Audio::playbackSpace() >= 512) {
            int n = playFile.read((uint8_t *)buf, sizeof buf) / 2;
            if (n <= 0) break;
            Audio::writePlayback(buf, n);
        }
        if ((!playFile || !playFile.available()) && Audio::playbackQueued() == 0) Kit::stopPlaying();
    }
}

}  // namespace KitFs

namespace Kit {
using namespace KitFs;

bool recording() { return (bool)recFile; }
uint32_t recordingMs() { return recFile ? millis() - recStart : 0; }

bool startRecording(uint32_t issueId) {
    if (!ok || recFile || Timer::state().isActive()) return false;
    stopPlaying();
    recFile = LittleFS.open(voicePath(issueId), FILE_WRITE);
    if (!recFile) return false;
    uint8_t zero[44] = {0};
    recFile.write(zero, 44);
    recId = issueId;
    recBytes = 0;
    recStart = millis();
    if (!Audio::startRecording()) {
        recFile.close();
        LittleFS.remove(voicePath(issueId));
        return false;
    }
    return true;
}

void stopRecording() {
    if (!recFile) return;
    Audio::stopRecording();
    drainRecording();
    wavHeader(recFile, recBytes);
    recFile.close();
    setIssueVoice(recId, recBytes > Audio::VOICE_RATE / 2);  // keep anything over a quarter second
    if (recBytes <= Audio::VOICE_RATE / 2) LittleFS.remove(voicePath(recId));
}

bool playing() { return playActive; }

bool play(uint32_t issueId) {
    stopPlaying();
    if (!ok || recFile || Timer::state().isActive()) return false;
    playFile = LittleFS.open(voicePath(issueId), FILE_READ);
    if (!playFile) return false;
    playFile.seek(44);
    if (!Audio::startPlayback()) {
        playFile.close();
        return false;
    }
    playActive = true;
    return true;
}

void stopPlaying() {
    if (playFile) playFile.close();
    if (playActive) Audio::stopPlayback();
    playActive = false;
}

}  // namespace Kit
