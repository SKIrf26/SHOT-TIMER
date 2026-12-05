// ISSF 25 m pistol series runner. The screen turns red and green the way the targets or lights do:
// LOAD countdown, ATTENTION (red, 7 s), then the series window(s) in green with a beep at the start and end.
// Shots fired outside a green window are counted as late. After each series you type in the score.
#include "audio.h"
#include "board.h"
#include "storage.h"
#include "timer.h"
#include "ui_pages.h"
#include "webexport.h"

namespace IssfPage {
using namespace UI;

enum class Ph : uint8_t { IDLE, LOAD, ATTENTION, GREEN, RED_GAP, DONE };

struct Course {
    int series;
    float limits[12];
    int windows;      // green windows per series (duel: 5)
    float windowSec;  // duel window length
    int shotsPerSeries;
};

static Course course(IssfEvent e) {
    switch (e) {
        case IssfEvent::RAPID_FIRE: return {12, {8, 8, 6, 6, 4, 4, 8, 8, 6, 6, 4, 4}, 1, 0, 5};
        case IssfEvent::PISTOL_PRECISION: return {6, {300, 300, 300, 300, 300, 300}, 1, 0, 5};
        case IssfEvent::PISTOL_DUEL: return {6, {3, 3, 3, 3, 3, 3}, 5, 3, 5};
        case IssfEvent::STANDARD: return {12, {150, 150, 150, 150, 20, 20, 20, 20, 10, 10, 10, 10}, 1, 0, 5};
    }
    return {12, {8, 8, 6, 6, 4, 4, 8, 8, 6, 6, 4, 4}, 1, 0, 5};
}

static constexpr float ATTENTION_SEC = 7.0f;
static constexpr float DUEL_RED_SEC = 7.0f;
static constexpr int SR = Audio::SAMPLE_RATE;

static Ph ph = Ph::IDLE;
static int seriesIdx = 0;  // 0-based
static IssfEvent builtEvent;
static int64_t phaseEnd = 0;        // sample when the current phase ends
static int64_t greenStart[5], greenEnd[5];
static int64_t firstGreen = 0, seriesEnd = 0;
static int windowIdx = 0;
static std::vector<Shot> shots;
static int late = 0;
static uint32_t loadEndMs = 0;
static bool active = false;

static lv_obj_t *root, *hdr, *big, *sub, *info, *shotsLbl, *btnRow, *mainBtn, *sideBtn, *resultBox;
static Ph shownPh = Ph::DONE;
static int shownSecs = -1;
static size_t shownShots = (size_t)-1;

bool busy() { return ph == Ph::LOAD || ph == Ph::ATTENTION || ph == Ph::GREEN || ph == Ph::RED_GAP; }

static float limitNow() { return course(S().issfEvent).limits[seriesIdx % course(S().issfEvent).series]; }

static void setBg(lv_color_t bg, lv_color_t fg) {
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(root, bg, 0);
    lv_obj_set_style_text_color(big, fg, 0);
    lv_obj_set_style_text_color(sub, fg, 0);
    lv_obj_set_style_text_color(hdr, fg, 0);
    lv_obj_set_style_text_color(info, fg, 0);
    lv_obj_set_style_text_color(shotsLbl, fg, 0);
}

static void onEvent(const Audio::Event &e) {
    if (e.type != Audio::EV_SHOT || firstGreen == 0) return;
    // Count shots while the series runs, and for one second after it ends (they are late).
    bool open = busy() || (ph == Ph::DONE && e.sample <= seriesEnd + Audio::loopLatencySamples() + SR);
    if (!open) return;
    int64_t lat = Audio::loopLatencySamples();
    bool inWindow = false;
    const Course c = course(S().issfEvent);
    for (int k = 0; k < c.windows; k++)
        if (e.sample >= greenStart[k] + lat && e.sample <= greenEnd[k] + lat) inWindow = true;
    double t = (double)(e.sample - (firstGreen + lat)) / SR;
    shots.push_back({t, e.db});
    if (!inWindow) late++;
}

static void startSeries() {
    if (WebExport::running()) {
        toast("Turn off Wi-Fi export first (History page).");
        return;
    }
    shots.clear();
    late = 0;
    firstGreen = 0;
    Audio::resetDetector();
    Audio::cancelBeeps();
    if (S().issfLoadSec > 0) {
        ph = Ph::LOAD;
        loadEndMs = millis() + S().issfLoadSec * 1000;
    } else {
        ph = Ph::ATTENTION;
        loadEndMs = 0;
    }
    active = true;
    shownPh = Ph::DONE;
}

static void scheduleAttention() {
    // Called once when ATTENTION begins: plan every window by sample count.
    const Course c = course(S().issfEvent);
    int64_t now = Audio::currentSample();
    int64_t t = now + (int64_t)(ATTENTION_SEC * SR);
    float lim = limitNow();
    for (int k = 0; k < c.windows; k++) {
        float len = c.windows > 1 ? c.windowSec : lim;
        greenStart[k] = t;
        greenEnd[k] = t + (int64_t)(len * SR);
        Audio::scheduleBeep(greenStart[k], -1, S().beepFreqHz, c.windows > 1 ? 200 : 300);
        Audio::scheduleBeep(greenEnd[k], -1, 900, c.windows > 1 ? 150 : 500);
        t = greenEnd[k] + (int64_t)(DUEL_RED_SEC * SR);
    }
    firstGreen = greenStart[0];
    seriesEnd = greenEnd[c.windows - 1];
    windowIdx = 0;
    phaseEnd = greenStart[0];
}

static void abortSeries() {
    Audio::cancelBeeps();
    ph = Ph::IDLE;
    active = false;
    shownPh = Ph::DONE;
    toast("Series stopped.");
}

static void saveSeries(const char *scoreText) {
    ShotString s;
    s.id = newId();
    s.createdAt = Board::nowMs();
    s.discipline = "issf";
    s.mode = StartMode::INSTANT;
    s.matchName = S().matchName;
    s.issfEvent = issfEventKey(S().issfEvent);
    s.seriesNo = seriesIdx + 1;
    s.timeLimitSec = limitNow();
    s.lateShots = late;
    s.shots = shots;
    s.beepSynced = true;
    s.number = Storage::highestNumber() + 1;
    String v(scoreText);
    v.trim();
    v.replace(',', '.');
    if (v.length()) {
        s.hasPoints = true;
        s.points = v.toDouble();
    }
    Storage::save(s);
}

// ------------------------------------------------------------------ screen

static void showIdle();
static void showDone(bool full);

static void clearResult() {
    if (resultBox) {
        lv_obj_delete(resultBox);
        resultBox = nullptr;
    }
}

static void showIdle() {
    clearResult();
    setBg(P.bg, P.onBg);
    const Course c = course(S().issfEvent);
    String h = String(issfEventLabel(S().issfEvent)) + (S().matchName.length() ? " · " + S().matchName : String(""));
    lv_label_set_text(hdr, h.c_str());
    String bigT = "Series " + String(seriesIdx + 1);
    lv_obj_set_style_text_font(big, &lv_font_montserrat_48, 0);
    lv_label_set_text(big, bigT.c_str());
    String st;
    if (c.windows > 1) st = "5 x (7 s red, 3 s green), one shot each";
    else st = String(c.shotsPerSeries) + " shots in " + Fmt::num(limitNow()) + " s";
    lv_label_set_text(sub, st.c_str());
    String in = "of " + String(c.series) + " · ";
    in += S().issfLoadSec ? "LOAD " + String(S().issfLoadSec) + " s, then ATTENTION" : String("ATTENTION right away");
    lv_label_set_text(info, in.c_str());
    lv_label_set_text(shotsLbl, "");
    lv_obj_remove_flag(btnRow, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(buttonLabel(mainBtn), "START SERIES");
    lv_obj_set_style_bg_color(mainBtn, P.go, 0);
    lv_label_set_text(buttonLabel(sideBtn), LV_SYMBOL_RIGHT);
    lv_obj_remove_flag(sideBtn, LV_OBJ_FLAG_HIDDEN);
}

static void showDone(bool full) {
    setBg(P.bg, P.onBg);
    lv_obj_set_style_text_font(big, &lv_font_montserrat_48, 0);
    lv_label_set_text(big, (String(shots.size()) + " shots").c_str());
    String st = late ? String(late) + " late (outside the green)" : String("none late");
    lv_label_set_text(sub, st.c_str());
    lv_obj_set_style_text_color(sub, late ? P.error : P.go, 0);
    lv_label_set_text(info, ("Series " + String(seriesIdx + 1) + " · " + Fmt::num(limitNow()) + " s").c_str());
    String times;
    for (size_t i = 0; i < shots.size() && i < 10; i++) {
        if (i) times += "  ";
        times += Fmt::t(shots[i].timeSec);
    }
    lv_label_set_text(shotsLbl, times.c_str());
    lv_obj_add_flag(btnRow, LV_OBJ_FLAG_HIDDEN);
    if (!full) return;

    clearResult();
    resultBox = card(root);
    static String scoreText;
    scoreText = "";
    textField(resultBox, "Score for this series (optional)", "", true, [](const char *t) { scoreText = t; });
    lv_obj_t *r = row(resultBox, 52);
    lv_obj_t *redo = button(r, "Redo", P.surfaceVar, P.onBg, &lv_font_montserrat_16, [] {
        lv_async_call(
            [](void *) {
                hideKeyboard();
                ph = Ph::IDLE;
                shownPh = Ph::DONE;
            },
            nullptr);
    });
    lv_obj_set_size(redo, 80, 48);
    lv_obj_t *save = button(r, "Save & next", P.primary, P.onPrimary, &lv_font_montserrat_20, [] {
        lv_async_call(
            [](void *) {
                hideKeyboard();
                saveSeries(scoreText.c_str());
                seriesIdx = (seriesIdx + 1) % course(S().issfEvent).series;
                toast(Storage::sdOk() ? "Series saved" : "Saved until power off (no SD card)");
                ph = Ph::IDLE;
                shownPh = Ph::DONE;
            },
            nullptr);
    });
    lv_obj_set_height(save, 48);
    lv_obj_set_flex_grow(save, 1);
}

void build(lv_obj_t *pg) {
    root = pg;
    resultBox = nullptr;
    builtEvent = S().issfEvent;
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(pg, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(pg, 10, 0);
    lv_obj_set_style_pad_row(pg, 8, 0);

    hdr = label(pg, "", &lv_font_montserrat_14, P.onBgDim);
    lv_obj_set_width(hdr, LV_PCT(100));
    lv_obj_set_style_text_align(hdr, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(hdr, LV_LABEL_LONG_DOT);
    big = label(pg, "", &lv_font_montserrat_48, P.onBg);
    lv_obj_set_style_pad_top(big, 16, 0);
    sub = label(pg, "", &lv_font_montserrat_20, P.onBg);
    lv_obj_set_width(sub, LV_PCT(100));
    lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_WRAP);
    info = label(pg, "", &lv_font_montserrat_14, P.onBgDim);
    lv_obj_set_width(info, LV_PCT(100));
    lv_obj_set_style_text_align(info, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(info, LV_LABEL_LONG_WRAP);
    shotsLbl = label(pg, "", &lv_font_montserrat_16, P.onBg);
    lv_obj_set_width(shotsLbl, LV_PCT(100));
    lv_obj_set_style_text_align(shotsLbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(shotsLbl, LV_LABEL_LONG_WRAP);

    lv_obj_t *sp = plain(pg);
    lv_obj_set_flex_grow(sp, 1);

    btnRow = row(pg, 72);
    mainBtn = button(btnRow, "START SERIES", P.go, lv_color_white(), &lv_font_montserrat_24, nullptr);
    lv_obj_set_height(mainBtn, 72);
    lv_obj_set_flex_grow(mainBtn, 1);
    on(mainBtn, LV_EVENT_SHORT_CLICKED, [](lv_event_t *) {
        if (ph == Ph::IDLE) startSeries();
        else if (ph == Ph::LOAD) {
            ph = Ph::ATTENTION;  // skip the rest of the load time
        } else toast("Hold to stop the series.");
    });
    on(mainBtn, LV_EVENT_LONG_PRESSED, [](lv_event_t *) {
        if (busy()) abortSeries();
    });
    sideBtn = button(btnRow, LV_SYMBOL_RIGHT, P.surfaceVar, P.onBg, &lv_font_montserrat_20, [] {
        if (ph != Ph::IDLE) return;
        seriesIdx = (seriesIdx + 1) % course(S().issfEvent).series;
        shownPh = Ph::DONE;
    });
    lv_obj_set_size(sideBtn, 64, 72);

    if (busy()) abortSeries();
    if (ph == Ph::DONE) ph = Ph::IDLE;
    shownPh = Ph::DONE;
}

void enter() {
    Timer::setEventSink(onEvent);
    if (builtEvent != S().issfEvent) seriesIdx = 0;
}

void leave() {
    Timer::setEventSink(nullptr);
    if (busy()) abortSeries();
}

void onBoot() {
    if (ph == Ph::IDLE) startSeries();
    else if (ph == Ph::LOAD) ph = Ph::ATTENTION;
    else if (busy()) abortSeries();
}

void update() {
    int64_t now = Audio::currentSample();
    const Course c = course(S().issfEvent);

    // Advance the series
    if (ph == Ph::LOAD && millis() >= loadEndMs) ph = Ph::ATTENTION;
    if (ph == Ph::ATTENTION && active && firstGreen == 0) scheduleAttention();
    if (ph == Ph::ATTENTION && firstGreen && now >= greenStart[0]) ph = Ph::GREEN;
    if (ph == Ph::GREEN && now >= greenEnd[windowIdx]) {
        if (windowIdx + 1 < c.windows) ph = Ph::RED_GAP;
        else {
            ph = Ph::DONE;
            active = false;
        }
    }
    if (ph == Ph::RED_GAP && now >= greenStart[windowIdx + 1]) {
        windowIdx++;
        ph = Ph::GREEN;
    }

    int secs = 0;
    switch (ph) {
        case Ph::LOAD: secs = (int)((loadEndMs - millis() + 999) / 1000); break;
        case Ph::ATTENTION: secs = firstGreen ? (int)((greenStart[0] - now + SR - 1) / SR) : 7; break;
        case Ph::GREEN: secs = (int)((greenEnd[windowIdx] - now + SR - 1) / SR); break;
        case Ph::RED_GAP: secs = (int)((greenStart[windowIdx + 1] - now + SR - 1) / SR); break;
        default: break;
    }

    if (ph == shownPh && secs == shownSecs && shots.size() == shownShots) return;
    bool phaseChanged = ph != shownPh;
    shownPh = ph;
    shownSecs = secs;
    shownShots = shots.size();

    lv_color_t red = lv_color_hex(0xB71C1C), green = lv_color_hex(0x1B5E20), amber = lv_color_hex(0xE65100);
    String count = "Shots " + String(shots.size()) + (late ? "  ·  late " + String(late) : String(""));
    switch (ph) {
        case Ph::IDLE: showIdle(); break;
        case Ph::DONE:
            showDone(phaseChanged);
            break;
        case Ph::LOAD:
            clearResult();
            setBg(amber, lv_color_white());
            lv_obj_set_style_text_font(big, &font_mono_96, 0);
            lv_label_set_text(big, String(secs).c_str());
            lv_label_set_text(sub, "LOAD");
            lv_label_set_text(info, "Tap to skip to ATTENTION. Hold to stop.");
            lv_label_set_text(shotsLbl, "");
            lv_label_set_text(buttonLabel(mainBtn), "SKIP");
            lv_obj_set_style_bg_color(mainBtn, lv_color_hex(0x8D3A00), 0);
            lv_obj_add_flag(sideBtn, LV_OBJ_FLAG_HIDDEN);
            break;
        case Ph::ATTENTION:
        case Ph::RED_GAP:
            setBg(red, lv_color_white());
            lv_obj_set_style_text_font(big, &font_mono_96, 0);
            lv_label_set_text(big, String(secs).c_str());
            lv_label_set_text(sub, ph == Ph::ATTENTION ? "ATTENTION" : "WAIT");
            lv_label_set_text(info, c.windows > 1 ? ("Window " + String(windowIdx + (ph == Ph::RED_GAP ? 2 : 1)) + " of 5").c_str()
                                                  : "Arm down at 45 degrees");
            lv_label_set_text(shotsLbl, count.c_str());
            lv_label_set_text(buttonLabel(mainBtn), "HOLD TO STOP");
            lv_obj_set_style_bg_color(mainBtn, lv_color_hex(0x7F0000), 0);
            lv_obj_add_flag(sideBtn, LV_OBJ_FLAG_HIDDEN);
            break;
        case Ph::GREEN:
            setBg(green, lv_color_white());
            lv_obj_set_style_text_font(big, &font_mono_96, 0);
            lv_label_set_text(big, String(secs).c_str());
            lv_label_set_text(sub, "FIRE");
            lv_label_set_text(info, c.windows > 1 ? ("Window " + String(windowIdx + 1) + " of 5").c_str()
                                                  : ("Series " + String(seriesIdx + 1) + " · " + Fmt::num(limitNow()) + " s").c_str());
            lv_label_set_text(shotsLbl, count.c_str());
            lv_label_set_text(buttonLabel(mainBtn), "HOLD TO STOP");
            lv_obj_set_style_bg_color(mainBtn, lv_color_hex(0x0D3311), 0);
            lv_obj_add_flag(sideBtn, LV_OBJ_FLAG_HIDDEN);
            break;
    }
}

}  // namespace IssfPage
