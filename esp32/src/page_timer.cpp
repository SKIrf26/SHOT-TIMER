// Shot timer screen. Also used for USPSA and IPSC stages (scoring happens in Review after the string).
#include "drills.h"
#include "storage.h"
#include "timer.h"
#include "ui_pages.h"
#include "webexport.h"

namespace TimerPage {
using namespace UI;

static lv_obj_t *tSummary, *tBig, *tShots, *tFirst, *tSplit, *tInfo, *tMeter, *tMeterThr, *tList, *tStart, *tReview;
static uint32_t shownVersion, shownShotsVersion, shownSettings;

bool busy() { return Timer::state().isActive(); }

static String summary() {
    const TimerSettings &s = S();
    String out;
    if (s.appMode == AppMode::DRILLS) {
        const Drill *d = DrillsPage::current();
        if (!d) return "";
        out = String(d->distance) + " · " + (d->rounds ? String(d->rounds) + (d->rounds == 1 ? " round" : " rounds") : String("dry fire"));
        out += d->par > 0 ? " · par " + Fmt::t(d->par) + " s" : String(" · no par");
        return out;
    }
    if (s.appMode == AppMode::USPSA || s.appMode == AppMode::IPSC) {
        bool u = s.appMode == AppMode::USPSA;
        out = String(u ? "USPSA" : "IPSC") + " · " + (u ? s.uspsaDivision : s.ipscDivision) + " · " +
              ((u ? s.uspsaMajor : s.ipscMajor) ? "Major" : "Minor");
        if (s.matchName.length()) out += " · " + s.matchName;
        out += "\n";
    }
    return out + s.summary();
}

static void startOrStop(bool fromHold) {
    const TimerState &st = Timer::state();
    if (st.isActive()) {
        if (st.phase == Phase::RUNNING && S().longPressStop && !fromHold) {
            toast("Hold STOP to end the string.");
            return;
        }
        Timer::stop();
    } else {
        if (WebExport::running()) {
            toast("Turn off the phone link first (Settings or History).");
            return;
        }
        hideKeyboard();
        if (S().appMode == AppMode::DRILLS) DrillsPage::applyOverrides();
        Timer::start();
    }
}

void onBoot() {
    if (Timer::state().isActive()) Timer::stop();  // the physical button doesn't need a hold
    else startOrStop(false);
}

void build(lv_obj_t *pg) {
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(pg, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(pg, 8, 0);
    lv_obj_set_style_pad_row(pg, 4, 0);

    tSummary = label(pg, "", &font_ui_14, P.onBgDim);
    lv_obj_set_width(tSummary, LV_PCT(100));
    lv_obj_set_style_text_align(tSummary, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(tSummary, LV_LABEL_LONG_WRAP);

    tBig = label(pg, "0.00", &font_mono_96, P.onBg);
    lv_obj_set_height(tBig, 100);
    lv_obj_set_style_text_align(tBig, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(tBig, LV_PCT(100));

    lv_obj_t *stats = row(pg);
    lv_obj_set_flex_align(stats, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    auto stat = [&](const char *name, lv_obj_t **val) {
        lv_obj_t *c = plain(stats);
        lv_obj_set_size(c, 96, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        label(c, name, &font_ui_12, P.onBgDim);
        *val = label(c, "--", &font_mono_26, P.onBg);
    };
    stat("SHOTS", &tShots);
    stat("FIRST", &tFirst);
    stat("SPLIT", &tSplit);

    tInfo = label(pg, "", &font_ui_14, P.onBgDim);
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
    tStart = button(bottom, "START", P.go, lv_color_white(), &font_ui_28, nullptr);
    lv_obj_set_height(tStart, 72);
    lv_obj_set_flex_grow(tStart, 1);
    on(tStart, LV_EVENT_SHORT_CLICKED, [](lv_event_t *) { startOrStop(false); });
    on(tStart, LV_EVENT_LONG_PRESSED, [](lv_event_t *) {
        if (Timer::state().phase == Phase::RUNNING) startOrStop(true);
    });
    bool practical = S().appMode == AppMode::USPSA || S().appMode == AppMode::IPSC;
    // After a string: review it, or save it as a session in the logbook (score, kit, note).
    tReview = plain(bottom);
    lv_obj_set_size(tReview, 112, 72);
    lv_obj_set_flex_flow(tReview, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(tReview, 4, 0);
    lv_obj_t *rv = button(tReview, practical ? "Score" : "Review", P.surfaceVar, P.onBg, &font_ui_16,
                          [] { Review::open(Timer::lastString()); });
    lv_obj_set_size(rv, LV_PCT(100), 34);
    lv_obj_t *sv = button(tReview, "Save session", P.primary, P.onPrimary, &font_ui_14, [] {
        if (!Storage::strings().empty()) KitUI::saveSession(Storage::strings().front());
    });
    lv_obj_set_size(sv, LV_PCT(100), 34);
    lv_obj_add_flag(tReview, LV_OBJ_FLAG_HIDDEN);

    shownVersion = shownShotsVersion = shownSettings = 0xFFFFFFFF;
}

static void addShotRow(lv_obj_t *list, const std::vector<Shot> &shots, size_t i) {
    lv_obj_t *r = row(list, 34);
    lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_color(r, P.divider, 0);
    lv_obj_t *n = label(r, ("#" + String(i + 1)).c_str(), &font_ui_16, P.onBgDim);
    lv_obj_set_width(n, 48);
    lv_obj_t *t = label(r, Fmt::t(shots[i].timeSec).c_str(), &font_mono_26, P.onBg);
    lv_obj_set_width(t, 120);
    String sp = i == 0 ? String("first") : "+" + Fmt::t(shots[i].timeSec - shots[i - 1].timeSec);
    lv_obj_t *s = label(r, sp.c_str(), i == 0 ? &font_ui_16 : &font_mono_26, P.onBgDim);
    lv_obj_set_flex_grow(s, 1);
    lv_obj_set_style_text_align(s, LV_TEXT_ALIGN_RIGHT, 0);
}

void update() {
    const TimerState &st = Timer::state();
    if (settingsVersion() != shownSettings) {
        shownSettings = settingsVersion();
        lv_label_set_text(tSummary, summary().c_str());
        shownVersion = 0xFFFFFFFF;
    }
    if (st.version == shownVersion) return;
    shownVersion = st.version;

    double lastShot = st.shots.empty() ? -1 : st.shots.back().timeSec;
    if (st.phase == Phase::WAITING) {
        lv_obj_set_style_text_font(tBig, &font_ui_48, 0);
        lv_obj_set_style_text_color(tBig, P.secondary, 0);
        lv_obj_set_style_pad_top(tBig, 24, 0);
        lv_label_set_text(tBig, "STANDBY");
    } else {
        double v = st.phase == Phase::RUNNING ? (lastShot >= 0 ? lastShot : st.elapsedSec) : (lastShot >= 0 ? lastShot : 0);
        bool big = v < 100;
        lv_obj_set_style_text_font(tBig, big ? &font_mono_96 : &font_ui_48, 0);
        lv_obj_set_style_pad_top(tBig, big ? 0 : 24, 0);
        lv_obj_set_style_text_color(tBig, (st.phase == Phase::RUNNING && lastShot < 0) ? P.onBgDim : P.onBg, 0);
        lv_label_set_text(tBig, Fmt::t(v).c_str());
    }

    size_t n = st.shots.size();
    lv_label_set_text(tShots, String(n).c_str());
    lv_label_set_text(tFirst, n ? Fmt::t(st.shots.front().timeSec).c_str() : "--");
    lv_label_set_text(tSplit, n >= 2 ? Fmt::t(st.shots[n - 1].timeSec - st.shots[n - 2].timeSec).c_str() : "--");

    const TimerSettings &rs = Timer::settings();
    String info;
    lv_color_t infoColor = P.onBgDim;
    if (st.phase == Phase::RUNNING) {
        info = "Clock " + Fmt::t(st.elapsedSec);
        if (rs.parEnabled && !rs.parTimesSec.empty() && rs.startMode != StartMode::LISTEN)
            info += "  ·  Par beeps " + String(st.parsPlayed) + "/" + String(rs.parTimesSec.size());
    } else if (st.phase == Phase::DONE && S().appMode == AppMode::DRILLS && DrillsPage::current()) {
        info = DrillsPage::verdict(*DrillsPage::current(), Timer::lastString());
        infoColor = info.startsWith("PASS") ? P.go : (info.startsWith("Done") ? P.onBg : P.error);
        lv_obj_set_style_text_font(tInfo, &font_ui_20, 0);
    } else if (st.phase == Phase::DONE && !st.beepSynced && Timer::lastString().mode != StartMode::LISTEN) {
        info = "The mic didn't clearly hear the start beep. Times may be off by a few hundredths.";
        infoColor = P.error;
    } else if (st.error.length()) {
        info = st.error;
        infoColor = P.error;
    } else if (WebExport::running()) {
        info = "Phone link is on";
    }
    if (st.phase != Phase::DONE) lv_obj_set_style_text_font(tInfo, &font_ui_14, 0);
    lv_label_set_text(tInfo, info.c_str());
    lv_obj_set_style_text_color(tInfo, infoColor, 0);

    setMeter(tMeter, tMeterThr, st.isActive() ? st.levelDb : -90, Timer::activeThresholdDb());

    if (st.shotsVersion != shownShotsVersion) {
        lv_obj_clean(tList);
        for (size_t i = n; i-- > 0;) addShotRow(tList, st.shots, i);
        if (n == 0 && !st.isActive() && S().appMode != AppMode::DRILLS) {
            lv_obj_t *h = wrapLabel(tList, "Press START or the BOOT button to begin.",
                                    &font_ui_14, P.onBgDim);
            lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_pad_top(h, 24, 0);
        }
        shownShotsVersion = st.shotsVersion;
    }

    lv_obj_t *sl = buttonLabel(tStart);
    bool hold = st.phase == Phase::RUNNING && S().longPressStop;
    if (st.isActive()) {
        lv_obj_set_style_bg_color(tStart, P.stop, 0);
        lv_label_set_text(sl, hold ? "HOLD TO STOP" : "STOP");
        lv_obj_set_style_text_font(sl, hold ? &font_ui_24 : &font_ui_28, 0);
    } else {
        lv_obj_set_style_bg_color(tStart, P.go, 0);
        lv_label_set_text(sl, st.phase == Phase::DONE ? "START AGAIN" : "START");
        lv_obj_set_style_text_font(sl, st.phase == Phase::DONE ? &font_ui_24 : &font_ui_28, 0);
    }
    if (st.phase == Phase::DONE) lv_obj_remove_flag(tReview, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(tReview, LV_OBJ_FLAG_HIDDEN);
}

}  // namespace TimerPage
