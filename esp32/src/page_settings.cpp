// Settings: a short menu; each entry opens its own page so nothing is crowded.
#include "audio.h"
#include "board.h"
#include "storage.h"
#include "timer.h"
#include "ui.h"
#include "ui_pages.h"
#include "webexport.h"

namespace SettingsPage {
using namespace UI;

static lv_obj_t *menuSub[8];
static lv_obj_t *dMeter = nullptr, *dThr = nullptr, *dLoudest = nullptr, *clockLbl = nullptr;
static uint32_t shownSettings = 0;

static String fmtSec(float v) { return Fmt::num(v) + " s"; }

// ------------------------------------------------------------------ sub-pages

static void openMatch();
static void openStart();

static void openMatch() {
    lv_obj_t *b = openOverlay("Mode & match");
    TimerSettings &s = S();
    lv_obj_t *mb = button(b, (String("Mode: ") + appModeLabel(s.appMode) + "  " LV_SYMBOL_RIGHT).c_str(), P.surfaceVar,
                          P.onBg, &font_ui_16, [] { lv_async_call([](void *) { ModeMenu::open(); }, nullptr); });
    lv_obj_set_size(mb, LV_PCT(100), 48);

    section(b, "Match or session");
    wrapLabel(b, "Strings and series are grouped under this name in History and in the exports.", &font_ui_14,
              P.onBgDim);
    textField(b, "Match name", s.matchName, false, [](const char *t) {
        S().matchName = String(t);
        settingsChanged();
    });

    section(b, "USPSA");
    static const char *USPSA_DIVS[] = {"Open", "Limited", "Limited Optics", "Carry Optics", "Production", "Single Stack", "Revolver", "PCC"};
    int us = 0;
    for (int i = 0; i < 8; i++)
        if (s.uspsaDivision == USPSA_DIVS[i]) us = i;
    dropdownRow(b, "Division", "Open\nLimited\nLimited Optics\nCarry Optics\nProduction\nSingle Stack\nRevolver\nPCC", us,
                [](int i) {
                    S().uspsaDivision = USPSA_DIVS[i];
                    settingsChanged();
                });
    switchRow(b, "Major power factor", "Off = Minor. Major scores C 4 and D 2; Minor scores C 3 and D 1.", &s.uspsaMajor);

    section(b, "IPSC");
    static const char *IPSC_DIVS[] = {"Open", "Standard", "Production", "Production Optics", "Classic", "Revolver", "Optics", "PCC"};
    int ip = 0;
    for (int i = 0; i < 8; i++)
        if (s.ipscDivision == IPSC_DIVS[i]) ip = i;
    dropdownRow(b, "Division", "Open\nStandard\nProduction\nProduction Optics\nClassic\nRevolver\nOptics\nPCC", ip,
                [](int i) {
                    S().ipscDivision = IPSC_DIVS[i];
                    settingsChanged();
                });
    switchRow(b, "Major power factor", "Off = Minor.", &s.ipscMajor);

    section(b, "ISSF");
    dropdownRow(b, "Event", "Rapid fire pistol\n25m pistol, precision\n25m pistol, rapid (duel)\nStandard pistol",
                (int)s.issfEvent, [](int i) {
                    S().issfEvent = (IssfEvent)i;
                    settingsChanged();
                    requestRebuild();
                });
    intStepper(b, "Load time before each series", "The LOAD countdown before ATTENTION. Off skips it.", &s.issfLoadSec, 10,
               0, 120, [](int v) { return v == 0 ? String("Off") : String(v) + " s"; });

    section(b, "Shots fired counter");
    intStepper(b, "Goal", "The ring fills as you get closer.", &s.counterGoal, 10, 10, 2000,
               [](int v) { return String(v) + " shots"; });
    finishScrollPage(b);
}

static void openStart() {
    lv_obj_t *b = openOverlay("Start signal & par");
    TimerSettings &s = S();
    dropdownRow(b, "Start signal", "Random delay\nFixed delay\nInstant\nListen only (no beep)", (int)s.startMode, [](int i) {
        S().startMode = (StartMode)i;
        settingsChanged();
        lv_async_call([](void *) { openStart(); }, nullptr);  // show only the delays that apply
    });
    if (s.startMode == StartMode::RANDOM) {
        stepper(b, "Shortest delay", nullptr, &s.delayMinSec, 0.5f, 0.5f, 10, fmtSec);
        stepper(b, "Longest delay", nullptr, &s.delayMaxSec, 0.5f, 0.5f, 15, fmtSec);
    } else if (s.startMode == StartMode::FIXED) {
        stepper(b, "Delay", nullptr, &s.fixedDelaySec, 0.5f, 0.5f, 30, fmtSec);
    } else if (s.startMode == StartMode::LISTEN) {
        wrapLabel(b, "No beep: the clock starts when you press START. Use this to time someone else's start signal.",
                  &font_ui_14, P.onBgDim);
    }

    section(b, "Par times");
    switchRow(b, "Par beeps", "Beeps at set times after the start.", &s.parEnabled);
    wrapLabel(b, "Times in seconds, separated by commas. For example 3.5 or 2, 5, 8.", &font_ui_14, P.onBgDim);
    textField(b, "Par times", Fmt::joinNumbers(s.parTimesSec), true, [](const char *txt) {
        S().parTimesSec = Fmt::parseNumbers(String(txt));
        settingsChanged();
    });
    finishScrollPage(b);
}

struct Preset {
    const char *name;
    const char *hint;
    float thr;
    int gain;
    int echo;
};
// Starting points; fine-tune with the live meter at the range.
static const Preset PRESETS[] = {
    {"Rifle", "Outdoors, centerfire", -10, 0, 60},
    {"Pistol", "Outdoors, centerfire", -14, 6, 60},
    {"Dry fire", "Hammer clicks, airsoft", -32, 24, 40},
};

static void openDetection();

// A slider with its value on the right. Works on an int; the float thresholds go through a shadow int.
static lv_obj_t *sliderRow(lv_obj_t *parent, const char *title, const char *hint, int value, int lo, int hi, int step,
                           std::function<String(int)> fmt, std::function<void(int)> set) {
    lv_obj_t *box = column(parent);
    lv_obj_set_style_pad_row(box, 4, 0);
    lv_obj_t *r = row(box);
    lv_obj_t *t = label(r, title, &font_ui_16, P.onBg);
    lv_obj_set_flex_grow(t, 1);
    lv_obj_t *val = label(r, fmt(value).c_str(), &font_ui_20, P.primary);
    if (hint) wrapLabel(box, hint, &font_ui_14, P.onBgDim);
    lv_obj_t *sl = lv_slider_create(box);
    lv_obj_set_width(sl, LV_PCT(94));
    lv_obj_set_style_margin_left(sl, 8, 0);
    lv_obj_set_height(sl, 12);
    lv_obj_set_style_pad_ver(sl, 14, 0);
    lv_obj_set_ext_click_area(sl, 14);
    lv_slider_set_range(sl, lo / step, hi / step);
    lv_slider_set_value(sl, value / step, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(sl, P.primary, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sl, P.primary, LV_PART_KNOB);
    lv_obj_set_style_anim_duration(sl, 0, 0);
    on(sl, LV_EVENT_VALUE_CHANGED, [sl, val, step, fmt, set](lv_event_t *) {
        int v = lv_slider_get_value(sl) * step;
        lv_label_set_text(val, fmt(v).c_str());
        set(v);
        settingsChanged();
    });
    divider(parent);
    return sl;
}

static int micTab = 0;
static Timer::MicProfile micBefore = Timer::MicProfile::LIVE;
static const char *TAB_NAMES[] = {"Live", "Dry", "Count", "Voice"};

static String dbText(int v) { return String(v) + " dB"; }
static String gainText(int v) { return "+" + String(v) + " dB"; }

static void openDetection() {
    if (!overlayOpen()) micBefore = Timer::micProfile();  // opened from the menu, not a tab switch
    lv_obj_t *b = openOverlay("Mic profiles", [] {
        Timer::stopMonitoring();
        Timer::setMicProfile(micBefore);
        dMeter = nullptr;
    });
    Timer::setMicProfile((Timer::MicProfile)micTab);
    Timer::startMonitoring();
    TimerSettings &s = S();

    lv_obj_t *tabs = row(b, 44);
    lv_obj_set_width(tabs, LV_PCT(100));
    lv_obj_set_style_pad_column(tabs, 4, 0);
    for (int i = 0; i < 4; i++) {
        lv_obj_t *x = button(tabs, TAB_NAMES[i], i == micTab ? P.primary : P.surface, i == micTab ? P.onPrimary : P.onBg,
                             &font_ui_16, [i] {
                                 if (i == micTab) return;
                                 micTab = i;
                                 lv_async_call([](void *) { openDetection(); }, nullptr);
                             });
        lv_obj_set_height(x, 42);
        lv_obj_set_flex_grow(x, 1);
    }
    static const char *USES[] = {
        "Used by the shot timer, USPSA, IPSC, ISSF and live-fire drills.",
        "Used by dry-fire drills: hammer and striker clicks, airsoft.",
        "Used by Shots counted.",
        "Used while recording a Fix later voice note. Speak and watch the meter: aim for the middle.",
    };
    wrapLabel(b, USES[micTab], &font_ui_14, P.onBgDim);

    lv_obj_t *c = card(b);
    label(c, "Live mic level", &font_ui_16, P.onBg);
    dMeter = meter(c, &dThr);
    if (micTab != 3) {
        lv_obj_t *r = row(c, 40);
        dLoudest = label(r, "", &font_ui_14, P.onBg);
        lv_obj_set_flex_grow(dLoudest, 1);
        lv_obj_t *reset = button(r, "Reset", P.surfaceVar, P.onBg, &font_ui_14, [] { Timer::resetPeak(); });
        lv_obj_set_size(reset, 70, 36);
        wrapLabel(c, "The line is the threshold. The bar turns red above it. Detections counts what would register as a shot.",
                  &font_ui_14, P.onBgDim);
    } else {
        dLoudest = label(c, "", &font_ui_14, P.onBg);
        lv_obj_add_flag(dThr, LV_OBJ_FLAG_HIDDEN);
    }

    if (micTab == 0) {
        section(b, "Presets");
        lv_obj_t *pr = row(b, 64);
        for (int i = 0; i < 2; i++) {
            lv_obj_t *pb = lv_button_create(pr);
            lv_obj_set_style_bg_color(pb, P.surfaceVar, 0);
            lv_obj_set_style_shadow_width(pb, 0, 0);
            lv_obj_set_height(pb, 60);
            lv_obj_set_flex_grow(pb, 1);
            lv_obj_set_flex_flow(pb, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_flex_align(pb, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_all(pb, 2, 0);
            label(pb, PRESETS[i].name, &font_ui_16, P.onBg);
            lv_obj_t *h = label(pb, PRESETS[i].hint, &font_ui_12, P.onBgDim);
            lv_obj_set_width(h, LV_PCT(100));
            lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0);
            lv_label_set_long_mode(h, LV_LABEL_LONG_WRAP);
            on(pb, LV_EVENT_CLICKED, [i](lv_event_t *) {
                S().thresholdDb = PRESETS[i].thr;
                S().micGainDb = PRESETS[i].gain;
                S().echoRejectMs = PRESETS[i].echo;
                settingsChanged();
                toast((String(PRESETS[i].name) + " preset set. Check it with a few shots.").c_str());
                lv_async_call([](void *) { openDetection(); }, nullptr);
            });
        }
    }

    section(b, "Fine tuning");
    float *thr = micTab == 0 ? &s.thresholdDb : micTab == 1 ? &s.dryThresholdDb : &s.counterThresholdDb;
    int *gain = micTab == 0 ? &s.micGainDb : micTab == 1 ? &s.dryGainDb : micTab == 2 ? &s.counterGainDb : &s.voiceGainDb;
    if (micTab != 3)
        sliderRow(b, "Sensitivity", "Lower is more sensitive. Set it below your shots and above other noise.",
                  (int)lroundf(*thr), -50, 0, 1, dbText, [thr](int v) { *thr = v; });
    sliderRow(b, "Mic gain", micTab == 3 ? "Raise it if your voice barely moves the meter." : "Lower it if the meter sits at the top; raise it for quiet guns.",
              *gain, 0, 30, 3, gainText, [gain](int v) { *gain = v; });
    if (micTab == 2) {
        lv_obj_t *cp = button(b, "Copy from Live fire", P.surfaceVar, P.onBg, &font_ui_16, [] {
            S().counterThresholdDb = S().thresholdDb;
            S().counterGainDb = S().micGainDb;
            settingsChanged();
            lv_async_call([](void *) { openDetection(); }, nullptr);
        });
        lv_obj_set_size(cp, LV_PCT(100), 44);
    }
    if (micTab != 3) {
        section(b, "Every profile");
        intStepper(b, "Echo / recoil reject", "Ignore new sounds this long after a shot. Lower it if fast follow-ups are missed.",
                   &s.echoRejectMs, 10, 20, 400, [](int v) { return String(v) + " ms"; });
        switchRow(b, "Ignore quieter echoes", "Within 0.5 s of a shot, ignore sounds 8 dB or more quieter than it.",
                  &s.echoLevelFilter);
    }
    finishScrollPage(b);
}

static void openStopping() {
    lv_obj_t *b = openOverlay("Stopping");
    TimerSettings &s = S();
    switchRow(b, "Hold to stop", "STOP needs a long press during a string, so a bump can't end it. BOOT always stops.",
              &s.longPressStop);
    intStepper(b, "Auto-stop after quiet", "End the string this long after the last shot.", &s.autoStopSec, 1, 0, 60,
               [](int v) { return v == 0 ? String("Off") : String(v) + " s"; });
    intStepper(b, "Stop after shots", "End the string after this many shots.", &s.maxShots, 1, 0, 100,
               [](int v) { return v == 0 ? String("Off") : String(v); });
    finishScrollPage(b);
}

static void openBeep() {
    lv_obj_t *b = openOverlay("Beep & sound");
    TimerSettings &s = S();
    lv_obj_t *tb = button(b, LV_SYMBOL_VOLUME_MAX "  Test beep", P.primary, P.onPrimary, &font_ui_20,
                          [] { Timer::testBeep(); });
    lv_obj_set_size(tb, LV_PCT(100), 52);
    intStepper(b, "Beep volume", "Start and par beeps. Set apart from other sounds, so the beep stays the same.",
               &s.beepVolume, 5, 10, 100, [](int v) { return String(v) + "%"; });
    intStepper(b, "Pitch", "Higher pitches cut through ear protection better.", &s.beepFreqHz, 100, 1000, 4000,
               [](int v) { return String(v) + " Hz"; });
    intStepper(b, "Length", "Par beeps are capped at 250 ms.", &s.beepDurationMs, 50, 100, 1000,
               [](int v) { return String(v) + " ms"; });
    section(b, "Other sounds");
    intStepper(b, "Voice note volume", "Playback of Fix later voice notes.", &s.voiceVolume, 5, 0, 100,
               [](int v) { return String(v) + "%"; });
    finishScrollPage(b);
}

static void openDisplay() {
    lv_obj_t *b = openOverlay("Display");
    TimerSettings &s = S();
    switchRow(b, "Outdoor theme", "Light colors that read well in bright sun.", &s.outdoorTheme, [] { requestRebuild(); });
    switchRow(b, "Intro animation", "Plays at power-on. Tap or press BOOT to skip.", &s.introAnim);
    intStepper(b, "Brightness", nullptr, &s.brightness, 10, 10, 100, [](int v) {
        Board::setBacklight(v);
        return String(v) + "%";
    });
    finishScrollPage(b);
}

static void openAbout() {
    lv_obj_t *b = openOverlay("Clock & about", [] { clockLbl = nullptr; });
    section(b, "Clock");
    clockLbl = wrapLabel(b, "", &font_ui_16, P.onBg);
    wrapLabel(b, "To set the clock, turn on the phone link (Settings) and open its page on your phone.",
              &font_ui_14, P.onBgDim);
    section(b, "Storage");
    String st = Storage::sdOk() ? "SD card OK. " + String(Storage::strings().size()) + " strings saved." : String("No SD card. History is kept until power off.");
    wrapLabel(b, st.c_str(), &font_ui_16, P.onBg);
    section(b, "About");
    String about = "Stage Timer " STAGETIMER_VERSION "\nAudio codec: ";
    about += Audio::codecOk() ? "OK" : "not responding";
    wrapLabel(b, about.c_str(), &font_ui_16, P.onBg);
    finishScrollPage(b);
}

// ------------------------------------------------------------------ menu

struct Entry {
    const char *icon;
    const char *title;
    void (*open)();
};
static const Entry ENTRIES[] = {
    {LV_SYMBOL_LIST, "Mode & match", openMatch},
    {LV_SYMBOL_BELL, "Start signal & par", openStart},
    {LV_SYMBOL_AUDIO, "Mic profiles", openDetection},
    {LV_SYMBOL_STOP, "Stopping", openStopping},
    {LV_SYMBOL_VOLUME_MAX, "Beep & sound", openBeep},
    {LV_SYMBOL_IMAGE, "Display", openDisplay},
    {LV_SYMBOL_WIFI, "Phone link", PhoneLink::open},
    {LV_SYMBOL_SETTINGS, "Clock & about", openAbout},
};
static constexpr int N_ENTRIES = sizeof(ENTRIES) / sizeof(ENTRIES[0]);

static String subtitle(int i) {
    const TimerSettings &s = S();
    switch (i) {
        case 0: return String(appModeLabel(s.appMode)) + (s.matchName.length() ? " · " + s.matchName : String(""));
        case 1: {
            String t = startModeLabel(s.startMode);
            if (s.startMode == StartMode::RANDOM) t = "Random " + Fmt::num(s.delayMinSec) + "-" + Fmt::num(s.delayMaxSec) + " s";
            if (s.startMode == StartMode::FIXED) t = "Fixed " + Fmt::num(s.fixedDelaySec) + " s";
            if (s.parEnabled && !s.parTimesSec.empty()) t += " · Par " + Fmt::joinNumbers(s.parTimesSec);
            return t;
        }
        case 2: return "Live " + Fmt::db(s.thresholdDb) + " · Dry " + Fmt::db(s.dryThresholdDb) + " · Voice +" + String(s.voiceGainDb) + " dB";
        case 3: {
            String t = s.longPressStop ? "Hold to stop" : "Tap to stop";
            if (s.autoStopSec) t += " · auto " + String(s.autoStopSec) + " s";
            if (s.maxShots) t += " · after " + String(s.maxShots) + " shots";
            return t;
        }
        case 4: return "Beep " + String(s.beepVolume) + "% · Voice " + String(s.voiceVolume) + "% · " + String(s.beepFreqHz) + " Hz";
        case 5: return String(s.outdoorTheme ? "Outdoor theme" : "Dark theme") + " · " + String(s.brightness) + "%";
        case 6: return WebExport::running() ? "On · " + WebExport::ssid() : String("Settings, lessons and videos on your phone");
        default: return Board::rtcValid() ? Fmt::date(Board::nowMs()) : String("Clock not set");
    }
}

void build(lv_obj_t *pg) {
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(pg, 10, 0);
    lv_obj_set_style_pad_row(pg, 8, 0);
    lv_obj_add_flag(pg, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(pg, LV_DIR_VER);
    for (int i = 0; i < N_ENTRIES; i++) {
        lv_obj_t *c = plain(pg);
        lv_obj_set_size(c, LV_PCT(100), 64);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(c, P.surface, 0);
        lv_obj_set_style_radius(c, 10, 0);
        lv_obj_set_style_pad_hor(c, 12, 0);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *ic = label(c, ENTRIES[i].icon, &font_ui_20, P.primary);
        lv_obj_align(ic, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_t *t = label(c, ENTRIES[i].title, &font_ui_16, P.onBg);
        lv_obj_align(t, LV_ALIGN_TOP_LEFT, 34, 10);
        menuSub[i] = label(c, "", &font_ui_14, P.onBgDim);
        lv_obj_set_size(menuSub[i], 230, lv_font_get_line_height(&font_ui_14));  // one line, ends in "..."
        lv_label_set_long_mode(menuSub[i], LV_LABEL_LONG_DOT);
        lv_obj_align(menuSub[i], LV_ALIGN_BOTTOM_LEFT, 34, -10);
        lv_obj_t *ar = label(c, LV_SYMBOL_RIGHT, &font_ui_16, P.onBgDim);
        lv_obj_align(ar, LV_ALIGN_RIGHT_MID, 0, 0);
        void (*fn)() = ENTRIES[i].open;
        on(c, LV_EVENT_CLICKED, [fn](lv_event_t *) { fn(); });
    }
    shownSettings = 0;
    dMeter = nullptr;
    clockLbl = nullptr;
}

void update() {
    static bool shownLink = false;
    if (shownSettings != settingsVersion() || shownLink != WebExport::running()) {
        shownSettings = settingsVersion();
        shownLink = WebExport::running();
        for (int i = 0; i < N_ENTRIES; i++) lv_label_set_text(menuSub[i], subtitle(i).c_str());
    }
    const TimerState &st = Timer::state();
    if (dMeter) {
        setMeter(dMeter, dThr, st.levelDb, micTab == 3 ? 0 : Timer::activeThresholdDb());
        String l = "Loudest " + (st.peakHoldDb > -89 ? Fmt::db(st.peakHoldDb) + " dB" : String("--")) +
                   "   Detections " + String(st.testDetections);
        lv_label_set_text(dLoudest, l.c_str());
    }
    static uint32_t lastClock = 0;
    if (clockLbl && millis() - lastClock > 1000) {
        lastClock = millis();
        lv_label_set_text(clockLbl, Board::rtcValid() ? Fmt::date(Board::nowMs()).c_str() : "Not set");
    }
}

}  // namespace SettingsPage
