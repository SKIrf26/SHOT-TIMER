// History: every saved string, a filter by mode, match totals, CSV to SD and Wi-Fi export.
#include <map>

#include "storage.h"
#include "ui_pages.h"
#include "webexport.h"

namespace HistoryPage {
using namespace UI;

static lv_obj_t *list = nullptr, *wifiCard = nullptr;
static int filter = 0;  // 0 all, 1 timer, 2 uspsa, 3 ipsc, 4 issf
static const char *FILTER_KEYS[] = {"", "timer", "uspsa", "ipsc", "issf", "drills"};
static uint32_t shownCount = 0xFFFFFFFF;
static bool shownWifi = false;

static void updateWifiCard() {
    if (!wifiCard) return;
    lv_obj_clean(wifiCard);
    shownWifi = WebExport::running();
    if (!shownWifi) {
        lv_obj_add_flag(wifiCard, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(wifiCard, LV_OBJ_FLAG_HIDDEN);
    label(wifiCard, LV_SYMBOL_WIFI "  Phone link is on", &font_ui_16, P.primary);
    String t = WebExport::link() == WebExport::Link::AP
                   ? "Network " + WebExport::ssid() + ", password " + WebExport::password() + ". Open " + WebExport::url() +
                         " for the phone app and downloads."
                   : "On " + WebExport::ssid() + ". Open " + WebExport::url() + " on your phone for the app and downloads.";
    wrapLabel(wifiCard, t.c_str(), &font_ui_16, P.onBg);
    lv_obj_t *b = button(wifiCard, "Turn off phone link", P.surfaceVar, P.onBg, &font_ui_16, [] {
        WebExport::stop();
        lv_async_call([](void *) { updateWifiCard(); }, nullptr);
    });
    lv_obj_set_size(b, LV_PCT(100), 40);
}

void build(lv_obj_t *pg) {
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(pg, 10, 0);
    lv_obj_set_style_pad_row(pg, 8, 0);

    lv_obj_t *hdr = row(pg, 44);
    lv_obj_t *dd = lv_dropdown_create(hdr);
    lv_dropdown_set_options(dd, "All\nShot timer\nUSPSA\nIPSC\nISSF\nDrills");
    lv_dropdown_set_selected(dd, filter);
    lv_obj_set_flex_grow(dd, 1);
    lv_obj_set_height(dd, 42);
    on(dd, LV_EVENT_VALUE_CHANGED, [dd](lv_event_t *) {
        filter = lv_dropdown_get_selected(dd);
        refresh();
    });
    lv_obj_t *wifi = button(hdr, LV_SYMBOL_WIFI, P.primary, P.onPrimary, &font_ui_20, [] {
        PhoneLink::open();
    });
    lv_obj_set_size(wifi, 56, 42);
    lv_obj_t *csv = button(hdr, LV_SYMBOL_SD_CARD, P.surfaceVar, P.onBg, &font_ui_20, [] {
        if (Storage::exportCsv()) toast("Saved history.csv, uspsa.csv, ipsc.csv and issf.csv in /stagetimer on the SD card.");
        else toast("No SD card found.");
    });
    lv_obj_set_size(csv, 56, 42);

    wifiCard = card(pg);
    updateWifiCard();

    list = plain(pg);
    lv_obj_set_width(list, LV_PCT(100));
    lv_obj_set_flex_grow(list, 1);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, 6, 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    shownCount = 0xFFFFFFFF;
}

static void matchSummary(const char *key) {
    // Totals per match name, newest match first.
    struct Tot {
        int stages = 0;
        int points = 0;
        double time = 0, hfSum = 0, score = 0;
        int late = 0, shots = 0;
    };
    std::vector<String> order;
    std::map<String, Tot> tots;
    for (const ShotString &s : Storage::strings()) {
        if (s.discipline != key) continue;
        String m = s.matchName.length() ? s.matchName : String("(no match name)");
        if (!tots.count(m)) order.push_back(m);
        Tot &t = tots[m];
        t.stages++;
        t.time += s.finalTime();
        t.shots += s.shots.size();
        if (s.isPractical() && s.scored) {
            t.points += s.comstockPoints();
            t.hfSum += s.hitFactor();
        }
        if (s.discipline == "issf") {
            if (s.hasPoints) t.score += s.points;
            t.late += s.lateShots;
        }
    }
    for (size_t i = 0; i < order.size() && i < 3; i++) {
        const Tot &t = tots[order[i]];
        lv_obj_t *c = card(list);
        label(c, order[i].c_str(), &font_ui_16, P.primary);
        String line;
        if (strcmp(key, "issf") == 0)
            line = String(t.stages) + " series · " + String(t.shots) + " shots · total " + Fmt::num(t.score) +
                   (t.late ? " · " + String(t.late) + " late" : String(""));
        else {
            char hf[16];
            snprintf(hf, sizeof hf, "%.4f", t.stages ? t.hfSum / t.stages : 0.0);
            line = String(t.stages) + " stages · " + String(t.points) + " pts · " + Fmt::t(t.time) + " s\nAverage hit factor " + hf;
        }
        wrapLabel(c, line.c_str(), &font_ui_14, P.onBg);
    }
}

void refresh() {
    if (!list) return;
    lv_obj_clean(list);
    const auto &all = Storage::strings();
    const char *key = FILTER_KEYS[filter];
    if (filter >= 2 && filter <= 4) matchSummary(key);
    size_t shown = 0;
    for (const ShotString &s : all) {
        if (filter && s.discipline != key) continue;
        if (++shown > 100) break;  // keep the screen quick; the Wi-Fi page lists everything
        lv_obj_t *c = plain(list);
        lv_obj_set_size(c, LV_PCT(100), 64);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(c, P.surface, 0);
        lv_obj_set_style_radius(c, 10, 0);
        lv_obj_set_style_pad_hor(c, 12, 0);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
        String title = s.discipline == "issf" ? "Series " + String(s.seriesNo) + " · " + Fmt::num(s.timeLimitSec) + " s"
                                              : s.title();
        lv_obj_t *name = label(c, title.c_str(), &font_ui_20, P.onBg);
        lv_obj_set_size(name, 180, 26);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_align(name, LV_ALIGN_TOP_LEFT, 0, 8);
        String sub;
        if (s.discipline != "timer") {
            sub = s.discipline;
            sub.toUpperCase();
            sub += " · ";
        }
        sub += String(s.shots.size()) + " shots";
        if (s.createdAt > 0) sub += " · " + s.dateText();
        lv_obj_t *sl = label(c, sub.c_str(), &font_ui_14, P.onBgDim);
        lv_obj_set_size(sl, LV_PCT(100), 18);
        lv_label_set_long_mode(sl, LV_LABEL_LONG_DOT);
        lv_obj_align(sl, LV_ALIGN_BOTTOM_LEFT, 0, -8);
        String right;
        if (s.isPractical() && s.scored) {
            char hf[16];
            snprintf(hf, sizeof hf, "%.3f", s.hitFactor());
            right = String("HF ") + hf;
        } else if (s.discipline == "issf" && s.hasPoints) right = Fmt::num(s.points) + " pts";
        else right = Fmt::t(s.rawTime()) + " s";
        lv_obj_t *tm = label(c, right.c_str(), &font_ui_20, P.primary);
        lv_obj_align(tm, LV_ALIGN_TOP_RIGHT, 0, 9);
        String id = s.id;
        on(c, LV_EVENT_CLICKED, [id](lv_event_t *) {
            const ShotString *x = Storage::get(id);
            if (x) Review::open(*x);
        });
    }
    if (!shown) {
        wrapLabel(list, Storage::sdOk() ? "Nothing here yet." : "Nothing here yet. Insert a microSD card to keep history.",
                  &font_ui_16, P.onBgDim);
    }
    shownCount = Storage::version();
}

void update() {
    if (shownCount != Storage::version() && !overlayOpen()) refresh();
    if (shownWifi != WebExport::running()) updateWifiCard();
}

}  // namespace HistoryPage
