// Practice drills: a Pistol / Rifle list, a step-by-step lesson for each drill (swipe or Prev / Next),
// and a runner that puts the drill on the shot timer screen with its own par and round count.
#include "drills.h"
#include "timer.h"
#include "ui_pages.h"

namespace DrillsPage {
using namespace UI;

static lv_obj_t *root = nullptr;
static DrillKind kind = DrillKind::PISTOL;
static int running = -1;  // index of the drill on the timer screen, -1 = list
static bool overridden = false;

static const Drill &drillAt(DrillKind k, int i) {
    int n;
    return Drills::list(k, n)[i];
}

const Drill *current() {
    if (running < 0) return nullptr;
    return &drillAt(kind, running);
}

static String parText(const Drill &d) { return d.par > 0 ? Fmt::t(d.par) + " s" : String("none"); }
static String roundsText(const Drill &d) { return d.rounds ? String(d.rounds) : String("0 (dry fire)"); }

String verdict(const Drill &d, const ShotString &s) {
    size_t n = s.shots.size();
    double t = s.rawTime();
    if (n == 0) return "No shots heard.";
    if (d.par <= 0) return "Done: " + String(n) + " shots in " + Fmt::t(t) + " s. Check your hits.";
    size_t need = d.rounds > 0 ? d.rounds : 1;
    if (n < need) return "Only " + String(n) + " of " + String(need) + " shots heard (" + Fmt::t(t) + " s).";
    if (t <= d.par) return "PASS  " + Fmt::t(t) + " s, " + Fmt::t(d.par - t) + " under par";
    return "Over par by " + Fmt::t(t - d.par) + " s  (" + Fmt::t(t) + " s)";
}

void applyOverrides() {
    const Drill *d = current();
    if (!d) return;
    TimerSettings m = S();
    m.parTimesSec.clear();
    m.parEnabled = d->par > 0;
    if (m.parEnabled) m.parTimesSec.push_back(d->par);
    m.maxShots = d->rounds > 0 ? d->rounds : (d->par > 0 ? 1 : 0);
    if (m.parEnabled && m.startMode == StartMode::LISTEN) m.startMode = StartMode::RANDOM;
    Timer::updateSettings(m);
    overridden = true;
}

static void restoreSettings() {
    if (overridden && !Timer::state().isActive()) {
        Timer::updateSettings(S());
        overridden = false;
    }
}

static void rebuildSoon() {
    lv_async_call(
        [](void *) {
            if (!root) return;
            lv_obj_clean(root);
            build(root);
        },
        nullptr);
}

// ------------------------------------------------------------------ lesson cards

static struct {
    const Drill *d = nullptr;
    int index = -1;
    int card = 0;
    lv_obj_t *content = nullptr, *progress = nullptr, *prev = nullptr, *next = nullptr;
} L;

static int stepCount(const Drill &d) {
    int n = 0;
    while (n < 7 && d.steps[n]) n++;
    return n;
}
static int cardCount(const Drill &d) { return stepCount(d) + 2; }  // overview, steps, tip

static void fact(lv_obj_t *parent, const char *k, const String &v) {
    lv_obj_t *r = row(parent);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_t *kl = label(r, k, &lv_font_montserrat_14, P.onBgDim);
    lv_obj_set_width(kl, 74);
    lv_obj_t *vl = label(r, v.c_str(), &lv_font_montserrat_16, P.onBg);
    lv_obj_set_flex_grow(vl, 1);
    lv_label_set_long_mode(vl, LV_LABEL_LONG_WRAP);
}

static void showCard(int i) {
    if (!L.content || !L.d) return;
    const Drill &d = *L.d;
    int total = cardCount(d), steps = stepCount(d);
    L.card = i < 0 ? 0 : (i >= total ? total - 1 : i);
    lv_obj_clean(L.content);

    String prog;
    if (L.card == 0) {
        prog = "Overview";
        wrapLabel(L.content, d.summary, &lv_font_montserrat_20, P.onBg);
        fact(L.content, "Distance", d.distance);
        fact(L.content, "Target", d.target);
        fact(L.content, "Rounds", roundsText(d));
        fact(L.content, "Start", d.start);
        fact(L.content, "Par", parText(d));
        fact(L.content, "Goal", d.goal);
    } else if (L.card <= steps) {
        prog = "Step " + String(L.card) + " of " + String(steps);
        label(L.content, ("STEP " + String(L.card)).c_str(), &lv_font_montserrat_16, P.primary);
        const char *t = d.steps[L.card - 1];
        wrapLabel(L.content, t, strlen(t) < 80 ? &lv_font_montserrat_24 : &lv_font_montserrat_20, P.onBg);
    } else {
        prog = "Coach's tip";
        label(L.content, "COACH'S TIP", &lv_font_montserrat_16, P.primary);
        wrapLabel(L.content, d.tip, &lv_font_montserrat_20, P.onBg);
        wrapLabel(L.content, "Follow your range's rules, and wear eye and ear protection.", &lv_font_montserrat_14,
                  P.onBgDim);
    }
    lv_label_set_text(L.progress, (prog + "   ·   " + String(L.card + 1) + "/" + String(total)).c_str());
    if (L.card == 0) lv_obj_add_state(L.prev, LV_STATE_DISABLED);
    else lv_obj_remove_state(L.prev, LV_STATE_DISABLED);
    if (L.card == total - 1) lv_obj_add_state(L.next, LV_STATE_DISABLED);
    else lv_obj_remove_state(L.next, LV_STATE_DISABLED);
}

static void runDrill(int index) {
    lv_async_call(
        [](void *p) {
            closeOverlay();
            running = (int)(intptr_t)p;
            rebuildSoon();
        },
        (void *)(intptr_t)index);
}

static void openLesson(int index) {
    const Drill &d = drillAt(kind, index);
    L.d = &d;
    L.index = index;
    lv_obj_t *body = openOverlay(d.name, [] {
        L.content = L.progress = L.prev = L.next = nullptr;
    });

    L.progress = label(body, "", &lv_font_montserrat_14, P.onBgDim);
    lv_obj_set_width(L.progress, LV_PCT(100));
    lv_obj_set_style_text_align(L.progress, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *c = card(body);
    lv_obj_set_height(c, 252);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    on(c, LV_EVENT_GESTURE, [](lv_event_t *) {
        lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());
        if (dir == LV_DIR_LEFT) showCard(L.card + 1);
        else if (dir == LV_DIR_RIGHT) showCard(L.card - 1);
    });
    L.content = plain(c);
    lv_obj_set_size(L.content, LV_PCT(100), LV_PCT(100));
    lv_obj_remove_flag(L.content, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(L.content, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_flex_flow(L.content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(L.content, 8, 0);

    lv_obj_t *nav = row(body, 52);
    lv_obj_set_style_pad_column(nav, 8, 0);
    L.prev = button(nav, LV_SYMBOL_LEFT " Prev", P.surfaceVar, P.onBg, &lv_font_montserrat_20,
                    [] { showCard(L.card - 1); });
    lv_obj_set_height(L.prev, 52);
    lv_obj_set_flex_grow(L.prev, 1);
    L.next = button(nav, "Next " LV_SYMBOL_RIGHT, P.primary, P.onPrimary, &lv_font_montserrat_20,
                    [] { showCard(L.card + 1); });
    lv_obj_set_height(L.next, 52);
    lv_obj_set_flex_grow(L.next, 1);

    lv_obj_t *run = button(body, LV_SYMBOL_PLAY "  Run this drill", P.go, lv_color_white(), &lv_font_montserrat_20,
                           [] { runDrill(L.index); });
    lv_obj_set_size(run, LV_PCT(100), 56);

    finishScrollPage(body);
    showCard(0);
}

// ------------------------------------------------------------------ list and runner

static void buildList(lv_obj_t *pg) {
    lv_obj_t *tabs = row(pg, 44);
    lv_obj_set_style_pad_column(tabs, 6, 0);
    for (int k = 0; k < 2; k++) {
        bool sel = (int)kind == k;
        lv_obj_t *b = button(tabs, k == 0 ? "Pistol" : "Rifle", sel ? P.primary : P.surface,
                             sel ? P.onPrimary : P.onBg, &lv_font_montserrat_20, nullptr);
        lv_obj_set_height(b, 44);
        lv_obj_set_flex_grow(b, 1);
        on(b, LV_EVENT_CLICKED, [k](lv_event_t *) {
            if ((int)kind == k) return;
            kind = (DrillKind)k;
            rebuildSoon();
        });
    }

    lv_obj_t *list = scrollPage(pg);
    lv_obj_set_width(list, LV_PCT(100));
    lv_obj_set_flex_grow(list, 1);
    wrapLabel(list, "Tap a drill for its step-by-step lesson, then run it on the timer with its par.",
              &lv_font_montserrat_14, P.onBgDim);
    int n;
    const Drill *ds = Drills::list(kind, n);
    for (int i = 0; i < n; i++) {
        const Drill &d = ds[i];
        lv_obj_t *c = card(list);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *r = row(c);
        lv_obj_set_style_pad_column(r, 10, 0);
        lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *num = label(r, String(i + 1).c_str(), &lv_font_montserrat_20, P.primary);
        lv_obj_set_width(num, 28);
        lv_obj_t *name = label(r, d.name, &lv_font_montserrat_20, P.onBg);
        lv_obj_set_flex_grow(name, 1);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_t *sm = wrapLabel(c, d.summary, &lv_font_montserrat_14, P.onBg);
        lv_obj_remove_flag(sm, LV_OBJ_FLAG_CLICKABLE);
        String meta = String(d.distance) + "  ·  " + (d.rounds ? String(d.rounds) + " rds" : String("dry fire")) +
                      "  ·  par " + parText(d);
        lv_obj_t *ml = wrapLabel(c, meta.c_str(), &lv_font_montserrat_12, P.onBgDim);
        lv_obj_remove_flag(ml, LV_OBJ_FLAG_CLICKABLE);
        on(c, LV_EVENT_CLICKED, [i](lv_event_t *) { openLesson(i); });
    }
    finishScrollPage(list);
}

static void buildRunner(lv_obj_t *pg) {
    const Drill &d = *current();
    lv_obj_t *top = row(pg, 44);
    lv_obj_set_style_pad_hor(top, 6, 0);
    lv_obj_set_style_pad_column(top, 6, 0);
    lv_obj_t *back = button(top, LV_SYMBOL_LEFT " Drills", P.surface, P.onBg, &lv_font_montserrat_16, [] {
        if (TimerPage::busy()) return;
        restoreSettings();
        running = -1;
        rebuildSoon();
    });
    lv_obj_set_size(back, 92, 40);
    lv_obj_t *name = label(top, d.name, &lv_font_montserrat_20, P.onBg);
    lv_obj_set_flex_grow(name, 1);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_t *lesson = button(top, "Lesson", P.surface, P.onBg, &lv_font_montserrat_16, [] {
        if (!TimerPage::busy()) openLesson(running);
    });
    lv_obj_set_size(lesson, 76, 40);

    lv_obj_t *timer = plain(pg);
    lv_obj_set_width(timer, LV_PCT(100));
    lv_obj_set_flex_grow(timer, 1);
    lv_obj_remove_flag(timer, LV_OBJ_FLAG_SCROLLABLE);
    TimerPage::build(timer);
}

void build(lv_obj_t *pg) {
    root = pg;
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(pg, 0, 0);
    lv_obj_set_style_pad_top(pg, 6, 0);
    lv_obj_set_style_pad_row(pg, 4, 0);
    int n;
    Drills::list(kind, n);
    if (running >= n) running = -1;
    if (running >= 0) buildRunner(pg);
    else buildList(pg);
}

void update() {
    if (running >= 0) TimerPage::update();
    restoreSettings();
}

void enter() {}

void leave() { restoreSettings(); }

void onBoot() {
    if (running >= 0) TimerPage::onBoot();
}

}  // namespace DrillsPage
