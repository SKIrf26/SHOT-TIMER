// Practice drills: a Pistol / Rifle list, a step-by-step lesson for each drill (swipe or Prev / Next),
// and a runner that puts the drill on the shot timer screen with its own par and round count.
#include "drill_art.h"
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

static String roundsShort(const Drill &d) {
    return d.rounds == 0 ? String("dry fire") : String(d.rounds) + (d.rounds == 1 ? " round" : " rounds");
}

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
    Timer::setMicProfile(d->rounds == 0 ? Timer::MicProfile::DRY : Timer::MicProfile::LIVE);  // dry-fire drills
    overridden = true;
}

static void restoreSettings() {
    if (overridden && !Timer::state().isActive()) {
        Timer::updateSettings(S());
        Timer::setMicProfile(Timer::MicProfile::LIVE);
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
    lv_obj_t *content = nullptr, *dots = nullptr, *prev = nullptr, *next = nullptr;
} L;

// The pictures are PackBits-compressed 4-bit masks; one card's worth is unpacked into these buffers.
static constexpr size_t ART_BYTES = (ART_W + 1) / 2 * ART_H;
static uint8_t *artBuf[2] = {nullptr, nullptr};
static lv_image_dsc_t artDsc[2];

static void freeArt() {
    for (int i = 0; i < 2; i++) {
        lv_image_cache_drop(&artDsc[i]);
        lv_free(artBuf[i]);
        artBuf[i] = nullptr;
    }
}

// Ink and accent layers stacked in one 264 x 132 box, tinted with the theme colours.
static void picture(lv_obj_t *parent, uint8_t art) {
    if (!art || art > ART_COUNT) return;
    const DrillArt &a = DRILL_ART[art - 1];
    lv_obj_t *box = plain(parent);
    lv_obj_set_size(box, ART_W, ART_H);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(box, LV_OBJ_FLAG_GESTURE_BUBBLE);
    const uint8_t *src[2] = {a.ink, a.accent};
    lv_color_t col[2] = {P.onBg, P.primary};
    for (int i = 0; i < 2; i++) {
        if (!src[i]) continue;
        lv_image_cache_drop(&artDsc[i]);
        if (!artBuf[i]) artBuf[i] = (uint8_t *)lv_malloc(ART_BYTES);
        if (!artBuf[i] || !Drills::unpackArt(art, i, artBuf[i])) continue;
        lv_image_dsc_t &d = artDsc[i];
        memset(&d, 0, sizeof d);
        d.header.magic = LV_IMAGE_HEADER_MAGIC;
        d.header.cf = LV_COLOR_FORMAT_A4;
        d.header.w = ART_W;
        d.header.h = ART_H;
        d.header.stride = (ART_W + 1) / 2;
        d.data_size = ART_BYTES;
        d.data = artBuf[i];
        lv_obj_t *img = lv_image_create(box);
        lv_image_set_src(img, &d);
        lv_obj_set_pos(img, 0, 0);
        lv_obj_set_style_image_recolor(img, col[i], 0);
        lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
        lv_obj_add_flag(img, LV_OBJ_FLAG_GESTURE_BUBBLE);
    }
}

static int stepCount(const Drill &d) {
    int n = 0;
    while (n < 7 && d.steps[n]) n++;
    return n;
}
static int cardCount(const Drill &d) { return stepCount(d) + 2; }  // overview, steps, tip

static lv_obj_t *centered(lv_obj_t *parent, const char *t, const lv_font_t *f, lv_color_t c) {
    lv_obj_t *l = wrapLabel(parent, t, f, c);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return l;
}

static void chip(lv_obj_t *parent, const String &t) {
    lv_obj_t *l = label(parent, t.c_str(), &font_ui_14, P.onBg);
    lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(l, P.surfaceVar, 0);
    lv_obj_set_style_radius(l, 12, 0);
    lv_obj_set_style_pad_hor(l, 10, 0);
    lv_obj_set_style_pad_ver(l, 4, 0);
}

static void fact(lv_obj_t *parent, const char *k, const char *v) {
    lv_obj_t *c = column(parent);
    lv_obj_set_width(c, LV_PCT(100));
    lv_obj_set_style_pad_row(c, 0, 0);
    label(c, k, &font_ui_12, P.onBgDim);
    wrapLabel(c, v, &font_ui_16, P.onBg);
}

static void showCard(int i) {
    if (!L.content || !L.d) return;
    const Drill &d = *L.d;
    int total = cardCount(d), steps = stepCount(d);
    L.card = i < 0 ? 0 : (i >= total ? total - 1 : i);
    lv_obj_clean(L.content);
    lv_obj_scroll_to_y(lv_obj_get_parent(lv_obj_get_parent(L.content)), 0, LV_ANIM_OFF);

    if (L.card == 0) {
        String tag = String(kind == DrillKind::PISTOL ? "PISTOL DRILL " : "RIFLE DRILL ") + String(L.index + 1);
        centered(L.content, tag.c_str(), &font_ui_14, P.primary);
        centered(L.content, d.summary, &font_ui_20, P.onBg);
        picture(L.content, Drills::art(kind, L.index, 0));
        lv_obj_t *chips = row(L.content);
        lv_obj_set_flex_flow(chips, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_flex_align(chips, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(chips, 6, 0);
        lv_obj_set_style_pad_row(chips, 6, 0);
        chip(chips, d.distance);
        chip(chips, d.rounds ? String(d.rounds) + (d.rounds == 1 ? " round" : " rounds") : String("dry fire"));
        chip(chips, d.par > 0 ? "par " + Fmt::t(d.par) + " s" : String("untimed"));
        fact(L.content, "TARGET", d.target);
        fact(L.content, "START", d.start);
        fact(L.content, "GOAL", d.goal);
    } else if (L.card <= steps) {
        String tag = "STEP " + String(L.card) + " OF " + String(steps);
        centered(L.content, tag.c_str(), &font_ui_14, P.primary);
        picture(L.content, Drills::art(kind, L.index, L.card));
        centered(L.content, d.steps[L.card - 1], &font_ui_20, P.onBg);
    } else {
        centered(L.content, "COACH'S TIP", &font_ui_14, P.primary);
        centered(L.content, d.tip, &font_ui_20, P.onBg);
        // Demo videos: a QR code the phone camera opens (on mobile data, not the timer's Wi-Fi).
        lv_obj_t *vr = row(L.content);
        lv_obj_set_style_pad_column(vr, 12, 0);
        lv_obj_set_flex_align(vr, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        String url = Drills::videoUrl(kind, d);
        lv_obj_t *q = lv_qrcode_create(vr);
        lv_qrcode_set_size(q, 120);
        lv_qrcode_set_dark_color(q, lv_color_black());
        lv_qrcode_set_light_color(q, lv_color_white());
        lv_qrcode_update(q, url.c_str(), url.length());
        lv_obj_set_style_border_color(q, lv_color_white(), 0);
        lv_obj_set_style_border_width(q, 5, 0);
        lv_obj_t *vl = wrapLabel(vr, "Scan with your phone camera for demo videos of this drill.", &font_ui_14, P.onBg);
        lv_obj_set_width(vl, 120);
        centered(L.content, "Follow your range's rules. Wear eye and ear protection.", &font_ui_14, P.onBgDim);
    }

    // Progress dots
    lv_obj_clean(L.dots);
    for (int k = 0; k < total; k++) {
        lv_obj_t *dot = plain(L.dots);
        bool on = k == L.card;
        lv_obj_set_size(dot, on ? 18 : 8, 8);
        lv_obj_set_style_radius(dot, 4, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(dot, on ? P.primary : P.divider, 0);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
    }
    if (L.card == 0) lv_obj_add_state(L.prev, LV_STATE_DISABLED);
    else lv_obj_remove_state(L.prev, LV_STATE_DISABLED);
    lv_label_set_text(buttonLabel(L.next), L.card == total - 1 ? "Run " LV_SYMBOL_PLAY : LV_SYMBOL_RIGHT);
    lv_obj_set_style_bg_color(L.next, L.card == total - 1 ? P.go : P.primary, 0);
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
    lv_obj_t *hdr = nullptr;
    lv_obj_t *body = openOverlay(d.name, [] {
        L.content = L.dots = L.prev = L.next = nullptr;
        freeArt();
    }, &hdr);
    lv_obj_t *run = button(hdr, LV_SYMBOL_PLAY " Run", P.go, lv_color_white(), &font_ui_16, [] { runDrill(L.index); });
    lv_obj_set_size(run, 76, 40);

    lv_obj_t *c = card(body);
    lv_obj_set_style_min_height(c, 330, 0);
    lv_obj_set_style_pad_all(c, 12, 0);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    on(c, LV_EVENT_GESTURE, [](lv_event_t *) {
        lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());
        if (dir == LV_DIR_LEFT) showCard(L.card + 1);
        else if (dir == LV_DIR_RIGHT) showCard(L.card - 1);
    });
    L.content = plain(c);
    lv_obj_set_size(L.content, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_remove_flag(L.content, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(L.content, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_flex_flow(L.content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(L.content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(L.content, 10, 0);

    lv_obj_t *nav = row(body, 52);
    lv_obj_set_style_pad_column(nav, 8, 0);
    L.prev = button(nav, LV_SYMBOL_LEFT, P.surfaceVar, P.onBg, &font_ui_20, [] { showCard(L.card - 1); });
    lv_obj_set_size(L.prev, 72, 52);
    L.dots = row(nav);
    lv_obj_set_flex_grow(L.dots, 1);
    lv_obj_set_flex_align(L.dots, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(L.dots, 6, 0);
    L.next = button(nav, LV_SYMBOL_RIGHT, P.primary, P.onPrimary, &font_ui_20, [] {
        if (L.d && L.card == cardCount(*L.d) - 1) runDrill(L.index);
        else showCard(L.card + 1);
    });
    lv_obj_set_size(L.next, 72, 52);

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
                             sel ? P.onPrimary : P.onBg, &font_ui_20, nullptr);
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
              &font_ui_14, P.onBgDim);
    int n;
    const Drill *ds = Drills::list(kind, n);
    for (int i = 0; i < n; i++) {
        const Drill &d = ds[i];
        lv_obj_t *c = card(list);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *r = row(c);
        lv_obj_set_style_pad_column(r, 10, 0);
        lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *num = label(r, String(i + 1).c_str(), &font_ui_20, P.primary);
        lv_obj_set_width(num, 28);
        lv_obj_t *name = label(r, d.name, &font_ui_20, P.onBg);
        lv_obj_set_flex_grow(name, 1);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_t *sm = wrapLabel(c, d.summary, &font_ui_14, P.onBg);
        lv_obj_remove_flag(sm, LV_OBJ_FLAG_CLICKABLE);
        String meta = String(d.distance) + "  ·  " + roundsShort(d) + "  ·  " + (d.par > 0 ? "par " + Fmt::t(d.par) + " s" : String("untimed"));
        lv_obj_t *ml = wrapLabel(c, meta.c_str(), &font_ui_14, P.onBgDim);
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
    lv_obj_t *back = button(top, LV_SYMBOL_LEFT " Drills", P.surface, P.onBg, &font_ui_16, [] {
        if (TimerPage::busy()) return;
        restoreSettings();
        running = -1;
        rebuildSoon();
    });
    lv_obj_set_size(back, 92, 40);
    lv_obj_t *name = label(top, d.name, &font_ui_20, P.onBg);
    lv_obj_set_flex_grow(name, 1);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_t *lesson = button(top, "Lesson", P.surface, P.onBg, &font_ui_16, [] {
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
