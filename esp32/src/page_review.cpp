// Review of one string: stats, par results, USPSA/IPSC scoring, ISSF series score, notes, false-pickup removal.
#include "storage.h"
#include "ui_pages.h"

namespace Review {
using namespace UI;

static ShotString editing;
static bool fresh = false;  // opened straight after the string
static lv_obj_t *ptsLbl = nullptr, *hfLbl = nullptr;

static void build();
static void rebuildLater() {
    lv_async_call([](void *) { build(); }, nullptr);
}

static lv_obj_t *stat(lv_obj_t *parent, const char *name, const String &value, const lv_font_t *font) {
    lv_obj_t *c = plain(parent);
    lv_obj_set_size(c, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    label(c, name, &lv_font_montserrat_12, P.onBgDim);
    lv_obj_t *v = label(c, value.c_str(), font, P.onBg);
    lv_obj_set_flex_grow(c, 1);
    return v;
}

static void updateScore() {
    if (!ptsLbl) return;
    editing.applyComstock();
    lv_label_set_text(ptsLbl, String(editing.comstockPoints()).c_str());
    char hf[16];
    snprintf(hf, sizeof hf, "%.4f", editing.hitFactor());
    lv_label_set_text(hfLbl, editing.hasHitFactor() ? hf : "--");
}

// One A / C / D / M / NS / Proc counter.
static void hitCounter(lv_obj_t *parent, const char *name, int *value, lv_color_t accent) {
    lv_obj_t *c = plain(parent);
    lv_obj_set_size(c, 92, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 2, 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(c, P.surface, 0);
    lv_obj_set_style_radius(c, 8, 0);
    lv_obj_set_style_pad_all(c, 4, 0);
    label(c, name, &lv_font_montserrat_16, accent);
    lv_obj_t *val = label(c, String(*value).c_str(), &font_mono_26, P.onBg);
    lv_obj_t *r = row(c, 40);
    lv_obj_set_style_pad_column(r, 4, 0);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    auto mk = [&](const char *sym, int d) {
        lv_obj_t *b = button(r, sym, P.surfaceVar, P.onBg, &lv_font_montserrat_16, nullptr);
        lv_obj_set_size(b, 40, 38);
        on(b, LV_EVENT_SHORT_CLICKED, [value, val, d](lv_event_t *) {
            *value = constrain(*value + d, 0, 999);
            lv_label_set_text(val, String(*value).c_str());
            updateScore();
        });
        on(b, LV_EVENT_LONG_PRESSED_REPEAT, [value, val, d](lv_event_t *) {
            *value = constrain(*value + d, 0, 999);
            lv_label_set_text(val, String(*value).c_str());
            updateScore();
        });
    };
    mk(LV_SYMBOL_MINUS, -1);
    mk(LV_SYMBOL_PLUS, 1);
}

static void practicalPanel(lv_obj_t *body) {
    bool uspsa = editing.discipline == "uspsa";
    section(body, uspsa ? "USPSA scoring" : "IPSC scoring");
    lv_obj_t *grid = plain(body);
    lv_obj_set_size(grid, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(grid, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(grid, 6, 0);
    hitCounter(grid, "A", &editing.hitA, P.go);
    hitCounter(grid, "C", &editing.hitC, P.onBg);
    hitCounter(grid, "D", &editing.hitD, P.onBg);
    hitCounter(grid, "Miss", &editing.miss, P.error);
    hitCounter(grid, "No-shoot", &editing.noShoot, P.error);
    hitCounter(grid, "Proc", &editing.procedural, P.error);

    lv_obj_t *r = row(body);
    stat(r, "STAGE TIME", Fmt::t(editing.rawTime()), &font_mono_26);
    ptsLbl = stat(r, "POINTS", "0", &font_mono_26);
    hfLbl = stat(r, "HIT FACTOR", "--", &font_mono_26);
    String note = String(editing.major ? "Major" : "Minor") + " scoring: A 5, C " + (editing.major ? "4" : "3") +
                  ", D " + (editing.major ? "2" : "1") + ", minus 10 per miss, no-shoot and procedural.";
    wrapLabel(body, note.c_str(), &lv_font_montserrat_12, P.onBgDim);
    if (editing.scored || fresh) updateScore();
    else {
        lv_label_set_text(ptsLbl, "--");
    }

    const char *divs = uspsa ? "Open\nLimited\nLimited Optics\nCarry Optics\nProduction\nSingle Stack\nRevolver\nPCC"
                             : "Open\nStandard\nProduction\nProduction Optics\nClassic\nRevolver\nOptics\nPCC";
    String all = divs;
    int sel = 0, i = 0, start = 0;
    while (true) {
        int nl = all.indexOf('\n', start);
        String item = nl < 0 ? all.substring(start) : all.substring(start, nl);
        if (item == editing.division) sel = i;
        if (nl < 0) break;
        start = nl + 1;
        i++;
    }
    lv_obj_t *dd = lv_dropdown_create(body);
    lv_obj_set_width(dd, LV_PCT(100));
    lv_dropdown_set_options(dd, divs);
    lv_dropdown_set_selected(dd, sel);
    on(dd, LV_EVENT_VALUE_CHANGED, [dd](lv_event_t *) {
        char buf[32];
        lv_dropdown_get_selected_str(dd, buf, sizeof buf);
        editing.division = buf;
    });
    lv_obj_t *pf = row(body);
    label(pf, "Power factor: Major", &lv_font_montserrat_16, P.onBg);
    lv_obj_t *sw = lv_switch_create(pf);
    lv_obj_set_size(sw, 60, 32);
    if (editing.major) lv_obj_add_state(sw, LV_STATE_CHECKED);
    on(sw, LV_EVENT_VALUE_CHANGED, [sw](lv_event_t *) {
        editing.major = lv_obj_has_state(sw, LV_STATE_CHECKED);
        updateScore();
    });
}

static void build() {
    ptsLbl = hfLbl = nullptr;
    const ShotString &s = editing;
    bool issf = s.discipline == "issf";
    lv_obj_t *hdr = nullptr;
    lv_obj_t *body = openOverlay(s.isPractical() ? "Score stage" : "Review", nullptr, &hdr);
    lv_obj_t *del = button(hdr, "Delete", P.surfaceVar, P.error, &lv_font_montserrat_16, [] {
        confirm("Delete this string?", "This can't be undone.", "Delete", [] {
            Storage::remove(editing.id);
            lv_async_call([](void *) { closeOverlay(); }, nullptr);
        });
    });
    lv_obj_set_height(del, 42);

    String meta = s.createdAt > 0 ? s.dateText() : String("");
    if (s.matchName.length()) meta += (meta.length() ? " · " : "") + s.matchName;
    if (issf) meta += (meta.length() ? " · " : "") + String(issfEventLabel(issfEventFromKey(s.issfEvent.c_str()))) +
                      ", series " + String(s.seriesNo);
    else if (!s.isPractical()) meta += (meta.length() ? " · " : "") + String(startModeLabel(s.mode));
    if (meta.length()) wrapLabel(body, meta.c_str(), &lv_font_montserrat_14, P.onBgDim);
    if (!s.beepSynced && !issf)
        wrapLabel(body, "The mic didn't hear the start beep for this string; times may be slightly off.",
                  &lv_font_montserrat_14, P.error);

    textField(body, s.isPractical() ? "Stage name" : "Stage / drill name", s.stageName, false,
              [](const char *t) { editing.stageName = String(t); });

    lv_obj_t *r1 = row(body);
    stat(r1, "TIME", Fmt::t(s.rawTime()), &font_mono_26);
    stat(r1, "SHOTS", String(s.shots.size()), &font_mono_26);
    stat(r1, "FIRST", Fmt::tOpt(s.hasFirst(), s.firstShot()), &font_mono_26);
    bool hs = s.splitCount() > 0;
    lv_obj_t *r2 = row(body);
    stat(r2, "Avg split", Fmt::tOpt(hs, s.avgSplit()), &lv_font_montserrat_20);
    stat(r2, "Best split", Fmt::tOpt(hs, s.bestSplit()), &lv_font_montserrat_20);
    stat(r2, "Worst split", Fmt::tOpt(hs, s.worstSplit()), &lv_font_montserrat_20);

    for (float p : s.parTimesSec) {
        int inPar = 0;
        for (auto &sh : s.shots)
            if (sh.timeSec <= p) inPar++;
        double diff = s.rawTime() - p;
        String verdict = s.shots.empty() ? String("no shots") : diff <= 0 ? Fmt::t(-diff) + " under" : Fmt::t(diff) + " over";
        String line = "Par " + Fmt::t(p) + ": " + String(inPar) + " shots before the par beep, last shot " + verdict;
        wrapLabel(body, line.c_str(), &lv_font_montserrat_14, diff <= 0 ? P.go : P.error);
    }

    if (s.isPractical()) {
        practicalPanel(body);
    } else if (issf) {
        section(body, "Series score");
        String lim = "Time limit " + Fmt::num(s.timeLimitSec) + " s. Late shots: " + String(s.lateShots);
        wrapLabel(body, lim.c_str(), &lv_font_montserrat_14, s.lateShots ? P.error : P.onBgDim);
        textField(body, "Score (e.g. 47)", s.hasPoints ? Fmt::num(s.points) : String(""), true, [](const char *t) {
            String v(t);
            v.trim();
            v.replace(',', '.');
            editing.hasPoints = v.length() > 0;
            editing.points = v.toDouble();
        });
    } else {
        section(body, "Score");
        lv_obj_t *r4 = row(body);
        lv_obj_t *c1 = column(r4);
        lv_obj_set_width(c1, 0);
        lv_obj_set_flex_grow(c1, 1);
        textField(c1, "Points / hits", editing.hasPoints ? Fmt::num(editing.points) : String(""), true,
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
                  [](const char *t) {
                      String v(t);
                      v.replace(',', '.');
                      editing.penaltySec = v.toDouble();
                  });
        lv_obj_t *r3 = row(body);
        stat(r3, "Final (with penalties)", Fmt::t(s.finalTime()), &lv_font_montserrat_20);
        char hf[16];
        snprintf(hf, sizeof hf, "%.4f", s.hitFactor());
        stat(r3, "Hit factor", s.hasHitFactor() ? String(hf) : String("--"), &lv_font_montserrat_20);
    }

    textField(body, "Notes", s.notes, false, [](const char *t) { editing.notes = String(t); });

    lv_obj_t *save = button(body, "Save", P.primary, P.onPrimary, &lv_font_montserrat_20, [] {
        if (editing.isPractical()) editing.applyComstock();
        Storage::save(editing);
        fresh = false;
        toast(Storage::sdOk() ? "Saved" : "Saved until power off (no SD card)");
        rebuildLater();
    });
    lv_obj_set_size(save, LV_PCT(100), 52);

    // Shots
    section(body, "Shots");
    lv_obj_t *hdr2 = row(body, 20);
    auto h = [&](const char *t, int w) { lv_obj_set_width(label(hdr2, t, &lv_font_montserrat_12, P.onBgDim), w); };
    h("#", 28);
    h("Time", 82);
    h("Split", 82);
    h("Level", 60);
    for (size_t i = 0; i < s.shots.size(); i++) {
        lv_obj_t *r = row(body, 40);
        lv_obj_set_width(label(r, String(i + 1).c_str(), &lv_font_montserrat_16, P.onBgDim), 28);
        lv_obj_set_width(label(r, Fmt::t(s.shots[i].timeSec).c_str(), &lv_font_montserrat_20, P.onBg), 82);
        String split = i == 0 ? String("--") : "+" + Fmt::t(s.shots[i].timeSec - s.shots[i - 1].timeSec);
        lv_obj_set_width(label(r, split.c_str(), &lv_font_montserrat_20, P.onBg), 82);
        lv_obj_set_width(label(r, (Fmt::db(s.shots[i].peakDb) + " dB").c_str(), &lv_font_montserrat_14, P.onBgDim), 56);
        lv_obj_t *x = button(r, LV_SYMBOL_CLOSE, P.surfaceVar, P.error, &lv_font_montserrat_16, nullptr);
        lv_obj_set_size(x, 36, 34);
        on(x, LV_EVENT_CLICKED, [i](lv_event_t *) {
            confirm("Remove this shot?", "For a false pickup. Press Save to keep the change.", "Remove", [i] {
                if (i < editing.shots.size()) editing.shots.erase(editing.shots.begin() + i);
                rebuildLater();
            });
        });
    }
    finishScrollPage(body);
}

void open(const ShotString &s, bool justShot) {
    const ShotString *saved = Storage::get(s.id);
    editing = saved ? *saved : s;
    fresh = justShot;
    build();
}

}  // namespace Review
