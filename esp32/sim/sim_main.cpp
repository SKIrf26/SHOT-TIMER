// Host simulator: renders the real UI code to PNG screenshots, driven by a scripted set of taps.
// Build and run with sim/run.sh. Nothing here is part of the firmware.
#include <lvgl.h>

#include <functional>
#include <string>

#include "sim.h"
#include "board.h"
#include "logbook.h"
#include "storage.h"
#include "ui.h"
#include "ui_pages.h"
#include "drills.h"
#include "intro.h"

static const int W = 320, H = 480;
static uint16_t fb[W * H];
static int16_t tx, ty;
static bool tdown = false;
static std::string outDir = "shots";

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
    uint16_t *p = (uint16_t *)px;
    for (int y = a->y1; y <= a->y2; y++)
        for (int x = a->x1; x <= a->x2; x++) fb[y * W + x] = *p++;
    lv_display_flush_ready(d);
}

static void readTouch(lv_indev_t *, lv_indev_data_t *data) {
    data->point.x = tx;
    data->point.y = ty;
    data->state = tdown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void pump(int ms = 300) {
    for (int t = 0; t < ms; t += 10) {
        simClockOffset += 10;
        UI::tick();
        lv_timer_handler();
    }
}

static void shotNow(const char *name);
static void shot(const char *name) {
    pump(400);
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    shotNow(name);
}
static void shotNow(const char *name) {
    std::string path = outDir + "/" + name + ".ppm";
    FILE *f = fopen(path.c_str(), "wb");
    fprintf(f, "P6 %d %d 255\n", W, H);
    for (int i = 0; i < W * H; i++) {
        uint16_t c = fb[i];
        uint8_t rgb[3] = {(uint8_t)(((c >> 11) & 0x1F) * 255 / 31), (uint8_t)(((c >> 5) & 0x3F) * 255 / 63),
                          (uint8_t)((c & 0x1F) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("shot %s\n", name);
}

static void tap(int x, int y, int holdMs = 60) {
    tx = x;
    ty = y;
    tdown = true;
    pump(holdMs);
    tdown = false;
    pump(200);
}

static void swipe(int x0, int y0, int x1, int y1) {
    tx = x0;
    ty = y0;
    tdown = true;
    pump(40);
    for (int i = 1; i <= 10; i++) {
        tx = x0 + (x1 - x0) * i / 10;
        ty = y0 + (y1 - y0) * i / 10;
        pump(10);
    }
    tdown = false;
    pump(300);
}

static lv_obj_t *found;
static void findText(lv_obj_t *o, const char *text) {
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
    if (lv_obj_check_type(o, &lv_label_class) && strstr(lv_label_get_text(o), text)) found = o;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) findText(lv_obj_get_child(o, i), text);
}

static bool tapText(const char *text) {
    found = nullptr;
    findText(lv_screen_active(), text);
    findText(lv_layer_top(), text);
    if (!found) {
        printf("!! text not found: %s\n", text);
        return false;
    }
    lv_obj_scroll_to_view_recursive(found, LV_ANIM_OFF);
    pump(50);
    lv_area_t a;
    lv_obj_get_coords(found, &a);
    tap((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
    return true;
}

static void resetTimer() {
    uint32_t v = sim.timer.version, sv = sim.timer.shotsVersion;
    sim.timer = TimerState();
    sim.timer.version = v + 1;
    sim.timer.shotsVersion = sv + 1;
}

static void back() {
    if (UI::overlayOpen()) UI::closeOverlay();
    pump();
}

static void scrollDown(int px = 300) { swipe(160, 400, 160, 400 - px); }

static ShotString practical(const char *disc, const char *stage, double t, int a, int c, int d, int m) {
    ShotString s;
    s.id = newId();
    s.number = ++sim.counter;
    s.createdAt = 1764800000000LL + sim.counter * 600000;
    s.discipline = disc;
    s.stageName = stage;
    s.matchName = "December club match";
    s.division = "Carry Optics";
    for (int i = 0; i < a + c + d + m; i++) s.shots.push_back({0.9 + i * (t - 0.9) / (a + c + d + m - 1), -6});
    s.hitA = a, s.hitC = c, s.hitD = d, s.miss = m;
    s.scored = true;
    s.applyComstock();
    return s;
}

#include <ArduinoJson.h>
#include "drill_art.h"
#include "kit.h"
#include "ui_pages.h"
static void dumpDrills(const char *path) {
    JsonDocument d;
    JsonArray arr = d.to<JsonArray>();
    for (int k = 0; k < 2; k++) {
        DrillKind kind = (DrillKind)k;
        int n;
        const Drill *list = Drills::list(kind, n);
        for (int i = 0; i < n; i++) {
            const Drill &x = list[i];
            JsonObject o = arr.add<JsonObject>();
            o["k"] = k == 0 ? "pistol" : "rifle";
            o["n"] = x.name; o["s"] = x.summary; o["dist"] = x.distance; o["tgt"] = x.target; o["rds"] = x.rounds;
            o["start"] = x.start; o["par"] = x.par; o["goal"] = x.goal; o["tip"] = x.tip; o["tipArt"] = (int)ART_TIP;
            o["v"] = Drills::videoUrl(kind, x).c_str();
            JsonArray st = o["steps"].to<JsonArray>();
            JsonArray art = o["art"].to<JsonArray>();
            art.add(Drills::art(kind, i, 0));
            for (int s = 0; s < 7 && x.steps[s]; s++) { st.add(x.steps[s]); art.add(Drills::art(kind, i, s + 1)); }
        }
    }
    std::string out;
    serializeJson(d, out);
    FILE *f = fopen(path, "w");
    fwrite(out.c_str(), 1, out.size(), f);
    fclose(f);
}

int main(int argc, char **argv) {
    if (argc > 2 && !strcmp(argv[1], "--drills-json")) {
        dumpDrills(argv[2]);
        return 0;
    }
    if (argc > 1) outDir = argv[1];
    lv_init();
    lv_tick_set_cb(millis);
    lv_display_t *disp = lv_display_create(W, H);
    static uint16_t buf[W * 40];
    lv_display_set_buffers(disp, buf, nullptr, sizeof buf, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush);
    lv_indev_t *in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, readTouch);
    lv_indev_set_long_press_time(in, 600);

    // Some history first.
    Storage::save(practical("uspsa", "Stage 1", 18.42, 20, 6, 1, 1));
    Storage::save(practical("uspsa", "Stage 2", 11.07, 14, 2, 0, 0));
    {
        ShotString s;
        s.id = newId();
        s.number = ++sim.counter;
        s.createdAt = 1764850000000LL;
        s.shots = {{1.32, -5}, {1.58, -6}, {1.83, -6}, {2.09, -7}, {2.35, -6}, {2.61, -6}};
        s.parTimesSec = {2.5f};
        Storage::save(s);
    }

    // Range kit sample data
    Kit::begin();
    {
        Safe::begin();
        Safe::Item g;
        g.kind = Safe::Kind::FIREARM;
        g.name = "Glock 34";
        g.make = "Glock";
        g.model = "34 Gen5 MOS";
        g.serial = "BXRT112";
        g.caliber = "9mm";
        g.rounds = 0;
        uint32_t glock = Safe::addItem(g);
        g.name = "AR-15 16\"";
        g.make = "BCM";
        g.model = "RECCE-16";
        g.serial = "";
        g.caliber = "5.56";
        uint32_t ar = Safe::addItem(g);
        Safe::Item a;
        a.kind = Safe::Kind::ACCESSORY;
        a.name = "RMR Type 2";
        a.make = "Trijicon";
        uint32_t rmr = Safe::addItem(a);
        a.name = "Streamlight TLR-1";
        a.make = "Streamlight";
        uint32_t tlr = Safe::addItem(a);
        a.kind = Safe::Kind::GEAR;
        a.name = "Kydex holster";
        a.make = "";
        uint32_t hol = Safe::addItem(a);
        uint32_t nine = Safe::addAmmo({0, "9mm", "124 gr FMJ, S&B", 1850, 500});
        Safe::addAmmo({0, "5.56", "55 gr M193", 320, 500});
        Safe::addAmmo({0, ".22 LR", "CCI Mini-Mag", 2400, 0});
        Safe::saveKit({0, "Carry Optics", glock, {rmr, tlr, hol}, nine});
        Safe::saveKit({0, "Rifle", ar, {}, 0});
        Safe::addRounds(glock, 2950);
        Safe::addRounds(rmr, 2950);
        Safe::addRounds(ar, 410);
        for (auto &t : Safe::tasks()) {
            Safe::Task x = t;
            if (x.item == glock && x.name == "Clean") x.lastRounds = 2550;
            else if (x.item == glock && x.name == "Lubricate") x.lastRounds = 2900, x.lastAt -= 26LL * 86400000;
            else if (x.item == glock) x.lastRounds = 0;
            else x.lastRounds = 0, x.lastAt -= 40LL * 86400000;
            Safe::updateTask(x);
        }
        Safe::Task bt;
        bt.item = rmr;
        bt.name = "Battery";
        bt.everyDays = 365;
        bt.lastAt = Board::nowMs() - 120LL * 86400000;
        Safe::addTask(bt);
        Safe::addLog(glock, "Replaced recoil spring");
        Safe::addLog(ar, "Clean");
    }
    Kit::addIssue("Mag 3", "Failed to lock the slide back twice.");
    Kit::addIssue("Optic", "");
    Kit::setIssueVoice(Kit::issues().front().id, true);
    for (auto &x : Kit::supplies())
        if (x.name == "Pasters" || x.name == "Camera") Kit::toggleSupply(x.id);
    {
        int i = 0;
        for (auto &p : Kit::pack())
            if (Kit::packApplies(p) && i++ < 9) Kit::setPackState(p.id, Kit::PackState::PACKED);
    }
    {
        const auto &ss = Storage::strings();
        for (auto &x : ss)
            if (x.stageName == "Stage 1") {
                Kit::Score sc;
                sc.stringId = x.id;
                sc.state = Kit::ScoreState::POSTED;
                sc.hf = 4.8211f;
                sc.points = 92.45f;
                sc.place = 3;
                Kit::setScore(sc);
            } else if (x.stageName == "Stage 2") {
                Kit::Score sc;
                sc.stringId = x.id;
                sc.state = Kit::ScoreState::PENDING;
                Kit::setScore(sc);
            }
    }

    const char *only = argc > 2 ? argv[2] : nullptr;
    UI::begin(disp);
    if (only && !strcmp(only, "intro")) {
        uint32_t start = millis();
        int frames[] = {300, 800, 1250, 1700, 1980, 2060, 2250, 2600, 3000, 3800};
        for (int f : frames) {
            while (millis() - start < (uint32_t)f) pump(10);
            char n[32];
            snprintf(n, sizeof n, "intro_%04d", f);
            lv_refr_now(nullptr);
            shotNow(n);
        }
        return 0;
    }
    Intro::skip();
    pump(800);
    auto want = [&](const char *n) { return !only || strstr(n, only); };

    // ---- home screen, then into the timer
    if (want("home")) shot("00_home");
    if (only && want("safe")) {  // scrolls the home screen, so only on its own
        scrollDown();
        shot("70_safe_home");
    }
    tapText("Timers");
    pump(300);

    // ---- shot timer
    if (want("timer")) {
        shot("01_timer_idle");
        Timer::start();
        sim.timer.phase = Phase::RUNNING;
        sim.timer.elapsedSec = 1.87;
        sim.timer.levelDb = -30;
        sim.timer.shots = {{1.32, -5}, {1.58, -6}};
        sim.timer.shotsVersion++;
        sim.timer.version++;
        shot("02_timer_running");
        simFinishString({1.32, 1.58, 1.83, 2.09, 2.35, 2.61}, StartMode::RANDOM);
        shot("03_timer_done");
        tapText("Review");
        shot("04_review");
        scrollDown();
        shot("05_review_scrolled");
        back();
    }
    if (want("mode")) {
        tapText("Timer");
        shot("06_mode_menu");
        scrollDown();
        shot("07_mode_menu_scrolled");
        back();
    }
    if (want("history")) {
        tapText("History");
        shot("08_history");
        tapText("Stage 1");
        shot("09_review_uspsa");
        scrollDown();
        shot("10_review_uspsa_scrolled");
        back();
        tapText("Wi-Fi");
        shot("11_history_wifi");
        tapText("Wi-Fi");
        sim.wifi = false;
    }
    if (want("settings")) {
        tapText(LV_SYMBOL_SETTINGS);
        shot("12_settings");
        const char *subs[] = {"Mode & match", "Start signal", "Mic profiles", "Stopping", "Beep", "Display",
                              "Clock"};
        int i = 13;
        for (const char *s : subs) {
            if (!tapText(s)) continue;
            char n[64];
            snprintf(n, sizeof n, "%02d_settings_%d", i++, i - 13);
            shot(n);
            scrollDown(320);
            snprintf(n, sizeof n, "%02d_settings_%d_scrolled", i++, i - 14);
            shot(n);
            back();
        }
    }
    if (want("phone")) {
        tapText(LV_SYMBOL_SETTINGS);
        tapText("Phone link");
        shot("27_phone_off");
        scrollDown(300);
        shot("27b_phone_off_scrolled");
        tapText("Join my phone's hotspot");
        pump(600);
        shot("28_phone_joined");
        tapText("Turn off phone link");
        pump(600);
        tapText("Start the timer's Wi-Fi");
        pump(600);
        shot("29_phone_ap");
        tapText("Turn off phone link");
        back();
    }
    if (want("counter")) {
        UI::setMode(AppMode::COUNTER);
        pump(500);
        for (int k = 0; k < 37; k++) simShot(-6);
        shot("30_counter");
    }
    if (want("uspsa")) {
        resetTimer();
        UI::setMode(AppMode::USPSA);
        pump(500);
        shot("31_uspsa_idle");
        simFinishString({1.1, 1.4, 1.7, 2.4, 2.7, 3.3, 3.6, 4.4}, StartMode::RANDOM);
        shot("32_uspsa_score");
        scrollDown();
        shot("33_uspsa_score_scrolled");
        back();
    }
    if (want("issf")) {
        UI::setMode(AppMode::ISSF);
        pump(500);
        shot("34_issf_idle");
        tapText("START");
        pump(200);
        shot("35_issf_load");
    }
    if (want("drills")) {
        resetTimer();
        UI::setMode(AppMode::DRILLS);
        pump(500);
        shot("40_drills_pistol");
        tapText("Rifle");
        pump(300);
        shot("41_drills_rifle");
        tapText("Pistol");
        pump(300);
        tapText("El Presidente");
        shot("42_lesson_overview");
        scrollDown(200);
        shot("42b_lesson_overview_scrolled");
        tapText(LV_SYMBOL_RIGHT);
        shot("43_lesson_step1");
        swipe(260, 200, 60, 200);
        shot("44_lesson_step2_swiped");
        for (int k = 0; k < 5; k++) tapText(LV_SYMBOL_RIGHT);
        shot("45_lesson_tip");
        tapText("Run");
        pump(500);
        shot("46_drill_runner");
        simFinishString({1.92, 2.2, 2.55, 2.81, 3.2, 3.45, 5.9, 6.2, 6.5, 6.8, 7.1, 7.4}, StartMode::RANDOM);
        shot("47_drill_done");
    }
    if (want("mic")) {
        tapText(LV_SYMBOL_SETTINGS);
        tapText("Mic profiles");
        pump(200);
        shot("60_mic_live");
        tapText("Voice");
        pump(300);
        shot("61_mic_voice");
        UI::closeOverlay();
        pump(200);
    }
    if (want("kit")) {
        resetTimer();
        KitUI::flag();
        pump(200);
        shot("50_kit_flag");
        tapText("Mag");
        pump(200);
        shot("51_kit_flagged");
        UI::closeOverlay();
        KitUI::issues();
        pump(200);
        shot("52_kit_issues");
        UI::closeOverlay();
        KitUI::supplies();
        pump(200);
        shot("53_kit_supplies");
        scrollDown();
        shot("54_kit_supplies_scrolled");
        UI::closeOverlay();
        KitUI::pack();
        pump(200);
        shot("55_kit_pack");
        tapText("Pack-up");
        pump(200);
        shot("56_kit_packup");
        UI::closeOverlay();
        KitUI::scorecard();
        pump(200);
        shot("57_kit_scorecard");
        tapText("Stage 2");
        pump(200);
        shot("58_kit_score_edit");
        UI::closeOverlay();
        pump(200);
    }
    if (want("log")) {
        resetTimer();
        ShotString x;
        x.id = "logdemo";
        x.createdAt = Board::nowMs();
        x.stageName = "Bill Drill";
        x.discipline = "timer";
        x.number = 42;
        for (float t : {1.21f, 1.48f, 1.73f, 1.99f, 2.24f, 2.51f}) {
            Shot sh;
            sh.timeSec = t;
            x.shots.push_back(sh);
        }
        Storage::save(x);
        KitUI::saveSession(x);
        pump(200);
        shot("90_log_save");
        Logbook::Entry e = Logbook::draft(x);
        e.hasScore = true;
        e.score = 58;
        e.note = "Clean draw, last two pulled low.";
        Logbook::save(e);
        UI::closeOverlay();
        KitUI::logbook();
        pump(200);
        shot("91_log_list");
        UI::closeOverlay();
        pump(200);
    }
    if (want("scan")) {
        resetTimer();
        KitUI::shotScan();
        pump(200);
        shot("80_scan_list");
        tapText("Tuesday 25 m");
        pump(200);
        shot("81_scan_detail");
        scrollDown();
        shot("82_scan_detail_scrolled");
        UI::closeOverlay();
        pump(200);
        UI::closeOverlay();
        pump(200);
    }
    if (want("safe")) {
        resetTimer();
        KitUI::safeInventory();
        pump(200);
        shot("71_safe_inventory");
        tapText("Glock 34");
        pump(200);
        shot("72_safe_item");
        scrollDown();
        shot("73_safe_item_scrolled");
        UI::closeOverlay();
        pump(200);
        shot("74_safe_back");
        UI::closeOverlay();
        KitUI::safeKits();
        pump(200);
        shot("75_safe_kits");
        tapText("Carry Optics");
        pump(200);
        shot("76_safe_kit_edit");
        UI::closeOverlay();
        pump(200);
        UI::closeOverlay();
        KitUI::safeAmmo();
        pump(200);
        shot("77_safe_ammo");
        UI::closeOverlay();
        KitUI::safeMaintenance();
        pump(200);
        shot("78_safe_maint");
        scrollDown();
        shot("79_safe_maint_scrolled");
        UI::closeOverlay();
        pump(200);
    }
    if (only && want("cards")) {  // every card of every drill: run.sh cards
        resetTimer();
        UI::setMode(AppMode::DRILLS);
        pump(300);
        for (int k = 0; k < 2; k++) {
            int n;
            const Drill *ds = Drills::list((DrillKind)k, n);
            tapText(k == 0 ? "Pistol" : "Rifle");
            pump(200);
            for (int i = 0; i < n; i++) {
                tapText(ds[i].name);
                int cards = 2;
                while (cards < 9 && ds[i].steps[cards - 2]) cards++;
                for (int c = 0; c < cards; c++) {
                    char nm[64];
                    snprintf(nm, sizeof nm, "card_%c%02d_%d", k ? 'r' : 'p', i + 1, c);
                    shot(nm);
                    if (c < cards - 1) tapText(LV_SYMBOL_RIGHT);
                }
                back();
            }
        }
    }
    return 0;
}
