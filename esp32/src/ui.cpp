// Frame: the home screen, the top bar (home, mode, History, Settings, battery), page switching and the timer menu.
#include "ui.h"

#include "board.h"
#include "drills.h"
#include "intro.h"
#include "storage.h"
#include "timer.h"
#include "ui_pages.h"
#include "webexport.h"

namespace UI {

enum Page { PAGE_MODE = 0, PAGE_HISTORY, PAGE_SETTINGS, PAGE_HOME, N_PAGES };
static Page page = PAGE_HOME;  // power-on lands on the home screen
static lv_display_t *display = nullptr;
static lv_obj_t *tabs[3];
static lv_obj_t *homeBtn = nullptr;
static lv_obj_t *pages[N_PAGES];
static lv_obj_t *batteryLbl = nullptr, *homeBattery = nullptr;

// The timer-type modes share the Timers button on the home screen and the menu on the mode tab.
static bool isTimerMode(AppMode m) { return m != AppMode::COUNTER && m != AppMode::DRILLS; }
static AppMode lastTimerMode() { return isTimerMode(S().appMode) ? S().appMode : AppMode::TIMER; }
static AppMode builtMode = AppMode::TIMER;

static const char *shortModeName(AppMode m) {
    switch (m) {
        case AppMode::TIMER: return "Timer";
        case AppMode::COUNTER: return "Counter";
        case AppMode::USPSA: return "USPSA";
        case AppMode::IPSC: return "IPSC";
        case AppMode::ISSF: return "ISSF";
        case AppMode::DRILLS: return "Drills";
    }
    return "Timer";
}

static bool busy() { return TimerPage::busy() || IssfPage::busy(); }

static void styleTabs() {
    if (!tabs[0]) return;
    for (int i = 0; i < 3; i++) {
        bool sel = i == page;
        lv_obj_set_style_bg_color(tabs[i], sel ? P.primary : P.surface, 0);
        lv_obj_set_style_text_color(buttonLabel(tabs[i]), sel ? P.onPrimary : P.onBg, 0);
    }
}

static void enterMode() {
    if (builtMode == AppMode::COUNTER) CounterPage::enter();
    if (builtMode == AppMode::ISSF) IssfPage::enter();
    if (builtMode == AppMode::DRILLS) DrillsPage::enter();
}

static void leaveMode() {
    if (builtMode == AppMode::COUNTER) CounterPage::leave();
    if (builtMode == AppMode::ISSF) IssfPage::leave();
    if (builtMode == AppMode::DRILLS) DrillsPage::leave();
}

static void showPage(Page p) {
    hideKeyboard();
    if (page == p) return;
    if (page == PAGE_MODE) leaveMode();
    if (page == PAGE_SETTINGS) saveSettingsIfIdle(true);
    page = p;
    for (int i = 0; i < N_PAGES; i++) {
        if (i == p) lv_obj_remove_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
    }
    styleTabs();
    if (p == PAGE_MODE) enterMode();
    if (p == PAGE_HISTORY) HistoryPage::refresh();
}

static void buildModePage() {
    lv_obj_t *pg = pages[PAGE_MODE];
    lv_obj_clean(pg);
    builtMode = S().appMode;
    switch (builtMode) {
        case AppMode::COUNTER: CounterPage::build(pg); break;
        case AppMode::ISSF: IssfPage::build(pg); break;
        case AppMode::DRILLS: DrillsPage::build(pg); break;
        default: TimerPage::build(pg); break;
    }
    String t = shortModeName(builtMode);
    if (isTimerMode(builtMode)) t += " " LV_SYMBOL_DOWN;  // only the timers have a menu to pick from
    lv_label_set_text(buttonLabel(tabs[PAGE_MODE]), t.c_str());
}

// ------------------------------------------------------------------ home screen

// One entry per home-screen button. Add a row here to add a section; big tiles come first, then small ones.
struct HomeItem {
    const char *icon, *title, *sub;
    bool big;
    void (*go)();
};
static const HomeItem HOME_ITEMS[] = {
    {LV_SYMBOL_BELL, "Timers", nullptr /* filled in with the current timer */, true, [] { setMode(lastTimerMode()); }},
    {LV_SYMBOL_LOOP, "Shots counted", "Counts every shot, with a goal and pace.", true,
     [] { setMode(AppMode::COUNTER); }},
    {LV_SYMBOL_LIST, "Drills", "40 pistol and rifle lessons to run.", true,
     [] { setMode(AppMode::DRILLS); }},
    {LV_SYMBOL_FILE, "History", nullptr, false, [] { showPage(PAGE_HISTORY); }},
    {LV_SYMBOL_SETTINGS, "Settings", nullptr, false, [] { showPage(PAGE_SETTINGS); }},
    {LV_SYMBOL_WIFI, "Phone", nullptr, false, [] { PhoneLink::open(); }},
};

static String timerSub() {
    return String(appModeLabel(lastTimerMode())) + ". USPSA, IPSC, ISSF.";
}

static lv_obj_t *iconDisc(lv_obj_t *parent, const char *icon, int size, const lv_font_t *font) {
    lv_obj_t *d = plain(parent);
    lv_obj_set_size(d, size, size);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(d, P.primary, 0);
    lv_obj_t *l = label(d, icon, font, P.onPrimary);
    lv_obj_center(l);
    lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
    return d;
}

static void buildHome(lv_obj_t *pg) {
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_bg_opa(pg, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(pg, P.bg, 0);

    // Header: title on the left, battery on the right.
    lv_obj_t *hd = row(pg, 64);
    lv_obj_set_width(hd, LV_PCT(100));
    lv_obj_set_style_pad_hor(hd, 16, 0);
    lv_obj_set_style_pad_top(hd, 8, 0);
    lv_obj_t *t1 = label(hd, "STAGE", &font_ui_28, P.onBg);
    lv_obj_set_style_text_letter_space(t1, 3, 0);
    lv_obj_t *t2 = label(hd, "TIMER", &font_ui_28, P.primary);
    lv_obj_set_style_text_letter_space(t2, 3, 0);
    lv_obj_set_style_pad_left(t2, 8, 0);
    lv_obj_set_flex_grow(t2, 1);
    homeBattery = label(hd, "", &font_ui_12, P.onBg);
    lv_obj_set_style_text_align(homeBattery, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_t *bar = plain(pg);
    lv_obj_set_size(bar, 56, 4);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bar, P.primary, 0);
    lv_obj_set_style_radius(bar, 2, 0);
    lv_obj_set_style_margin_left(bar, 16, 0);

    lv_obj_t *body = scrollPage(pg);
    lv_obj_set_style_pad_top(body, 14, 0);
    lv_obj_t *small = nullptr;
    for (const HomeItem &it : HOME_ITEMS) {
        lv_obj_t *c;
        if (it.big) {
            c = card(body);
            lv_obj_set_height(c, 96);
            lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_column(c, 14, 0);
            lv_obj_set_style_pad_hor(c, 14, 0);
            lv_obj_set_style_border_side(c, LV_BORDER_SIDE_LEFT, 0);
            lv_obj_set_style_border_width(c, 4, 0);
            lv_obj_set_style_border_color(c, P.primary, 0);
            iconDisc(c, it.icon, 52, &font_ui_24);
            lv_obj_t *col = column(c);
            lv_obj_set_flex_grow(col, 1);
            lv_obj_set_style_pad_row(col, 2, 0);
            label(col, it.title, &font_ui_24, P.onBg);
            wrapLabel(col, it.sub ? it.sub : timerSub().c_str(), &font_ui_14, P.onBgDim);
            lv_obj_remove_flag(col, LV_OBJ_FLAG_CLICKABLE);
            label(c, LV_SYMBOL_RIGHT, &font_ui_16, P.onBgDim);
        } else {
            if (!small) {
                small = row(body);
                lv_obj_set_width(small, LV_PCT(100));
                lv_obj_set_flex_flow(small, LV_FLEX_FLOW_ROW_WRAP);
                lv_obj_set_style_pad_column(small, 10, 0);
                lv_obj_set_style_pad_row(small, 10, 0);
            }
            c = card(small);
            lv_obj_set_size(c, 92, 78);
            lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            label(c, it.icon, &font_ui_24, P.primary);
            label(c, it.title, &font_ui_14, P.onBg);
        }
        for (uint32_t i = 0; i < lv_obj_get_child_count(c); i++) lv_obj_remove_flag(lv_obj_get_child(c, i), LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(c, P.surfaceVar, LV_STATE_PRESSED);
        void (*go)() = it.go;
        on(c, LV_EVENT_CLICKED, [go](lv_event_t *) {
            if (!busy()) lv_async_call([](void *f) { ((void (*)())f)(); }, (void *)go);
        });
    }
    lv_obj_t *v = label(body, "v" STAGETIMER_VERSION, &font_ui_12, P.onBgDim);
    lv_obj_set_width(v, LV_PCT(100));
    lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_CENTER, 0);
    finishScrollPage(body);
}

static void updateBattery(bool force = false) {
    static uint32_t last = 0;
    if (!force && last && millis() - last < 5000) return;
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
        t = String(b.charging ? LV_SYMBOL_CHARGE " " : "") + sym + "\n" + String(b.percent) + "%";
    }
    for (lv_obj_t *l : {batteryLbl, homeBattery}) {
        if (!l) continue;
        lv_label_set_text(l, t.c_str());
        lv_obj_set_style_text_color(l, (b.percent >= 0 && b.percent <= 10) ? P.error : P.onBg, 0);
    }
}

static void buildAll() {
    if (page == PAGE_MODE && pages[PAGE_MODE]) leaveMode();
    resetCommon();
    makePalette(S().outdoorTheme);
    lv_theme_t *th = lv_theme_default_init(display, P.primary, P.secondary, !S().outdoorTheme, &font_ui_16);
    lv_display_set_theme(display, th);

    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, P.bg, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *bar = plain(scr);
    lv_obj_set_size(bar, 320, 48);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bar, P.surface, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(bar, 4, 0);
    lv_obj_set_style_pad_column(bar, 4, 0);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    homeBtn = button(bar, LV_SYMBOL_HOME, P.surface, P.onBg, &font_ui_20, [] {
        if (!busy()) showPage(PAGE_HOME);
    });
    lv_obj_set_size(homeBtn, 42, 40);
    tabs[PAGE_MODE] = button(bar, "", P.surface, P.onBg, &font_ui_16, [] {
        if (busy()) return;
        if (page == PAGE_MODE) {
            if (isTimerMode(builtMode)) ModeMenu::open();
        } else showPage(PAGE_MODE);
    });
    lv_obj_set_size(tabs[PAGE_MODE], 100, 40);
    tabs[PAGE_HISTORY] = button(bar, "History", P.surface, P.onBg, &font_ui_16, [] {
        if (!busy()) showPage(PAGE_HISTORY);
    });
    lv_obj_set_size(tabs[PAGE_HISTORY], 70, 40);
    tabs[PAGE_SETTINGS] = button(bar, LV_SYMBOL_SETTINGS, P.surface, P.onBg, &font_ui_20, [] {
        if (!busy()) showPage(PAGE_SETTINGS);
    });
    lv_obj_set_size(tabs[PAGE_SETTINGS], 42, 40);
    batteryLbl = label(bar, "", &font_ui_12, P.onBg);
    lv_obj_set_flex_grow(batteryLbl, 1);
    lv_obj_set_style_text_align(batteryLbl, LV_TEXT_ALIGN_RIGHT, 0);

    for (int i = 0; i < 3; i++) {
        pages[i] = plain(scr);
        lv_obj_set_size(pages[i], 320, 432);
        lv_obj_set_pos(pages[i], 0, 48);
        lv_obj_remove_flag(pages[i], LV_OBJ_FLAG_SCROLLABLE);
    }
    // The home screen covers the whole display, top bar included.
    pages[PAGE_HOME] = plain(scr);
    lv_obj_set_size(pages[PAGE_HOME], 320, 480);
    lv_obj_set_pos(pages[PAGE_HOME], 0, 0);
    lv_obj_remove_flag(pages[PAGE_HOME], LV_OBJ_FLAG_SCROLLABLE);
    buildModePage();
    HistoryPage::build(pages[PAGE_HISTORY]);
    SettingsPage::build(pages[PAGE_SETTINGS]);
    buildHome(pages[PAGE_HOME]);

    for (int i = 0; i < N_PAGES; i++) {
        if (i == page) lv_obj_remove_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
    }
    styleTabs();
    if (page == PAGE_MODE) enterMode();
    if (page == PAGE_HISTORY) HistoryPage::refresh();
    updateBattery(true);
}

void setMode(AppMode m) {
    if (m == S().appMode && m == builtMode) {  // already built: just show it
        showPage(PAGE_MODE);
        return;
    }
    S().appMode = m;
    settingsChanged();
    saveSettingsIfIdle(true);
    page = PAGE_MODE;
    requestRebuild();
}

// ------------------------------------------------------------------ public

void begin(lv_display_t *disp) {
    display = disp;
    S() = Storage::loadSettings();
    Timer::updateSettings(S());
    Board::setBacklight(S().brightness);
    Timer::onStringFinished([](const ShotString &s) {
        ShotString x = s;
        x.discipline = appModeKey(S().appMode);
        x.matchName = S().matchName;
        if (S().appMode == AppMode::USPSA) {
            x.division = S().uspsaDivision;
            x.major = S().uspsaMajor;
        } else if (S().appMode == AppMode::IPSC) {
            x.division = S().ipscDivision;
            x.major = S().ipscMajor;
        }
        if (S().appMode == AppMode::DRILLS) {
            const Drill *d = DrillsPage::current();
            if (d) {
                x.stageName = d->name;
                x.notes = DrillsPage::verdict(*d, x);
            }
        }
        if (x.isPractical()) {
            int n = 1;
            for (auto &o : Storage::strings())
                if (o.discipline == x.discipline && o.matchName == x.matchName) n++;
            x.stageName = "Stage " + String(n);
        }
        Storage::save(x);
        if (x.isPractical()) Review::open(x, true);
    });
    buildAll();
    if (S().introAnim) Intro::play();
}

void onBootButton() {
    if (Intro::active()) {
        Intro::skip();
        return;
    }
    if (overlayOpen()) {
        if (busy()) return;
        closeOverlay();
    }
    if (page != PAGE_MODE) {
        if (busy()) return;
        showPage(PAGE_MODE);
        return;
    }
    switch (builtMode) {
        case AppMode::COUNTER: CounterPage::onBoot(); break;
        case AppMode::ISSF: IssfPage::onBoot(); break;
        case AppMode::DRILLS: DrillsPage::onBoot(); break;
        default: TimerPage::onBoot(); break;
    }
}

void openReview(const ShotString &s) { Review::open(s); }

void tick() {
    if (takeRebuild()) buildAll();
    if (page == PAGE_MODE) {
        switch (builtMode) {
            case AppMode::COUNTER: CounterPage::update(); break;
            case AppMode::ISSF: IssfPage::update(); break;
            case AppMode::DRILLS: DrillsPage::update(); break;
            default: TimerPage::update(); break;
        }
    }
    if (page == PAGE_HISTORY) HistoryPage::update();
    if (page == PAGE_SETTINGS) SettingsPage::update();
    static bool wasBusy = false;
    bool b = busy();
    if (b != wasBusy) {
        for (lv_obj_t *t : {tabs[0], tabs[1], tabs[2], homeBtn}) {
            if (b) lv_obj_add_state(t, LV_STATE_DISABLED);
            else lv_obj_remove_state(t, LV_STATE_DISABLED);
        }
        wasBusy = b;
    }
    saveSettingsIfIdle(false);
    updateBattery();
}

}  // namespace UI

// ------------------------------------------------------------------ mode menu

namespace ModeMenu {
using namespace UI;

struct Item {
    AppMode mode;
    const char *icon;
    const char *desc;
};
static const Item ITEMS[] = {
    {AppMode::TIMER, LV_SYMBOL_BELL, "Beep, then time every shot and split. Par times, review and history."},
    {AppMode::COUNTER, LV_SYMBOL_LOOP, "Counts every shot it hears, with a goal ring, pace and a lifetime round count."},
    {AppMode::USPSA, LV_SYMBOL_EDIT, "Time a stage, then score A, C, D, misses, no-shoots and procedurals. Hit factor and match totals."},
    {AppMode::IPSC, LV_SYMBOL_EDIT, "Same scoring with IPSC divisions. Hit factor and match totals."},
    {AppMode::ISSF, LV_SYMBOL_EYE_OPEN, "25 m pistol series with red and green cues: rapid fire, duel, precision and standard."},
    {AppMode::DRILLS, LV_SYMBOL_LIST, "20 pistol and 20 rifle drills as step-by-step lessons. Run any drill on the timer with its par."},
};

void open() {
    lv_obj_t *body = openOverlay("Choose a timer");
    for (const Item &it : ITEMS) {
        if (it.mode == AppMode::COUNTER || it.mode == AppMode::DRILLS) continue;  // on the home screen instead
        lv_obj_t *c = card(body);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        if (S().appMode == it.mode) {
            lv_obj_set_style_border_width(c, 3, 0);
            lv_obj_set_style_border_color(c, P.primary, 0);
        }
        lv_obj_t *r = row(c);
        label(r, it.icon, &font_ui_20, P.primary);
        label(r, appModeLabel(it.mode), &font_ui_20, P.onBg);
        lv_obj_t *d = wrapLabel(c, it.desc, &font_ui_14, P.onBgDim);
        lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
        AppMode m = it.mode;
        on(c, LV_EVENT_CLICKED, [m](lv_event_t *) {
            lv_async_call(
                [](void *p) {
                    closeOverlay();
                    UI::setMode((AppMode)(intptr_t)p);
                },
                (void *)(intptr_t)m);
        });
    }
    finishScrollPage(body);
}
}  // namespace ModeMenu
