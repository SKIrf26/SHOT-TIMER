#include "ui.h"

#include <functional>

#include "audio.h"
#include "board.h"
#include "storage.h"
#include "timer.h"
#include "webexport.h"

LV_FONT_DECLARE(font_mono_96);
LV_FONT_DECLARE(font_mono_26);

#define STAGETIMER_VERSION "1.0.0"

namespace UI {

// ------------------------------------------------------------------ theme

struct Palette {
    lv_color_t bg, surface, surfaceVar, onBg, onBgDim, primary, secondary, onPrimary, error, go, stop;
};

static Palette P;
static bool themeOutdoor = true;

static void makePalette(bool outdoor) {
    themeOutdoor = outdoor;
    if (outdoor) {
        P.bg = lv_color_hex(0xFFFFFF);
        P.surface = lv_color_hex(0xF5F5F5);
        P.surfaceVar = lv_color_hex(0xE0E0E0);
        P.onBg = lv_color_hex(0x000000);
        P.onBgDim = lv_color_hex(0x555555);
        P.primary = lv_color_hex(0xBF360C);
        P.secondary = lv_color_hex(0xE65100);
        P.onPrimary = lv_color_hex(0xFFFFFF);
        P.error = lv_color_hex(0xC62828);
    } else {
        P.bg = lv_color_hex(0x000000);
        P.surface = lv_color_hex(0x141414);
        P.surfaceVar = lv_color_hex(0x2A2A2A);
        P.onBg = lv_color_hex(0xFFFFFF);
        P.onBgDim = lv_color_hex(0x9E9E9E);
        P.primary = lv_color_hex(0xFF9800);
        P.secondary = lv_color_hex(0xFFB74D);
        P.onPrimary = lv_color_hex(0x000000);
        P.error = lv_color_hex(0xFF5252);
    }
    P.go = lv_color_hex(0x2E7D32);
    P.stop = lv_color_hex(0xC62828);
}

// ------------------------------------------------------------------ small helpers

static lv_display_t *display = nullptr;

static lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color) {
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    return l;
}

static lv_obj_t *plain(lv_obj_t *parent) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    return o;
}

static lv_obj_t *row(lv_obj_t *parent, int height = LV_SIZE_CONTENT) {
    lv_obj_t *r = plain(parent);
    lv_obj_set_size(r, LV_PCT(100), height);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 6, 0);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    return r;
}

static lv_obj_t *column(lv_obj_t *parent) {
    lv_obj_t *c = plain(parent);
    lv_obj_set_size(c, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(c, 4, 0);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    return c;
}

// Callbacks with captured state, freed with the object.
struct Cb {
    lv_event_code_t code;
    std::function<void(lv_event_t *)> fn;
};

static void cbTrampoline(lv_event_t *e) {
    Cb *c = (Cb *)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == c->code) c->fn(e);
    if (code == LV_EVENT_DELETE) delete c;
}

static void on(lv_obj_t *obj, lv_event_code_t code, std::function<void(lv_event_t *)> fn) {
    lv_obj_add_event_cb(obj, cbTrampoline, LV_EVENT_ALL, new Cb{code, fn});
}

static lv_obj_t *button(lv_obj_t *parent, const char *text, lv_color_t bg, lv_color_t fg, const lv_font_t *font,
                        std::function<void()> click) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_style_bg_color(b, bg, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t *l = label(b, text, font, fg);
    lv_obj_center(l);
    if (click) on(b, LV_EVENT_CLICKED, [click](lv_event_t *) { click(); });
    return b;
}

static lv_obj_t *buttonLabel(lv_obj_t *b) { return lv_obj_get_child(b, 0); }

// ------------------------------------------------------------------ toast and keyboard

static lv_obj_t *toastObj = nullptr;
static lv_timer_t *toastTimer = nullptr;

void toast(const char *msg) {
    if (!toastObj) {
        toastObj = lv_label_create(lv_layer_top());
        lv_obj_set_style_bg_opa(toastObj, LV_OPA_90, 0);
        lv_obj_set_style_pad_all(toastObj, 10, 0);
        lv_obj_set_style_radius(toastObj, 8, 0);
        lv_obj_set_width(toastObj, 290);
        lv_label_set_long_mode(toastObj, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(toastObj, &lv_font_montserrat_16, 0);
        lv_obj_align(toastObj, LV_ALIGN_BOTTOM_MID, 0, -96);
    }
    lv_obj_set_style_bg_color(toastObj, P.onBg, 0);
    lv_obj_set_style_text_color(toastObj, P.bg, 0);
    lv_label_set_text(toastObj, msg);
    lv_obj_remove_flag(toastObj, LV_OBJ_FLAG_HIDDEN);
    if (toastTimer) lv_timer_delete(toastTimer);
    toastTimer = lv_timer_create(
        [](lv_timer_t *) {
            if (toastObj) lv_obj_add_flag(toastObj, LV_OBJ_FLAG_HIDDEN);
            toastTimer = nullptr;
        },
        2800, nullptr);
    lv_timer_set_repeat_count(toastTimer, 1);
}

static lv_obj_t *keyboard = nullptr;
static lv_obj_t *kbSpacer = nullptr;  // grows the scrolling page so the field can sit above the keyboard

static void hideKeyboard() {
    if (!keyboard) return;
    lv_obj_t *ta = lv_keyboard_get_textarea(keyboard);
    if (ta) lv_obj_remove_state(ta, LV_STATE_FOCUSED);
    lv_keyboard_set_textarea(keyboard, nullptr);
    lv_obj_add_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
    if (kbSpacer) lv_obj_set_height(kbSpacer, 0);
    kbSpacer = nullptr;
}

static void ensureKeyboard() {
    if (keyboard) return;
    keyboard = lv_keyboard_create(lv_layer_top());
    lv_obj_set_size(keyboard, 320, 200);
    lv_obj_align(keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(
        keyboard, [](lv_event_t *) { hideKeyboard(); }, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(
        keyboard, [](lv_event_t *) { hideKeyboard(); }, LV_EVENT_CANCEL, nullptr);
}

// A text field that opens the on-screen keyboard. spacer: an empty object at the end of the scrolling page.
static lv_obj_t *textField(lv_obj_t *parent, const char *placeholder, const String &value, bool numeric,
                           lv_obj_t **spacer, std::function<void(const char *)> changed) {
    lv_obj_t *ta = lv_textarea_create(parent);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_placeholder_text(ta, placeholder);
    lv_textarea_set_text(ta, value.c_str());
    lv_obj_set_width(ta, LV_PCT(100));
    lv_obj_set_style_text_font(ta, &lv_font_montserrat_20, 0);
    if (numeric) lv_textarea_set_accepted_chars(ta, "0123456789., ");
    on(ta, LV_EVENT_CLICKED, [ta, numeric, spacer](lv_event_t *) {
        ensureKeyboard();
        lv_keyboard_set_mode(keyboard, numeric ? LV_KEYBOARD_MODE_NUMBER : LV_KEYBOARD_MODE_TEXT_LOWER);
        lv_keyboard_set_textarea(keyboard, ta);
        lv_obj_remove_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
        if (spacer && *spacer) {
            kbSpacer = *spacer;
            lv_obj_set_height(kbSpacer, 210);
        }
        lv_obj_scroll_to_view_recursive(ta, LV_ANIM_ON);
    });
    on(ta, LV_EVENT_VALUE_CHANGED, [ta, changed](lv_event_t *) { changed(lv_textarea_get_text(ta)); });
    return ta;
}

// ------------------------------------------------------------------ app state

enum Page { PAGE_TIMER = 0, PAGE_HISTORY, PAGE_SETTINGS };
static Page page = PAGE_TIMER;
static bool rebuildRequested = false;
static bool settingsDirty = false;
static uint32_t settingsChangedAt = 0;

static lv_obj_t *tabBtns[3];
static lv_obj_t *pages[3];
static lv_obj_t *batteryLbl;
static lv_obj_t *reviewLayer = nullptr;

// Timer page widgets
static lv_obj_t *tSummary, *tBig, *tShots, *tFirst, *tSplit, *tInfo, *tMeter, *tMeterThr, *tList, *tStart, *tReview;
static uint32_t shownVersion = 0xFFFFFFFF;
static uint32_t shownShotsVersion = 0xFFFFFFFF;
static Phase shownPhase = Phase::IDLE;

// Settings page widgets that update live
static lv_obj_t *sMeter = nullptr, *sMeterThr = nullptr, *sLoudest = nullptr, *sClock = nullptr;
static lv_obj_t *settingsSpacer = nullptr;
static lv_obj_t *reviewSpacer = nullptr;

// History page
static lv_obj_t *hList = nullptr, *hWifi = nullptr;
static size_t shownHistoryCount = (size_t)-1;

static TimerSettings S;  // working copy of the settings

static void settingsChanged() {
    Timer::updateSettings(S);
    settingsDirty = true;
    settingsChangedAt = millis();
    lv_label_set_text(tSummary, S.summary().c_str());
}

static void showPage(Page p);
static void buildAll();
static void refreshHistory();

// ------------------------------------------------------------------ level meter (-60..0 dB)

static constexpr int METER_MIN_DB = -60;

static lv_obj_t *meter(lv_obj_t *parent, lv_obj_t **thrMarker) {
    lv_obj_t *wrap = plain(parent);
    lv_obj_set_size(wrap, LV_PCT(100), 14);
    lv_obj_remove_flag(wrap, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *bar = lv_bar_create(wrap);
    lv_obj_set_size(bar, LV_PCT(100), 14);
    lv_bar_set_range(bar, METER_MIN_DB, 0);
    lv_bar_set_value(bar, METER_MIN_DB, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, P.surfaceVar, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, P.primary, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, 3, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 3, LV_PART_INDICATOR);
    lv_obj_set_style_anim_duration(bar, 0, 0);
    lv_obj_t *m = plain(wrap);
    lv_obj_set_size(m, 3, 14);
    lv_obj_set_style_bg_opa(m, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(m, P.onBg, 0);
    *thrMarker = m;
    return bar;
}

static void placeThreshold(lv_obj_t *bar, lv_obj_t *marker, float thrDb) {
    float *last = (float *)lv_obj_get_user_data(marker);
    if (last && *last == thrDb) return;
    if (!last) {
        last = new float;
        lv_obj_set_user_data(marker, last);
        on(marker, LV_EVENT_DELETE, [last](lv_event_t *) { delete last; });
    }
    *last = thrDb;
    lv_obj_update_layout(bar);
    int w = lv_obj_get_width(bar);
    float f = (thrDb - METER_MIN_DB) / (float)(-METER_MIN_DB);
    f = constrain(f, 0.0f, 1.0f);
    lv_obj_set_x(marker, (int)(f * (w - 3)));
}

static void setMeter(lv_obj_t *bar, float db, float thrDb) {
    int v = (int)constrain(db, (float)METER_MIN_DB, 0.0f);
    lv_bar_set_value(bar, v, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, db >= thrDb ? P.stop : P.primary, LV_PART_INDICATOR);
}

// ------------------------------------------------------------------ timer page

static void startOrStop(bool fromHold) {
    const TimerState &st = Timer::state();
    if (st.isActive()) {
        if (st.phase == Phase::RUNNING && S.longPressStop && !fromHold) {
            toast("Hold STOP to end the string.");
            return;
        }
        Timer::stop();
    } else {
        if (WebExport::running()) {
            toast("Turn off Wi-Fi export first (History page).");
            return;
        }
        hideKeyboard();
        Timer::start();
    }
}

static void buildTimerPage(lv_obj_t *pg) {
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(pg, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(pg, 8, 0);
    lv_obj_set_style_pad_row(pg, 4, 0);
    lv_obj_remove_flag(pg, LV_OBJ_FLAG_SCROLLABLE);

    tSummary = label(pg, S.summary().c_str(), &lv_font_montserrat_12, P.onBgDim);
    lv_obj_set_width(tSummary, LV_PCT(100));
    lv_obj_set_style_text_align(tSummary, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(tSummary, LV_LABEL_LONG_DOT);

    tBig = label(pg, "0.00", &font_mono_96, P.onBg);
    lv_obj_set_height(tBig, 104);
    lv_obj_set_style_text_align(tBig, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(tBig, LV_PCT(100));

    lv_obj_t *stats = row(pg);
    lv_obj_set_flex_align(stats, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    auto stat = [&](const char *name, lv_obj_t **val) {
        lv_obj_t *c = plain(stats);
        lv_obj_set_size(c, 96, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        label(c, name, &lv_font_montserrat_12, P.onBgDim);
        *val = label(c, "--", &font_mono_26, P.onBg);
    };
    stat("SHOTS", &tShots);
    stat("FIRST", &tFirst);
    stat("SPLIT", &tSplit);

    tInfo = label(pg, "", &lv_font_montserrat_14, P.onBgDim);
    lv_obj_set_width(tInfo, LV_PCT(100));
    lv_obj_set_style_text_align(tInfo, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(tInfo, LV_LABEL_LONG_WRAP);

    tMeter = meter(pg, &tMeterThr);

    tList = plain(pg);
    lv_obj_set_width(tList, LV_PCT(100));
    lv_obj_set_flex_grow(tList, 1);
    lv_obj_set_flex_flow(tList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(tList, LV_DIR_VER);

    lv_obj_t *bottom = row(pg, 72);
    tStart = button(bottom, "START", P.go, lv_color_white(), &lv_font_montserrat_28, nullptr);
    lv_obj_set_height(tStart, 72);
    lv_obj_set_flex_grow(tStart, 1);
    on(tStart, LV_EVENT_SHORT_CLICKED, [](lv_event_t *) { startOrStop(false); });
    on(tStart, LV_EVENT_LONG_PRESSED, [](lv_event_t *) {
        if (Timer::state().phase == Phase::RUNNING) startOrStop(true);
    });
    tReview = button(bottom, "Review", P.surfaceVar, P.onBg, &lv_font_montserrat_20,
                     [] { openReview(Timer::lastString()); });
    lv_obj_set_size(tReview, 104, 72);
    lv_obj_add_flag(tReview, LV_OBJ_FLAG_HIDDEN);

    shownVersion = 0xFFFFFFFF;
    shownShotsVersion = 0xFFFFFFFF;
}

static void addShotRow(lv_obj_t *list, const std::vector<Shot> &shots, size_t i) {
    lv_obj_t *r = row(list, 34);
    lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_color(r, P.surfaceVar, 0);
    lv_obj_t *n = label(r, ("#" + String(i + 1)).c_str(), &lv_font_montserrat_16, P.onBgDim);
    lv_obj_set_width(n, 48);
    lv_obj_t *t = label(r, Fmt::t(shots[i].timeSec).c_str(), &font_mono_26, P.onBg);
    lv_obj_set_width(t, 120);
    String sp = i == 0 ? String("first") : "+" + Fmt::t(shots[i].timeSec - shots[i - 1].timeSec);
    lv_obj_t *s = label(r, sp.c_str(), i == 0 ? &lv_font_montserrat_16 : &font_mono_26, P.onBgDim);
    lv_obj_set_flex_grow(s, 1);
    lv_obj_set_style_text_align(s, LV_TEXT_ALIGN_RIGHT, 0);
}

static void updateTimerPage() {
    const TimerState &st = Timer::state();
    if (st.version == shownVersion) return;
    shownVersion = st.version;

    double lastShot = st.shots.empty() ? -1 : st.shots.back().timeSec;
    if (st.phase == Phase::WAITING) {
        lv_obj_set_style_text_font(tBig, &lv_font_montserrat_48, 0);
        lv_obj_set_style_text_color(tBig, P.secondary, 0);
        lv_obj_set_style_pad_top(tBig, 26, 0);
        lv_label_set_text(tBig, "STANDBY");
    } else {
        double v = st.phase == Phase::RUNNING ? (lastShot >= 0 ? lastShot : st.elapsedSec) : (lastShot >= 0 ? lastShot : 0);
        String txt = Fmt::t(v);
        bool big = v < 100;
        lv_obj_set_style_text_font(tBig, big ? &font_mono_96 : &lv_font_montserrat_48, 0);
        lv_obj_set_style_pad_top(tBig, big ? 0 : 26, 0);
        lv_obj_set_style_text_color(tBig, (st.phase == Phase::RUNNING && lastShot < 0) ? P.onBgDim : P.onBg, 0);
        lv_label_set_text(tBig, txt.c_str());
    }

    lv_label_set_text(tShots, String(st.shots.size()).c_str());
    lv_label_set_text(tFirst, st.shots.empty() ? "--" : Fmt::t(st.shots.front().timeSec).c_str());
    size_t n = st.shots.size();
    lv_label_set_text(tSplit, n >= 2 ? Fmt::t(st.shots[n - 1].timeSec - st.shots[n - 2].timeSec).c_str() : "--");

    // Info line
    const TimerSettings &rs = Timer::settings();
    String info;
    lv_color_t infoColor = P.onBgDim;
    if (st.phase == Phase::RUNNING) {
        info = "Clock " + Fmt::t(st.elapsedSec);
        if (rs.parEnabled && !rs.parTimesSec.empty() && rs.startMode != StartMode::LISTEN)
            info += "  ·  Par beeps " + String(st.parsPlayed) + "/" + String(rs.parTimesSec.size());
    } else if (st.phase == Phase::DONE && !st.beepSynced && Timer::lastString().mode != StartMode::LISTEN) {
        info = "The mic didn't clearly hear the start beep, so times may be off by a few hundredths. Turn the volume up.";
        infoColor = P.error;
    } else if (st.error.length()) {
        info = st.error;
        infoColor = P.error;
    } else if (WebExport::running()) {
        info = "Wi-Fi export is on";
    }
    lv_label_set_text(tInfo, info.c_str());
    lv_obj_set_style_text_color(tInfo, infoColor, 0);

    setMeter(tMeter, st.isActive() ? st.levelDb : -90, S.thresholdDb);
    placeThreshold(tMeter, tMeterThr, S.thresholdDb);

    if (st.shotsVersion != shownShotsVersion) {
        // Newest first. Locating the start beep shifts every time, so the whole list is redrawn.
        lv_obj_clean(tList);
        for (size_t i = n; i-- > 0;) addShotRow(tList, st.shots, i);
        shownShotsVersion = st.shotsVersion;
    }

    bool active = st.isActive();
    lv_obj_t *sl = buttonLabel(tStart);
    if (active) {
        lv_obj_set_style_bg_color(tStart, P.stop, 0);
        lv_label_set_text(sl, (st.phase == Phase::RUNNING && S.longPressStop) ? "HOLD TO STOP" : "STOP");
        lv_obj_set_style_text_font(sl, (st.phase == Phase::RUNNING && S.longPressStop) ? &lv_font_montserrat_24
                                                                                       : &lv_font_montserrat_28,
                                   0);
    } else {
        lv_obj_set_style_bg_color(tStart, P.go, 0);
        lv_label_set_text(sl, st.phase == Phase::DONE ? "START AGAIN" : "START");
        lv_obj_set_style_text_font(sl, st.phase == Phase::DONE ? &lv_font_montserrat_24 : &lv_font_montserrat_28, 0);
    }
    if (st.phase == Phase::DONE) lv_obj_remove_flag(tReview, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(tReview, LV_OBJ_FLAG_HIDDEN);

    // Tabs are locked during a run
    for (int i = 0; i < 3; i++) {
        if (active && i != PAGE_TIMER) lv_obj_add_state(tabBtns[i], LV_STATE_DISABLED);
        else lv_obj_remove_state(tabBtns[i], LV_STATE_DISABLED);
    }
    shownPhase = st.phase;
}

// ------------------------------------------------------------------ settings page

static lv_obj_t *section(lv_obj_t *parent, const char *title) {
    lv_obj_t *l = label(parent, title, &lv_font_montserrat_20, P.primary);
    lv_obj_set_style_pad_top(l, 10, 0);
    return l;
}

static lv_obj_t *stepper(lv_obj_t *parent, const char *title, float *value, float step, float lo, float hi,
                         std::function<String(float)> fmt) {
    lv_obj_t *r = row(parent, 44);
    lv_obj_t *t = label(r, title, &lv_font_montserrat_16, P.onBg);
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_flex_grow(t, 1);
    lv_obj_t *minus = button(r, LV_SYMBOL_MINUS, P.surfaceVar, P.onBg, &lv_font_montserrat_20, nullptr);
    lv_obj_set_size(minus, 44, 40);
    lv_obj_t *val = label(r, fmt(*value).c_str(), &lv_font_montserrat_16, P.onBg);
    lv_obj_set_width(val, 74);
    lv_obj_set_style_text_align(val, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *plus = button(r, LV_SYMBOL_PLUS, P.surfaceVar, P.onBg, &lv_font_montserrat_20, nullptr);
    lv_obj_set_size(plus, 44, 40);
    auto change = [=](float d) {
        float v = *value + d;
        v = roundf(v / step) * step;
        *value = constrain(v, lo, hi);
        lv_label_set_text(val, fmt(*value).c_str());
        settingsChanged();
    };
    on(minus, LV_EVENT_SHORT_CLICKED, [=](lv_event_t *) { change(-step); });
    on(plus, LV_EVENT_SHORT_CLICKED, [=](lv_event_t *) { change(step); });
    on(minus, LV_EVENT_LONG_PRESSED_REPEAT, [=](lv_event_t *) { change(-step); });
    on(plus, LV_EVENT_LONG_PRESSED_REPEAT, [=](lv_event_t *) { change(step); });
    return val;
}

// Integer settings edited through a float shadow.
struct IntShadow {
    int *target;
    float v;
};

static lv_obj_t *intStepper(lv_obj_t *parent, const char *title, int *value, int step, int lo, int hi,
                            std::function<String(int)> fmt) {
    IntShadow *sh = new IntShadow{value, (float)*value};
    lv_obj_t *val = stepper(parent, title, &sh->v, step, lo, hi, [sh, fmt](float v) {
        *sh->target = (int)lroundf(v);
        return fmt(*sh->target);
    });
    on(val, LV_EVENT_DELETE, [sh](lv_event_t *) { delete sh; });
    return val;
}

static lv_obj_t *switchRow(lv_obj_t *parent, const char *title, const char *subtitle, bool *value,
                           std::function<void()> after = nullptr) {
    lv_obj_t *r = row(parent);
    lv_obj_set_style_pad_ver(r, 4, 0);
    lv_obj_t *c = column(r);
    lv_obj_set_width(c, 0);
    lv_obj_set_flex_grow(c, 1);
    label(c, title, &lv_font_montserrat_16, P.onBg);
    if (subtitle) {
        lv_obj_t *s = label(c, subtitle, &lv_font_montserrat_12, P.onBgDim);
        lv_obj_set_width(s, LV_PCT(100));
        lv_label_set_long_mode(s, LV_LABEL_LONG_WRAP);
    }
    lv_obj_t *sw = lv_switch_create(r);
    lv_obj_set_size(sw, 56, 30);
    if (*value) lv_obj_add_state(sw, LV_STATE_CHECKED);
    on(sw, LV_EVENT_VALUE_CHANGED, [sw, value, after](lv_event_t *) {
        *value = lv_obj_has_state(sw, LV_STATE_CHECKED);
        settingsChanged();
        if (after) after();
    });
    return sw;
}

static String fmtSec(float v) { return Fmt::num(v) + " s"; }

struct Preset {
    const char *name;
    float thr;
    int gain;
    int echo;
};
// Starting points; fine-tune with the live meter at the range.
static const Preset PRESETS[] = {
    {"Rifle", -10, 0, 60},
    {"Pistol", -14, 6, 60},
    {"Dry fire", -32, 24, 40},
};

static void buildSettingsPage(lv_obj_t *pg) {
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(pg, 10, 0);
    lv_obj_set_style_pad_row(pg, 4, 0);
    lv_obj_set_scroll_dir(pg, LV_DIR_VER);

    // Start signal
    section(pg, "Start signal");
    lv_obj_t *dd = lv_dropdown_create(pg);
    lv_obj_set_width(dd, LV_PCT(100));
    lv_dropdown_set_options(dd, "Random delay\nFixed delay\nInstant\nListen only (no beep)");
    lv_dropdown_set_selected(dd, (uint32_t)S.startMode);
    on(dd, LV_EVENT_VALUE_CHANGED, [dd](lv_event_t *) {
        S.startMode = (StartMode)lv_dropdown_get_selected(dd);
        settingsChanged();
    });
    stepper(pg, "Random delay, min", &S.delayMinSec, 0.5f, 0.5f, 10, fmtSec);
    stepper(pg, "Random delay, max", &S.delayMaxSec, 0.5f, 0.5f, 15, fmtSec);
    stepper(pg, "Fixed delay", &S.fixedDelaySec, 0.5f, 0.5f, 30, fmtSec);

    // Par
    section(pg, "Par times");
    switchRow(pg, "Par beeps", "One or more beeps after the start", &S.parEnabled);
    textField(pg, "Par times in seconds (e.g. 3.5 or 2, 5, 8)", Fmt::joinNumbers(S.parTimesSec), true,
              &settingsSpacer, [](const char *txt) {
                  S.parTimesSec = Fmt::parseNumbers(String(txt));
                  settingsChanged();
              });

    // Detection
    section(pg, "Shot detection");
    label(pg, "Presets (starting points):", &lv_font_montserrat_14, P.onBgDim);
    lv_obj_t *pr = row(pg, 44);
    lv_obj_t *thrVal = nullptr;
    lv_obj_t *gainVal = nullptr;
    lv_obj_t *echoVal = nullptr;
    lv_obj_t *presetBtns[3];
    for (int i = 0; i < 3; i++) {
        presetBtns[i] = button(pr, PRESETS[i].name, P.surfaceVar, P.onBg, &lv_font_montserrat_16, nullptr);
        lv_obj_set_height(presetBtns[i], 40);
        lv_obj_set_flex_grow(presetBtns[i], 1);
    }

    label(pg, "Mic level (live). The line is the threshold.", &lv_font_montserrat_14, P.onBg);
    sMeter = meter(pg, &sMeterThr);
    lv_obj_t *lr = row(pg, 40);
    sLoudest = label(lr, "Loudest: --", &lv_font_montserrat_16, P.onBg);
    lv_obj_set_flex_grow(sLoudest, 1);
    lv_obj_t *reset = button(lr, "Reset", P.surfaceVar, P.onBg, &lv_font_montserrat_16, [] { Timer::resetPeak(); });
    lv_obj_set_height(reset, 36);

    thrVal = stepper(pg, "Sensitivity threshold (lower = more sensitive)", &S.thresholdDb, 1, -50, 0,
                     [](float v) { return Fmt::db(v) + " dB"; });
    gainVal = intStepper(pg, "Mic gain", &S.micGainDb, 3, 0, 30, [](int v) { return String(v) + " dB"; });
    echoVal = intStepper(pg, "Echo / recoil reject", &S.echoRejectMs, 10, 20, 400,
                         [](int v) { return String(v) + " ms"; });
    switchRow(pg, "Ignore quieter echoes",
              "Within 0.5 s of a shot, sounds 8 dB or more quieter than it are treated as echoes", &S.echoLevelFilter);

    for (int i = 0; i < 3; i++) {
        on(presetBtns[i], LV_EVENT_CLICKED, [i, thrVal, gainVal, echoVal](lv_event_t *) {
            S.thresholdDb = PRESETS[i].thr;
            S.micGainDb = PRESETS[i].gain;
            S.echoRejectMs = PRESETS[i].echo;
            lv_label_set_text(thrVal, (Fmt::db(S.thresholdDb) + " dB").c_str());
            lv_label_set_text(gainVal, (String(S.micGainDb) + " dB").c_str());
            lv_label_set_text(echoVal, (String(S.echoRejectMs) + " ms").c_str());
            settingsChanged();
            // keep the int shadows in sync by rebuilding the page next tick
            rebuildRequested = true;
            toast((String(PRESETS[i].name) + " preset set. Check it with a few shots.").c_str());
        });
    }

    // Stopping
    section(pg, "Stopping");
    intStepper(pg, "Auto-stop after quiet", &S.autoStopSec, 1, 0, 60,
               [](int v) { return v == 0 ? String("Off") : String(v) + " s"; });
    intStepper(pg, "Stop after shots", &S.maxShots, 1, 0, 100,
               [](int v) { return v == 0 ? String("Off") : String(v); });
    switchRow(pg, "Hold to stop", "STOP needs a long press during a string, so a bump can't end it", &S.longPressStop);

    // Beep
    section(pg, "Beep");
    intStepper(pg, "Pitch", &S.beepFreqHz, 100, 1000, 4000, [](int v) { return String(v) + " Hz"; });
    intStepper(pg, "Length", &S.beepDurationMs, 50, 100, 1000, [](int v) { return String(v) + " ms"; });
    intStepper(pg, "Volume", &S.beepVolume, 5, 10, 100, [](int v) { return String(v) + "%"; });
    lv_obj_t *tb = button(pg, "Test beep", P.surfaceVar, P.onBg, &lv_font_montserrat_16, [] { Timer::testBeep(); });
    lv_obj_set_size(tb, LV_PCT(100), 44);

    // Display
    section(pg, "Display");
    switchRow(pg, "Outdoor theme", "Light colors for bright sun", &S.outdoorTheme, [] { rebuildRequested = true; });
    intStepper(pg, "Brightness", &S.brightness, 10, 10, 100, [](int v) {
        Board::setBacklight(v);
        return String(v) + "%";
    });

    // Clock
    section(pg, "Clock");
    sClock = label(pg, "", &lv_font_montserrat_14, P.onBg);
    lv_obj_set_width(sClock, LV_PCT(100));
    lv_label_set_long_mode(sClock, LV_LABEL_LONG_WRAP);

    // About
    section(pg, "About");
    String about = "Stage Timer " STAGETIMER_VERSION "\nSD card: ";
    about += Storage::sdOk() ? "OK" : "not found (history is not saved)";
    about += "\nAudio codec: ";
    about += Audio::codecOk() ? "OK" : "not responding";
    lv_obj_t *ab = label(pg, about.c_str(), &lv_font_montserrat_14, P.onBgDim);
    lv_obj_set_width(ab, LV_PCT(100));
    lv_label_set_long_mode(ab, LV_LABEL_LONG_WRAP);

    settingsSpacer = plain(pg);
    lv_obj_set_size(settingsSpacer, LV_PCT(100), 0);
}

static void updateSettingsPage() {
    const TimerState &st = Timer::state();
    if (!sMeter) return;
    setMeter(sMeter, st.levelDb, S.thresholdDb);
    placeThreshold(sMeter, sMeterThr, S.thresholdDb);
    String l = "Loudest: " + (st.peakHoldDb > -89 ? Fmt::db(st.peakHoldDb) + " dB" : String("--"));
    l += "   Detections: " + String(st.testDetections);
    lv_label_set_text(sLoudest, l.c_str());

    static uint32_t lastClock = 0;
    if (millis() - lastClock > 1000) {
        lastClock = millis();
        String c;
        if (Board::rtcValid()) {
            c = "Clock: " + Fmt::date(Board::nowMs());
            c += "\nTo correct it, open the Wi-Fi export page on your phone.";
        } else {
            c = "Clock not set. Open the Wi-Fi export page (History) on your phone to set it, so strings get dates.";
        }
        lv_label_set_text(sClock, c.c_str());
    }
}

// ------------------------------------------------------------------ review

static ShotString editing;

static void closeReview() {
    hideKeyboard();
    if (reviewLayer) {
        lv_obj_delete(reviewLayer);
        reviewLayer = nullptr;
        reviewSpacer = nullptr;
    }
    shownHistoryCount = (size_t)-1;
}

static void buildReview();

static lv_obj_t *bigStat(lv_obj_t *parent, const char *name, const String &value) {
    lv_obj_t *c = plain(parent);
    lv_obj_set_size(c, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    label(c, name, &lv_font_montserrat_12, P.onBgDim);
    label(c, value.c_str(), &font_mono_26, P.onBg);
    lv_obj_set_flex_grow(c, 1);
    return c;
}

static lv_obj_t *smallStat(lv_obj_t *parent, const char *name, const String &value) {
    lv_obj_t *c = plain(parent);
    lv_obj_set_size(c, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    label(c, name, &lv_font_montserrat_12, P.onBgDim);
    label(c, value.c_str(), &lv_font_montserrat_20, P.onBg);
    lv_obj_set_flex_grow(c, 1);
    return c;
}

static void confirm(const char *title, const char *text, const char *okText, std::function<void()> ok) {
    lv_obj_t *mb = lv_msgbox_create(nullptr);
    lv_msgbox_add_title(mb, title);
    lv_msgbox_add_text(mb, text);
    lv_obj_t *b1 = lv_msgbox_add_footer_button(mb, okText);
    lv_obj_t *b2 = lv_msgbox_add_footer_button(mb, "Cancel");
    on(b1, LV_EVENT_CLICKED, [mb, ok](lv_event_t *) {
        lv_msgbox_close_async(mb);
        ok();
    });
    on(b2, LV_EVENT_CLICKED, [mb](lv_event_t *) { lv_msgbox_close_async(mb); });
}

static void rebuildReviewLater() {
    lv_async_call([](void *) { buildReview(); }, nullptr);
}

static void buildReview() {
    hideKeyboard();
    if (reviewLayer) lv_obj_delete(reviewLayer);
    reviewLayer = lv_obj_create(lv_screen_active());
    lv_obj_set_size(reviewLayer, 320, 480);
    lv_obj_set_pos(reviewLayer, 0, 0);
    lv_obj_set_style_radius(reviewLayer, 0, 0);
    lv_obj_set_style_border_width(reviewLayer, 0, 0);
    lv_obj_set_style_bg_color(reviewLayer, P.bg, 0);
    lv_obj_set_style_pad_all(reviewLayer, 0, 0);
    lv_obj_set_flex_flow(reviewLayer, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(reviewLayer, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *top = row(reviewLayer, 48);
    lv_obj_set_style_pad_hor(top, 6, 0);
    lv_obj_t *back = button(top, LV_SYMBOL_LEFT " Back", P.surfaceVar, P.onBg, &lv_font_montserrat_16, [] {
        lv_async_call([](void *) { closeReview(); }, nullptr);
    });
    lv_obj_set_height(back, 40);
    lv_obj_t *sp = plain(top);
    lv_obj_set_flex_grow(sp, 1);
    lv_obj_t *del = button(top, "Delete", P.surfaceVar, P.error, &lv_font_montserrat_16, [] {
        confirm("Delete this string?", "This can't be undone.", "Delete", [] {
            Storage::remove(editing.id);
            lv_async_call([](void *) { closeReview(); }, nullptr);
        });
    });
    lv_obj_set_height(del, 40);

    lv_obj_t *body = plain(reviewLayer);
    lv_obj_set_width(body, LV_PCT(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_hor(body, 12, 0);
    lv_obj_set_style_pad_bottom(body, 12, 0);
    lv_obj_set_style_pad_row(body, 6, 0);
    lv_obj_set_scroll_dir(body, LV_DIR_VER);

    const ShotString &s = editing;
    String meta = s.title();
    if (s.createdAt > 0) meta += " · " + s.dateText();
    meta += " · ";
    meta += startModeLabel(s.mode);
    lv_obj_t *m = label(body, meta.c_str(), &lv_font_montserrat_14, P.onBgDim);
    lv_obj_set_width(m, LV_PCT(100));
    lv_label_set_long_mode(m, LV_LABEL_LONG_WRAP);
    if (!s.beepSynced) {
        lv_obj_t *w = label(body, "Start beep wasn't detected by the mic for this string; times may be slightly off.",
                            &lv_font_montserrat_14, P.error);
        lv_obj_set_width(w, LV_PCT(100));
        lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
    }

    lv_obj_t *r1 = row(body);
    bigStat(r1, "TIME", Fmt::t(s.rawTime()));
    bigStat(r1, "SHOTS", String(s.shots.size()));
    bigStat(r1, "FIRST", Fmt::tOpt(s.hasFirst(), s.firstShot()));
    lv_obj_t *r2 = row(body);
    bool hs = s.splitCount() > 0;
    smallStat(r2, "Avg split", Fmt::tOpt(hs, s.avgSplit()));
    smallStat(r2, "Best split", Fmt::tOpt(hs, s.bestSplit()));
    smallStat(r2, "Worst split", Fmt::tOpt(hs, s.worstSplit()));
    lv_obj_t *r3 = row(body);
    smallStat(r3, "Final (w/ penalties)", Fmt::t(s.finalTime()));
    char hf[16];
    snprintf(hf, sizeof hf, "%.4f", s.hitFactor());
    smallStat(r3, "Hit factor", s.hasHitFactor() ? String(hf) : String("--"));

    for (float p : s.parTimesSec) {
        int inPar = 0;
        for (auto &sh : s.shots)
            if (sh.timeSec <= p) inPar++;
        double diff = s.rawTime() - p;
        String verdict = s.shots.empty() ? String("no shots") : diff <= 0 ? Fmt::t(-diff) + " under" : Fmt::t(diff) + " over";
        String line = "Par " + Fmt::t(p) + ": " + String(inPar) + " shots before the par beep · last shot " + verdict;
        lv_obj_t *pl = label(body, line.c_str(), &lv_font_montserrat_14, diff <= 0 ? P.go : P.error);
        lv_obj_set_width(pl, LV_PCT(100));
        lv_label_set_long_mode(pl, LV_LABEL_LONG_WRAP);
    }

    // Score fields
    textField(body, "Stage / drill name", s.stageName, false, &reviewSpacer,
              [](const char *t) { editing.stageName = String(t); });
    lv_obj_t *r4 = row(body);
    lv_obj_t *c1 = column(r4);
    lv_obj_set_width(c1, 0);
    lv_obj_set_flex_grow(c1, 1);
    textField(c1, "Points / hits", editing.hasPoints ? Fmt::num(editing.points) : String(""), true, &reviewSpacer,
              [](const char *t) {
                  String v(t);
                  v.trim();
                  v.replace(',', '.');
                  editing.hasPoints = v.length() > 0;
                  editing.points = v.toDouble();
              });
    lv_obj_t *c2 = column(r4);
    lv_obj_set_width(c2, 0);
    lv_obj_set_flex_grow(c2, 1);
    textField(c2, "Penalty sec", editing.penaltySec != 0 ? Fmt::num(editing.penaltySec) : String(""), true,
              &reviewSpacer, [](const char *t) {
                  String v(t);
                  v.replace(',', '.');
                  editing.penaltySec = v.toDouble();
              });
    textField(body, "Notes", s.notes, false, &reviewSpacer, [](const char *t) { editing.notes = String(t); });

    lv_obj_t *save = button(body, "Save", P.primary, P.onPrimary, &lv_font_montserrat_20, [] {
        Storage::save(editing);
        toast(Storage::sdOk() ? "Saved" : "Saved until power off (no SD card)");
        rebuildReviewLater();
    });
    lv_obj_set_size(save, LV_PCT(100), 48);

    // Shots
    lv_obj_t *hdr = row(body, 24);
    auto h = [&](const char *t, int w) {
        lv_obj_t *l = label(hdr, t, &lv_font_montserrat_12, P.onBgDim);
        lv_obj_set_width(l, w);
    };
    h("#", 30);
    h("Time", 84);
    h("Split", 84);
    h("Level", 60);
    for (size_t i = 0; i < s.shots.size(); i++) {
        lv_obj_t *r = row(body, 40);
        lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(r, 1, 0);
        lv_obj_set_style_border_color(r, P.surfaceVar, 0);
        lv_obj_set_width(label(r, String(i + 1).c_str(), &lv_font_montserrat_16, P.onBgDim), 30);
        lv_obj_set_width(label(r, Fmt::t(s.shots[i].timeSec).c_str(), &lv_font_montserrat_20, P.onBg), 84);
        String split = i == 0 ? String("--") : "+" + Fmt::t(s.shots[i].timeSec - s.shots[i - 1].timeSec);
        lv_obj_set_width(label(r, split.c_str(), &lv_font_montserrat_20, P.onBg), 84);
        lv_obj_set_width(label(r, (Fmt::db(s.shots[i].peakDb) + " dB").c_str(), &lv_font_montserrat_14, P.onBgDim), 60);
        lv_obj_t *x = button(r, LV_SYMBOL_CLOSE, P.surfaceVar, P.error, &lv_font_montserrat_16, nullptr);
        lv_obj_set_size(x, 36, 34);
        on(x, LV_EVENT_CLICKED, [i](lv_event_t *) {
            confirm("Remove this shot?", "Use this for a false pickup. Press Save to keep the change.", "Remove", [i] {
                if (i < editing.shots.size()) editing.shots.erase(editing.shots.begin() + i);
                rebuildReviewLater();
            });
        });
    }

    reviewSpacer = plain(body);
    lv_obj_set_size(reviewSpacer, LV_PCT(100), 0);
}

void openReview(const ShotString &s) {
    const ShotString *saved = Storage::get(s.id);
    editing = saved ? *saved : s;
    buildReview();
}

// ------------------------------------------------------------------ history page

static void updateWifiCard() {
    if (!hWifi) return;
    lv_obj_clean(hWifi);
    if (WebExport::running()) {
        lv_obj_remove_flag(hWifi, LV_OBJ_FLAG_HIDDEN);
        String t = "Wi-Fi export is on\nNetwork: " + WebExport::ssid() + "\nPassword: " + WebExport::password() +
                   "\nThen open " + WebExport::url() + " in your browser.";
        lv_obj_t *l = label(hWifi, t.c_str(), &lv_font_montserrat_16, P.onBg);
        lv_obj_set_width(l, LV_PCT(100));
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_t *b = button(hWifi, "Turn off Wi-Fi", P.surfaceVar, P.onBg, &lv_font_montserrat_16, [] {
            WebExport::stop();
            lv_async_call([](void *) { updateWifiCard(); }, nullptr);
        });
        lv_obj_set_size(b, LV_PCT(100), 40);
    } else {
        lv_obj_add_flag(hWifi, LV_OBJ_FLAG_HIDDEN);
    }
}

static void buildHistoryPage(lv_obj_t *pg) {
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(pg, 10, 0);
    lv_obj_set_style_pad_row(pg, 6, 0);
    lv_obj_remove_flag(pg, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *hdr = row(pg, 44);
    lv_obj_t *t = label(hdr, "History", &lv_font_montserrat_24, P.onBg);
    lv_obj_set_flex_grow(t, 1);
    lv_obj_t *wifi = button(hdr, LV_SYMBOL_WIFI " Export", P.primary, P.onPrimary, &lv_font_montserrat_16, [] {
        if (WebExport::running()) return;
        WebExport::start();
        updateWifiCard();
    });
    lv_obj_set_height(wifi, 40);
    lv_obj_t *csv = button(hdr, LV_SYMBOL_SD_CARD " CSV", P.surfaceVar, P.onBg, &lv_font_montserrat_16, [] {
        if (Storage::exportCsv()) toast("Saved /stagetimer/history.csv on the SD card.");
        else toast("No SD card found.");
    });
    lv_obj_set_height(csv, 40);

    hWifi = plain(pg);
    lv_obj_set_size(hWifi, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(hWifi, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(hWifi, 8, 0);
    lv_obj_set_style_pad_row(hWifi, 6, 0);
    lv_obj_set_style_bg_opa(hWifi, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(hWifi, P.surface, 0);
    lv_obj_set_style_radius(hWifi, 8, 0);
    updateWifiCard();

    hList = plain(pg);
    lv_obj_set_width(hList, LV_PCT(100));
    lv_obj_set_flex_grow(hList, 1);
    lv_obj_set_flex_flow(hList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(hList, 4, 0);
    lv_obj_set_scroll_dir(hList, LV_DIR_VER);
    shownHistoryCount = (size_t)-1;
}

static void refreshHistory() {
    if (!hList) return;
    const auto &list = Storage::strings();
    lv_obj_clean(hList);
    if (list.empty()) {
        lv_obj_t *l = label(hList,
                            Storage::sdOk() ? "No strings yet." : "No strings yet. Insert a microSD card to keep them.",
                            &lv_font_montserrat_16, P.onBgDim);
        lv_obj_set_width(l, LV_PCT(100));
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    }
    size_t shown = 0;
    for (const ShotString &s : list) {
        if (++shown > 100) break;  // keep the screen fast; the Wi-Fi page lists everything
        lv_obj_t *card = plain(hList);
        lv_obj_set_size(card, LV_PCT(100), 58);
        lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(card, P.surface, 0);
        lv_obj_set_style_radius(card, 8, 0);
        lv_obj_set_style_pad_hor(card, 10, 0);
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *name = label(card, s.title().c_str(), &lv_font_montserrat_20, P.onBg);
        lv_obj_set_width(name, 200);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_align(name, LV_ALIGN_TOP_LEFT, 0, 6);
        String sub = String(s.shots.size()) + " shots";
        if (s.createdAt > 0) sub += " · " + s.dateText();
        lv_obj_t *sl = label(card, sub.c_str(), &lv_font_montserrat_12, P.onBgDim);
        lv_obj_align(sl, LV_ALIGN_BOTTOM_LEFT, 0, -6);
        lv_obj_t *tm = label(card, (Fmt::t(s.rawTime()) + " s").c_str(), &lv_font_montserrat_20, P.primary);
        lv_obj_align(tm, LV_ALIGN_RIGHT_MID, 0, 0);
        String id = s.id;
        on(card, LV_EVENT_CLICKED, [id](lv_event_t *) {
            const ShotString *x = Storage::get(id);
            if (x) openReview(*x);
        });
    }
    shownHistoryCount = list.size();
}

// ------------------------------------------------------------------ tabs and frame

static void styleTab(int i, bool selected) {
    lv_obj_set_style_bg_color(tabBtns[i], selected ? P.primary : P.surface, 0);
    lv_obj_set_style_text_color(buttonLabel(tabBtns[i]), selected ? P.onPrimary : P.onBg, 0);
}

static void showPage(Page p) {
    hideKeyboard();
    if (page == PAGE_SETTINGS && p != PAGE_SETTINGS) {
        Storage::saveSettings(S);
        settingsDirty = false;
        Timer::stopMonitoring();
    }
    page = p;
    for (int i = 0; i < 3; i++) {
        if (i == p) lv_obj_remove_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        styleTab(i, i == p);
    }
    if (p == PAGE_SETTINGS) Timer::startMonitoring();
    if (p == PAGE_HISTORY) {
        refreshHistory();
        updateWifiCard();
    }
    shownVersion = 0xFFFFFFFF;
}

static void updateBattery() {
    static uint32_t last = 0;
    if (last && millis() - last < 5000) return;
    last = millis();
    Board::Battery b = Board::battery();
    String t;
    if (b.percent < 0) t = b.usb ? LV_SYMBOL_USB : "";
    else {
        const char *sym = b.percent > 80   ? LV_SYMBOL_BATTERY_FULL
                          : b.percent > 55 ? LV_SYMBOL_BATTERY_3
                          : b.percent > 30 ? LV_SYMBOL_BATTERY_2
                          : b.percent > 10 ? LV_SYMBOL_BATTERY_1
                                           : LV_SYMBOL_BATTERY_EMPTY;
        t = String(b.charging ? LV_SYMBOL_CHARGE : "") + sym + "\n" + String(b.percent) + "%";
    }
    lv_label_set_text(batteryLbl, t.c_str());
    lv_obj_set_style_text_color(batteryLbl, (b.percent >= 0 && b.percent <= 10) ? P.error : P.onBg, 0);
}

static void buildAll() {
    hideKeyboard();
    if (keyboard) {
        lv_obj_delete(keyboard);
        keyboard = nullptr;
    }
    if (toastObj) {
        lv_obj_delete(toastObj);
        toastObj = nullptr;
    }
    if (toastTimer) {
        lv_timer_delete(toastTimer);
        toastTimer = nullptr;
    }
    reviewLayer = nullptr;
    sMeter = nullptr;
    hList = hWifi = nullptr;

    makePalette(S.outdoorTheme);
    lv_theme_t *th = lv_theme_default_init(display, P.primary, P.secondary, !S.outdoorTheme, &lv_font_montserrat_16);
    lv_display_set_theme(display, th);

    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, P.bg, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *bar = plain(scr);
    lv_obj_set_size(bar, 320, 44);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bar, P.surface, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(bar, 3, 0);
    lv_obj_set_style_pad_column(bar, 3, 0);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    const char *names[3] = {"Timer", "History", "Settings"};
    for (int i = 0; i < 3; i++) {
        tabBtns[i] = button(bar, names[i], P.surface, P.onBg, &lv_font_montserrat_16, [i] {
            if (!Timer::state().isActive()) showPage((Page)i);
        });
        lv_obj_set_size(tabBtns[i], 84, 38);
        lv_obj_set_style_radius(tabBtns[i], 6, 0);
    }
    batteryLbl = label(bar, "", &lv_font_montserrat_12, P.onBg);
    lv_obj_set_flex_grow(batteryLbl, 1);
    lv_obj_set_style_text_align(batteryLbl, LV_TEXT_ALIGN_RIGHT, 0);

    for (int i = 0; i < 3; i++) {
        pages[i] = plain(scr);
        lv_obj_set_size(pages[i], 320, 436);
        lv_obj_set_pos(pages[i], 0, 44);
    }
    buildTimerPage(pages[PAGE_TIMER]);
    buildHistoryPage(pages[PAGE_HISTORY]);
    buildSettingsPage(pages[PAGE_SETTINGS]);

    Page p = page;
    page = PAGE_TIMER;  // avoid the leave-settings save path
    showPage(p);
    updateBattery();
}

// ------------------------------------------------------------------ public

void begin(lv_display_t *disp) {
    display = disp;
    S = Storage::loadSettings();
    Timer::updateSettings(S);
    Board::setBacklight(S.brightness);
    Timer::onStringFinished([](const ShotString &s) {
        Storage::save(s);
        shownHistoryCount = (size_t)-1;
    });
    buildAll();
}

void onBootButton() {
    if (reviewLayer || page != PAGE_TIMER) {
        if (Timer::state().isActive()) return;
        closeReview();
        showPage(PAGE_TIMER);
    }
    const TimerState &st = Timer::state();
    if (st.isActive()) Timer::stop();  // the physical button doesn't need a hold
    else startOrStop(false);
}

void tick() {
    if (rebuildRequested) {
        rebuildRequested = false;
        buildAll();
    }
    if (page == PAGE_TIMER && !reviewLayer) updateTimerPage();
    if (page == PAGE_SETTINGS) updateSettingsPage();
    if (page == PAGE_HISTORY && hList && shownHistoryCount != Storage::strings().size()) refreshHistory();
    if (settingsDirty && millis() - settingsChangedAt > 3000) {
        Storage::saveSettings(S);
        settingsDirty = false;
    }
    updateBattery();
}

}  // namespace UI
