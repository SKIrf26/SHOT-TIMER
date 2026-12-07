// Frame: the home screen, the top bar (home, mode, History, Settings, battery), page switching and the timer menu.
#include "ui.h"

#include "board.h"
#include "drills.h"
#include "intro.h"
#include "kit.h"
#include "logbook.h"
#include "scan.h"
#include "storage.h"
#include "timer.h"
#include "ui_pages.h"
#include "webexport.h"

namespace UI {

enum Page { PAGE_MODE = 0, PAGE_HISTORY, PAGE_SETTINGS, PAGE_HOME, N_PAGES };
static Page page = PAGE_HOME;  // power-on lands on the home screen
static lv_display_t *display = nullptr;
static lv_obj_t *tabs[3];
static lv_obj_t *homeBtn = nullptr, *flagBtn = nullptr;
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
    Timer::setMicProfile(builtMode == AppMode::COUNTER ? Timer::MicProfile::COUNTER : Timer::MicProfile::LIVE);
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

// One entry per home-screen button, in screen order. A row with only a title (no go) starts a new heading.
// BIG tiles take the full width, MID tiles two per row, SMALL ones three per row. To add a section, add a row.
enum TileSize : uint8_t { HEAD, BIG, MID, SMALL };
struct HomeItem {
    TileSize size;
    const char *icon, *title, *sub;
    void (*go)();
    int (*badge)();  // a count shown on the tile, 0 = none
};
static int openIssues() {
    int n = 0;
    for (auto &i : Kit::issues()) n += !i.done;
    return n;
}
static int flaggedSupplies() { return (int)Kit::restockList().size(); }
static const HomeItem HOME_ITEMS[] = {
    {HEAD, nullptr, "AT THE LINE", nullptr, nullptr, nullptr},
    {BIG, LV_SYMBOL_BELL, "Timers", nullptr /* the current timer */, [] { setMode(lastTimerMode()); }, nullptr},
    {BIG, LV_SYMBOL_LOOP, "Shots counted", "Every shot, with a goal and pace", [] { setMode(AppMode::COUNTER); },
     nullptr},
    {BIG, LV_SYMBOL_LIST, "Drills", "40 pistol and rifle lessons", [] { setMode(AppMode::DRILLS); }, nullptr},
    {BIG, LV_SYMBOL_IMAGE, "Shot Scan", "Score paper targets", KitUI::shotScan, nullptr},
    {BIG, LV_SYMBOL_EDIT, "Logbook", "Saved sessions: score, kit, notes", KitUI::logbook, nullptr},
    {HEAD, nullptr, "RANGE KIT", nullptr, nullptr, nullptr},
    {MID, LV_SYMBOL_WARNING, "Fix later", "Gear problems", KitUI::issues, openIssues},
    {MID, LV_SYMBOL_EDIT, "Scorecard", "Posted results", KitUI::scorecard, nullptr},
    {MID, LV_SYMBOL_DIRECTORY, "Pack list", "Pack, pack up", KitUI::pack, nullptr},
    {MID, LV_SYMBOL_CHARGE, "Supplies", "Restock, charge", KitUI::supplies, flaggedSupplies},
    {HEAD, nullptr, "GUN SAFE", nullptr, nullptr, nullptr},
    {MID, LV_SYMBOL_DRIVE, "Inventory", "Firearms, gear", KitUI::safeInventory, nullptr},
    {MID, LV_SYMBOL_COPY, "Kits", "Gun + gear", KitUI::safeKits, nullptr},
    {MID, LV_SYMBOL_GPS, "Ammo", "On hand", KitUI::safeAmmo, [] { return Safe::lowAmmoCount(); }},
    {MID, LV_SYMBOL_REFRESH, "Service", "What's due", KitUI::safeMaintenance,
     [] { return Safe::dueCount(Safe::Due::SOON); }},
    {HEAD, nullptr, "", nullptr, nullptr, nullptr},
    {SMALL, LV_SYMBOL_FILE, "History", nullptr, [] { showPage(PAGE_HISTORY); }, nullptr},
    {SMALL, LV_SYMBOL_SETTINGS, "Settings", nullptr, [] { showPage(PAGE_SETTINGS); }, nullptr},
    {SMALL, LV_SYMBOL_WIFI, "Phone", nullptr, [] { PhoneLink::open(); }, nullptr},
};
static constexpr int N_HOME = sizeof(HOME_ITEMS) / sizeof(HOME_ITEMS[0]);
static lv_obj_t *homeBadges[N_HOME];
static lv_obj_t *homeGear = nullptr;
static uint32_t homeKitVer = 0;

static String timerSub() {
    return String("Last used: ") + appModeLabel(lastTimerMode());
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

static void updateHomeKit() {
    homeKitVer = Kit::version() + Safe::version() + Scan::version() + Logbook::version();
    for (int i = 0; i < N_HOME; i++) {
        if (!homeBadges[i] || !HOME_ITEMS[i].badge) continue;
        int n = HOME_ITEMS[i].badge();
        lv_label_set_text(homeBadges[i], String(n).c_str());
        if (n) lv_obj_remove_flag(homeBadges[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(homeBadges[i], LV_OBJ_FLAG_HIDDEN);
    }
    if (homeGear) lv_label_set_text(homeGear, ("Gear: " + Kit::profileName(Kit::activeProfile()) + " " LV_SYMBOL_DOWN).c_str());
}

static void buildHome(lv_obj_t *pg) {
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_bg_opa(pg, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(pg, P.bg, 0);
    memset(homeBadges, 0, sizeof homeBadges);

    // Header: title on the left, battery on the right, then the gear profile.
    lv_obj_t *hd = row(pg, 50);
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
    lv_obj_t *gr = row(pg, 28);
    lv_obj_set_width(gr, LV_PCT(100));
    lv_obj_set_style_pad_hor(gr, 16, 0);
    lv_obj_t *bar = plain(gr);
    lv_obj_set_size(bar, 56, 4);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bar, P.primary, 0);
    lv_obj_set_style_radius(bar, 2, 0);
    lv_obj_t *sp = plain(gr);
    lv_obj_set_height(sp, 1);
    lv_obj_set_flex_grow(sp, 1);
    homeGear = label(gr, "", &font_ui_14, P.onBg);
    lv_obj_set_style_bg_opa(homeGear, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(homeGear, P.surface, 0);
    lv_obj_set_style_radius(homeGear, 12, 0);
    lv_obj_set_style_pad_hor(homeGear, 10, 0);
    lv_obj_set_style_pad_ver(homeGear, 4, 0);
    lv_obj_add_flag(homeGear, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(homeGear, 8);
    on(homeGear, LV_EVENT_CLICKED, [](lv_event_t *) { KitUI::pickProfile(updateHomeKit); });

    lv_obj_t *body = scrollPage(pg);
    lv_obj_set_style_pad_top(body, 2, 0);
    lv_obj_set_style_pad_row(body, 8, 0);
    lv_obj_t *grid = nullptr;
    for (int idx = 0; idx < N_HOME; idx++) {
        const HomeItem &it = HOME_ITEMS[idx];
        if (it.size == HEAD) {
            lv_obj_t *h = label(body, it.title, &font_ui_12, P.onBgDim);
            lv_obj_set_style_text_letter_space(h, 2, 0);
            lv_obj_set_style_pad_top(h, 4, 0);
            grid = nullptr;
            continue;
        }
        lv_obj_t *c;
        if (it.size == BIG) {
            grid = nullptr;
            c = card(body);
            lv_obj_set_height(c, 64);
            lv_obj_set_style_pad_ver(c, 6, 0);
            lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_column(c, 14, 0);
            lv_obj_set_style_pad_hor(c, 14, 0);
            lv_obj_set_style_border_side(c, LV_BORDER_SIDE_LEFT, 0);
            lv_obj_set_style_border_width(c, 4, 0);
            lv_obj_set_style_border_color(c, P.primary, 0);
            iconDisc(c, it.icon, 44, &font_ui_20);
            lv_obj_t *col = column(c);
            lv_obj_set_width(col, 0);
            lv_obj_set_flex_grow(col, 1);
            lv_obj_set_style_pad_row(col, 0, 0);
            label(col, it.title, &font_ui_20, P.onBg);
            lv_obj_t *sb = label(col, it.sub ? it.sub : timerSub().c_str(), &font_ui_14, P.onBgDim);
            lv_label_set_long_mode(sb, LV_LABEL_LONG_DOT);
            lv_obj_set_size(sb, LV_PCT(100), lv_font_get_line_height(&font_ui_14));
            label(c, LV_SYMBOL_RIGHT, &font_ui_16, P.onBgDim);
        } else {
            if (!grid) {
                grid = row(body);
                lv_obj_set_width(grid, LV_PCT(100));
                lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
                lv_obj_set_style_pad_column(grid, 10, 0);
                lv_obj_set_style_pad_row(grid, 8, 0);
            }
            c = card(grid);
            if (it.size == MID) {
                lv_obj_set_size(c, 143, 62);
                lv_obj_set_style_pad_ver(c, 6, 0);
                lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
                lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
                lv_obj_set_style_pad_column(c, 10, 0);
                label(c, it.icon, &font_ui_24, P.primary);
                lv_obj_t *col = column(c);
                lv_obj_set_width(col, 0);
                lv_obj_set_flex_grow(col, 1);
                lv_obj_set_style_pad_row(col, 0, 0);
                label(col, it.title, &font_ui_16, P.onBg);
                lv_obj_t *sb = label(col, it.sub, &font_ui_12, P.onBgDim);
                lv_label_set_long_mode(sb, LV_LABEL_LONG_DOT);
                lv_obj_set_size(sb, LV_PCT(100), lv_font_get_line_height(&font_ui_12));
            } else {
                lv_obj_set_size(c, 92, 62);
                lv_obj_set_style_pad_ver(c, 4, 0);
                lv_obj_set_style_pad_row(c, 2, 0);
                lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
                label(c, it.icon, &font_ui_24, P.primary);
                label(c, it.title, &font_ui_14, P.onBg);
            }
            if (it.badge) {
                lv_obj_t *bd = label(c, "", &font_ui_12, P.onPrimary);
                lv_obj_add_flag(bd, LV_OBJ_FLAG_IGNORE_LAYOUT);
                lv_obj_set_style_bg_opa(bd, LV_OPA_COVER, 0);
                lv_obj_set_style_bg_color(bd, P.primary, 0);
                lv_obj_set_style_radius(bd, 9, 0);
                lv_obj_set_style_pad_hor(bd, 6, 0);
                lv_obj_set_style_pad_ver(bd, 1, 0);
                lv_obj_align(bd, LV_ALIGN_TOP_RIGHT, 6, -6);
                homeBadges[idx] = bd;
            }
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
    updateHomeKit();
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
    lv_obj_set_size(tabs[PAGE_MODE], 92, 40);
    flagBtn = button(bar, LV_SYMBOL_WARNING, P.surface, P.primary, &font_ui_20, [] {
        if (!busy()) KitUI::flag();
    });
    lv_obj_set_size(flagBtn, 42, 40);
    tabs[PAGE_HISTORY] = button(bar, LV_SYMBOL_FILE, P.surface, P.onBg, &font_ui_20, [] {
        if (!busy()) showPage(PAGE_HISTORY);
    });
    lv_obj_set_size(tabs[PAGE_HISTORY], 42, 40);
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
        Safe::countString(x);
        if (x.isPractical()) Review::open(x, true);
    });
    buildAll();
    if (S().introAnim) Intro::play();
    if (Kit::lastCrash().length()) {  // after the intro: first sentence only, the details are in the phone app
        lv_timer_t *t = lv_timer_create(
            [](lv_timer_t *) {
                String c = Kit::lastCrash();
                int dot = c.indexOf('.');
                toast((dot > 0 ? c.substring(0, dot + 1) : c).c_str());
            },
            S().introAnim ? 5200 : 800, nullptr);
        lv_timer_set_repeat_count(t, 1);
    }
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
    if (page == PAGE_HOME && Kit::version() + Safe::version() + Scan::version() + Logbook::version() != homeKitVer) updateHomeKit();
    static bool wasBusy = false;
    bool b = busy();
    if (b != wasBusy) {
        for (lv_obj_t *t : {tabs[0], tabs[1], tabs[2], homeBtn, flagBtn}) {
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
