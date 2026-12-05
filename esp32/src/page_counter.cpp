// Shots fired counter: a goal ring that fills, a pulse on every shot, pace, a 5-minute activity chart,
// and a lifetime round count kept in flash.
#include "audio.h"
#include "storage.h"
#include "timer.h"
#include "ui_pages.h"

namespace CounterPage {
using namespace UI;

static constexpr int BUCKET_SEC = 10;
static constexpr int BUCKETS = 30;  // 5 minutes

// Session state survives leaving the page; Reset clears it.
static uint32_t count = 0;
static int64_t firstSample = -1, lastSample = -1, prevSample = -1;
static std::vector<int64_t> recent;  // samples of shots in the last 60 s
static uint16_t buckets[BUCKETS];
static int64_t bucketBase = 0;  // sample where the newest bucket starts
static uint32_t lifetime = 0, lifetimeSaved = 0;
static bool goalCelebrated = false;
static bool listening = false;

static lv_obj_t *arc, *pulse, *countLbl, *goalLbl, *paceLbl, *timeLbl, *splitLbl, *chart, *lifeLbl;
static lv_chart_series_t *ser;
static uint32_t shownCount = 0xFFFFFFFF;

static void saveLifetime() {
    if (lifetime != lifetimeSaved) {
        Storage::setLifetimeShots(lifetime);
        lifetimeSaved = lifetime;
    }
}

static void rollBuckets(int64_t now) {
    const int64_t len = (int64_t)BUCKET_SEC * Audio::SAMPLE_RATE;
    if (bucketBase == 0) bucketBase = now;
    while (now - bucketBase >= len) {
        memmove(buckets, buckets + 1, sizeof(uint16_t) * (BUCKETS - 1));
        buckets[BUCKETS - 1] = 0;
        bucketBase += len;
        if (now - bucketBase > len * BUCKETS) bucketBase = now;  // long idle: jump ahead
    }
}

static void animPulse() {
    if (!pulse) return;
    lv_anim_delete(pulse, nullptr);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, pulse);
    lv_anim_set_values(&a, 0, 255);
    lv_anim_set_duration(&a, 550);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, [](void *o, int32_t v) {
        lv_obj_t *p = (lv_obj_t *)o;
        int size = 150 + v * 130 / 255;
        lv_obj_set_size(p, size, size);
        lv_obj_center(p);
        lv_obj_set_style_border_opa(p, 255 - v, 0);
    });
    lv_anim_start(&a);
}

static void onShot(int64_t sample) {
    count++;
    lifetime++;
    if (firstSample < 0) firstSample = sample;
    prevSample = lastSample;
    lastSample = sample;
    recent.push_back(sample);
    rollBuckets(sample);
    if (buckets[BUCKETS - 1] < 65535) buckets[BUCKETS - 1]++;
    if (lifetime - lifetimeSaved >= 10) saveLifetime();
    animPulse();
    if (!goalCelebrated && S().counterGoal > 0 && count >= (uint32_t)S().counterGoal) {
        goalCelebrated = true;
        int64_t now = Audio::currentSample();
        Audio::scheduleBeep(now + Audio::SAMPLE_RATE / 5, -1, 1800, 120);
        Audio::scheduleBeep(now + Audio::SAMPLE_RATE * 2 / 5, -1, 2400, 120);
        Audio::scheduleBeep(now + Audio::SAMPLE_RATE * 3 / 5, -1, 3000, 250);
        toast("Goal reached!");
    }
}

static void resetSession() {
    count = 0;
    firstSample = lastSample = prevSample = -1;
    recent.clear();
    memset(buckets, 0, sizeof buckets);
    bucketBase = 0;
    goalCelebrated = false;
    shownCount = 0xFFFFFFFF;
}

void enter() {
    lifetime = lifetimeSaved = Storage::lifetimeShots();
    Audio::resetDetector();
    Timer::setEventSink([](const Audio::Event &e) {
        if (e.type == Audio::EV_SHOT) onShot(e.sample);
    });
    listening = true;
    shownCount = 0xFFFFFFFF;
}

void leave() {
    Timer::setEventSink(nullptr);
    listening = false;
    saveLifetime();
}

void onBoot() { toast("Counting. Hold Reset to start a new session."); }

static lv_obj_t *statBox(lv_obj_t *parent, const char *name) {
    lv_obj_t *c = plain(parent);
    lv_obj_set_size(c, 96, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    label(c, name, &lv_font_montserrat_12, P.onBgDim);
    return label(c, "--", &lv_font_montserrat_24, P.onBg);
}

void build(lv_obj_t *pg) {
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(pg, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(pg, 8, 0);
    lv_obj_set_style_pad_row(pg, 6, 0);

    lv_obj_t *ring = plain(pg);
    lv_obj_set_size(ring, 230, 230);
    lv_obj_remove_flag(ring, LV_OBJ_FLAG_SCROLLABLE);

    pulse = plain(ring);
    lv_obj_set_size(pulse, 150, 150);
    lv_obj_center(pulse);
    lv_obj_set_style_radius(pulse, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(pulse, 6, 0);
    lv_obj_set_style_border_color(pulse, P.primary, 0);
    lv_obj_set_style_border_opa(pulse, 0, 0);
    lv_obj_add_flag(pulse, LV_OBJ_FLAG_IGNORE_LAYOUT);

    arc = lv_arc_create(ring);
    lv_obj_set_size(arc, 220, 220);
    lv_obj_center(arc);
    lv_arc_set_rotation(arc, 135);
    lv_arc_set_bg_angles(arc, 0, 270);
    lv_arc_set_range(arc, 0, 1000);
    lv_arc_set_value(arc, 0);
    lv_obj_remove_style(arc, nullptr, LV_PART_KNOB);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(arc, 18, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 18, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, P.surfaceVar, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, P.primary, LV_PART_INDICATOR);

    countLbl = label(ring, "0", &font_mono_96, P.onBg);
    lv_obj_align(countLbl, LV_ALIGN_CENTER, 0, -8);
    goalLbl = label(ring, "", &lv_font_montserrat_16, P.onBgDim);
    lv_obj_align(goalLbl, LV_ALIGN_CENTER, 0, 52);
    lv_obj_t *cap = label(ring, "SHOTS FIRED", &lv_font_montserrat_12, P.onBgDim);
    lv_obj_align(cap, LV_ALIGN_BOTTOM_MID, 0, -2);

    lv_obj_t *stats = row(pg);
    lv_obj_set_flex_align(stats, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    paceLbl = statBox(stats, "PER MINUTE");
    timeLbl = statBox(stats, "SESSION");
    splitLbl = statBox(stats, "LAST SPLIT");

    chart = lv_chart_create(pg);
    lv_obj_set_size(chart, LV_PCT(100), 46);
    lv_chart_set_type(chart, LV_CHART_TYPE_BAR);
    lv_chart_set_point_count(chart, BUCKETS);
    lv_chart_set_div_line_count(chart, 0, 0);
    lv_obj_set_style_bg_color(chart, P.surface, 0);
    lv_obj_set_style_border_width(chart, 0, 0);
    lv_obj_set_style_radius(chart, 8, 0);
    lv_obj_set_style_pad_all(chart, 4, 0);
    lv_obj_set_style_pad_column(chart, 1, 0);
    ser = lv_chart_add_series(chart, P.primary, LV_CHART_AXIS_PRIMARY_Y);

    lv_obj_t *bottom = row(pg, 48);
    lv_obj_t *minus = button(bottom, "-1", P.surfaceVar, P.onBg, &lv_font_montserrat_20, [] {
        if (count) {
            count--;
            if (lifetime) lifetime--;
        }
    });
    lv_obj_set_size(minus, 56, 46);
    lv_obj_t *plus = button(bottom, "+1", P.surfaceVar, P.onBg, &lv_font_montserrat_20, [] {
        onShot(Audio::currentSample());
    });
    lv_obj_set_size(plus, 56, 46);
    lifeLbl = label(bottom, "", &lv_font_montserrat_12, P.onBgDim);
    lv_obj_set_flex_grow(lifeLbl, 1);
    lv_obj_set_style_text_align(lifeLbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *rst = button(bottom, "Reset", P.stop, lv_color_white(), &lv_font_montserrat_16, nullptr);
    lv_obj_set_size(rst, 76, 46);
    on(rst, LV_EVENT_SHORT_CLICKED, [](lv_event_t *) { toast("Hold Reset to clear this session."); });
    on(rst, LV_EVENT_LONG_PRESSED, [](lv_event_t *) {
        saveLifetime();
        resetSession();
        toast("New session");
    });
    shownCount = 0xFFFFFFFF;
}

void update() {
    if (!listening) return;
    static uint32_t lastSlow = 0;
    bool slow = millis() - lastSlow > 500;
    if (count == shownCount && !slow) return;
    if (slow) lastSlow = millis();

    int goal = S().counterGoal > 0 ? S().counterGoal : 100;
    if (count != shownCount) {
        lv_label_set_text(countLbl, String(count).c_str());
        lv_obj_set_style_text_font(countLbl, count < 1000 ? &font_mono_96 : &lv_font_montserrat_48, 0);
        uint32_t lap = count % (uint32_t)goal;
        bool done = count >= (uint32_t)goal;
        lv_arc_set_value(arc, done && lap == 0 ? 1000 : (int)(lap * 1000 / goal));
        lv_obj_set_style_arc_color(arc, done ? P.go : P.primary, LV_PART_INDICATOR);
        String g = "goal " + String(goal);
        if (done) g = String(count / goal) + "x goal  " LV_SYMBOL_OK;
        lv_label_set_text(goalLbl, g.c_str());
        lv_label_set_text(splitLbl, (prevSample >= 0 && lastSample - prevSample < 10LL * Audio::SAMPLE_RATE)
                                        ? Fmt::t((double)(lastSample - prevSample) / Audio::SAMPLE_RATE).c_str()
                                        : "--");
        lv_label_set_text(lifeLbl, ("Lifetime\n" + String(lifetime)).c_str());
        shownCount = count;
    }

    int64_t now = Audio::currentSample();
    while (!recent.empty() && now - recent.front() > 60LL * Audio::SAMPLE_RATE) recent.erase(recent.begin());
    lv_label_set_text(paceLbl, String(recent.size()).c_str());
    if (firstSample >= 0) {
        int secs = (int)((now - firstSample) / Audio::SAMPLE_RATE);
        char b[16];
        snprintf(b, sizeof b, "%d:%02d", secs / 60, secs % 60);
        lv_label_set_text(timeLbl, b);
    } else lv_label_set_text(timeLbl, "--");

    rollBuckets(now);
    uint16_t mx = 4;
    for (int i = 0; i < BUCKETS; i++) mx = max(mx, buckets[i]);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, mx);
    for (int i = 0; i < BUCKETS; i++) lv_chart_set_value_by_id(chart, ser, i, buckets[i]);
    lv_chart_refresh(chart);
}

}  // namespace CounterPage
