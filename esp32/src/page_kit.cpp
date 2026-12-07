// Range kit screens: Fix later, Supplies & batteries, Pack list, Scorecard and the gear profile picker.
// Each is a full-screen overlay that redraws itself when the data changes (also from the phone app).
#include "kit.h"
#include "logbook.h"
#include "scan.h"
#include "storage.h"
#include "timer.h"
#include "ui_pages.h"

namespace KitUI {
using namespace UI;

// ------------------------------------------------------------------ shared plumbing

namespace Flag {
extern lv_obj_t *recBtn;
}

static lv_obj_t *body = nullptr;
static void (*fillFn)() = nullptr;
static lv_timer_t *poll = nullptr;
static uint32_t shownVer = 0;

static uint32_t dataVersion() { return Kit::version() + Safe::version() + Scan::version() + Logbook::version(); }

static void stopPoll() {
    if (poll) lv_timer_delete(poll);
    poll = nullptr;
    body = nullptr;
    fillFn = nullptr;
    Kit::stopPlaying();
    if (Kit::recording()) Kit::stopRecording();
}

static void refill() {
    if (!body || !fillFn) return;
    int32_t y = lv_obj_get_scroll_y(body);
    lv_obj_clean(body);
    shownVer = dataVersion();
    fillFn();
    finishScrollPage(body);
    lv_obj_update_layout(body);
    lv_obj_scroll_to_y(body, y, LV_ANIM_OFF);
}
static void later() { lv_async_call([](void *) { refill(); }, nullptr); }

// Opening a screen from another one replaces it. A screen with a back target goes there when it is closed with
// its back button, but not when another screen replaces it.
static bool forwarding = false;
static lv_obj_t *ovl(const char *title, std::function<void()> onClose, lv_obj_t **header = nullptr) {
    forwarding = true;
    lv_obj_t *b = openOverlay(title, onClose, header);
    forwarding = false;
    return b;
}
static void goBack(void (*back)()) {
    if (back && !forwarding) lv_async_call([](void *p) { ((void (*)())p)(); }, (void *)back);
}

static lv_obj_t *openPage(const char *title, void (*fill)(), lv_obj_t **header = nullptr, void (*back)() = nullptr) {
    body = ovl(
        title,
        [back] {
            stopPoll();
            goBack(back);
        },
        header);
    fillFn = fill;
    refill();
    poll = lv_timer_create(
        [](lv_timer_t *) {
            static int lastState = 0;
            int st = Kit::recording() ? 1 : Kit::savingVoice() ? 2 : Kit::playing() ? 3 : 0;
            if (dataVersion() != shownVer || st != lastState) {
                lastState = st;
                refill();
                return;
            }
            lastState = st;
            if (Flag::recBtn && Kit::recording()) {
                String t = String(LV_SYMBOL_STOP "  Stop recording  ") + (Kit::recordingMs() / 1000) + " / 20 s";
                lv_label_set_text(buttonLabel(Flag::recBtn), t.c_str());
            }
        },
        400, nullptr);
    return body;
}

// A sheet that slides up over the current screen: a dimmed backdrop and a card with a title.
static lv_obj_t *sheetBg = nullptr;
static void closeSheet() {
    if (sheetBg) lv_obj_delete_async(sheetBg);
    sheetBg = nullptr;
}
static lv_obj_t *openSheet(const char *title) {
    closeSheet();
    sheetBg = lv_obj_create(lv_layer_top());
    lv_obj_set_size(sheetBg, 320, 480);
    lv_obj_set_style_radius(sheetBg, 0, 0);
    lv_obj_set_style_border_width(sheetBg, 0, 0);
    lv_obj_set_style_bg_color(sheetBg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(sheetBg, LV_OPA_50, 0);
    lv_obj_set_style_pad_all(sheetBg, 0, 0);
    lv_obj_remove_flag(sheetBg, LV_OBJ_FLAG_SCROLLABLE);
    on(sheetBg, LV_EVENT_CLICKED, [](lv_event_t *e) {
        if (lv_event_get_target(e) == sheetBg) closeSheet();
    });
    lv_obj_t *c = card(sheetBg);
    lv_obj_set_width(c, 320);
    lv_obj_set_style_radius(c, 14, 0);
    lv_obj_set_style_pad_all(c, 14, 0);
    lv_obj_set_style_pad_row(c, 8, 0);
    lv_obj_align(c, LV_ALIGN_BOTTOM_MID, 0, 10);
    lv_obj_set_style_pad_bottom(c, 24, 0);
    wrapLabel(c, title, &font_ui_20, P.onBg);
    return c;
}
static lv_obj_t *sheetButton(lv_obj_t *sheet, const char *text, lv_color_t bg, lv_color_t fg, std::function<void()> fn) {
    lv_obj_t *b = button(sheet, text, bg, fg, &font_ui_16, [fn] {
        closeSheet();
        fn();
    });
    lv_obj_set_size(b, LV_PCT(100), 46);
    return b;
}

static lv_obj_t *wide(lv_obj_t *parent, const char *t, lv_color_t bg, lv_color_t fg, std::function<void()> fn, int h = 48) {
    lv_obj_t *b = button(parent, t, bg, fg, &font_ui_16, fn);
    lv_obj_set_size(b, LV_PCT(100), h);
    return b;
}

// A small rounded tag.
static lv_obj_t *chip(lv_obj_t *parent, const char *text, lv_color_t bg, lv_color_t fg) {
    lv_obj_t *l = label(parent, text, &font_ui_14, fg);
    lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(l, bg, 0);
    lv_obj_set_style_radius(l, 12, 0);
    lv_obj_set_style_pad_hor(l, 10, 0);
    lv_obj_set_style_pad_ver(l, 4, 0);
    return l;
}

// A tappable card row: children don't eat the tap.
static lv_obj_t *tapCard(lv_obj_t *parent, std::function<void()> fn, std::function<void()> longFn = nullptr) {
    lv_obj_t *c = card(parent);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(c, P.surfaceVar, LV_STATE_PRESSED);
    on(c, LV_EVENT_SHORT_CLICKED, [fn](lv_event_t *) {
        lv_async_call(
            [](void *p) {
                auto *f = (std::function<void()> *)p;
                (*f)();
                delete f;
            },
            new std::function<void()>(fn));
    });
    if (longFn) on(c, LV_EVENT_LONG_PRESSED, [longFn](lv_event_t *) { longFn(); });
    return c;
}
static void noTaps(lv_obj_t *o) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *ch = lv_obj_get_child(o, i);
        if (!lv_obj_check_type(ch, &lv_button_class)) lv_obj_remove_flag(ch, LV_OBJ_FLAG_CLICKABLE);
        noTaps(ch);
    }
}

static lv_obj_t *seg(lv_obj_t *parent, const char *a, const char *b, int sel, void (*pick)(int)) {
    lv_obj_t *r = row(parent, 44);
    lv_obj_set_width(r, LV_PCT(100));
    lv_obj_set_style_pad_column(r, 6, 0);
    for (int i = 0; i < 2; i++) {
        lv_obj_t *x = button(r, i ? b : a, i == sel ? P.primary : P.surface, i == sel ? P.onPrimary : P.onBg,
                             &font_ui_16, [pick, i] { pick(i); });
        lv_obj_set_height(x, 42);
        lv_obj_set_flex_grow(x, 1);
    }
    return r;
}

static String dateShort(int64_t ms) {
    if (!ms) return "";
    String d = Fmt::date(ms);
    int c = d.indexOf(',');  // "Fri Dec 5, 2:05 PM" -> "Fri Dec 5"
    return c > 0 ? d.substring(0, c) : d;
}

// ------------------------------------------------------------------ gear profiles

void pickProfile(std::function<void()> after) {
    lv_obj_t *s = openSheet("Gear profile");
    wrapLabel(s, "Flags and the pack list use this profile.", &font_ui_14, P.onBgDim);
    for (auto &p : Kit::profiles()) {
        bool on = p.id == Kit::activeProfile();
        uint32_t id = p.id;
        sheetButton(s, (String(on ? LV_SYMBOL_OK "  " : "") + p.name).c_str(), on ? P.primary : P.surfaceVar,
                    on ? P.onPrimary : P.onBg, [id, after] {
                        Kit::selectProfile(id);
                        if (after) after();
                    });
    }
    wrapLabel(s, "Add, rename and remove profiles in the phone app.", &font_ui_12, P.onBgDim);
}

// ------------------------------------------------------------------ fix this later

namespace Flag {
static int number = 0;
static uint32_t lastId = 0;
lv_obj_t *recBtn = nullptr;
static String note;
static const char *ITEMS[] = {"Mag", "Optic", "Light", "Holster", "Firearm", "Ammo", "Battery", "Other"};

static void fill();
static void openFlag() { openPage("Fix this later", fill); }

static void fill() {
    recBtn = nullptr;
    String sid;
    String stage = Kit::currentStage(&sid);
    String ctx = (stage.length() ? stage : String("No recent string")) + "  " "\xC2\xB7" "  " +
                 Kit::profileName(Kit::activeProfile());
    lv_obj_t *c = tapCard(body, [] { pickProfile(later); });
    lv_obj_t *r = row(c);
    label(r, LV_SYMBOL_WARNING, &font_ui_20, P.primary);
    lv_obj_t *t = label(r, ctx.c_str(), &font_ui_16, P.onBg);
    lv_obj_set_flex_grow(t, 1);
    label(r, LV_SYMBOL_DOWN, &font_ui_14, P.onBgDim);
    noTaps(c);

    if (lastId) {
        const Kit::Issue *is = nullptr;
        for (auto &x : Kit::issues())
            if (x.id == lastId) is = &x;
        if (is) {
            lv_obj_t *k = card(body);
            lv_obj_set_style_border_width(k, 2, 0);
            lv_obj_set_style_border_color(k, P.primary, 0);
            label(k, (String(LV_SYMBOL_OK "  Flagged: ") + is->item).c_str(), &font_ui_20, P.onBg);
            wrapLabel(k, "Add a voice note or a few words if you like. It's saved already.", &font_ui_14, P.onBgDim);
            uint32_t id = lastId;
            if (Kit::recording()) {
                recBtn = wide(k, LV_SYMBOL_STOP "  Stop recording", P.stop, lv_color_white(), [] {
                    Kit::stopRecording();
                    later();
                });
            } else if (Kit::savingVoice()) {
                wrapLabel(k, "Saving the voice note...", &font_ui_16, P.onBgDim);
            } else {
                wide(k, is->voice ? LV_SYMBOL_AUDIO "  Record again" : LV_SYMBOL_AUDIO "  Record a voice note",
                     P.surfaceVar, P.onBg, [id] {
                         if (!Kit::startRecording(id)) toast("Can't record right now.");
                         later();
                     });
                if (is->voice) {
                    bool on = Kit::playingId() == id;
                    wide(k, on ? LV_SYMBOL_STOP "  Stop" : LV_SYMBOL_PLAY "  Play it back", P.surfaceVar, P.onBg, [id, on] {
                        if (on) Kit::stopPlaying();
                        else Kit::play(id);
                        toast(Kit::voiceStatus().c_str());
                        later();
                    });
                }
            }
            static uint32_t noteFor = 0;
            if (noteFor != lastId) {  // keep what's typed when the page redraws
                note = is->text;
                noteFor = lastId;
            }
            textField(k, "What happened? (optional)", note, false, [](const char *t) { note = t; });
            wide(k, "Done", P.primary, P.onPrimary, [id] {
                hideKeyboard();
                if (Kit::recording()) Kit::stopRecording();
                for (auto &x : Kit::issues())
                    if (x.id == id && x.text != note) {
                        JsonDocument d;
                        d["op"] = "issue.text";
                        d["id"] = id;
                        d["text"] = note;
                        String e;
                        Kit::applyOp(d.as<JsonObjectConst>(), e);
                    }
                lastId = 0;
                lv_async_call([](void *) { closeOverlay(); }, nullptr);
            });
            wide(k, LV_SYMBOL_TRASH "  Delete this flag", P.surface, P.error, [id] {
                confirm("Delete this flag?", "Tapped the wrong thing? It will be gone from the timer and the phone app.",
                        "Delete", [id] {
                            lastId = 0;
                            Kit::removeIssue(id);
                            later();
                        });
            });
            return;
        }
        lastId = 0;
    }

    section(body, "Tap what needs fixing");
    lv_obj_t *nr = row(body, 46);
    lv_obj_set_width(nr, LV_PCT(100));
    lv_obj_t *nl = label(nr, "Number (mag 3, ...)", &font_ui_14, P.onBgDim);
    lv_obj_set_flex_grow(nl, 1);
    lv_obj_t *m = button(nr, LV_SYMBOL_MINUS, P.surfaceVar, P.onBg, &font_ui_16, [] {
        if (number > 0) number--;
        later();
    });
    lv_obj_set_size(m, 48, 40);
    label(nr, number ? String(number).c_str() : "-", &font_ui_20, P.onBg);
    lv_obj_t *pl = button(nr, LV_SYMBOL_PLUS, P.surfaceVar, P.onBg, &font_ui_16, [] {
        if (number < 99) number++;
        later();
    });
    lv_obj_set_size(pl, 48, 40);

    lv_obj_t *grid = row(body);
    lv_obj_set_width(grid, LV_PCT(100));
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_column(grid, 8, 0);
    lv_obj_set_style_pad_row(grid, 8, 0);
    for (const char *it : ITEMS) {
        lv_obj_t *b = button(grid, it, P.surface, P.onBg, &font_ui_16, [it] {
            String item = it;
            if (number) item += " " + String(number);
            lastId = Kit::addIssue(item, "");
            number = 0;
            later();
        });
        lv_obj_set_size(b, 142, 48);
    }
    wrapLabel(body, "One tap saves the flag against the stage above.", &font_ui_12, P.onBgDim);

    // The latest open flags, so a wrong one can be removed right here.
    int shown = 0, open = 0;
    for (auto &x : Kit::issues()) open += !x.done;
    if (open) section(body, "Open flags");
    for (auto &x : Kit::issues()) {
        if (x.done) continue;
        if (++shown > 5) break;
        lv_obj_t *c = card(body);
        lv_obj_set_style_pad_ver(c, 8, 0);
        lv_obj_t *r = row(c);
        lv_obj_t *col = column(r);
        lv_obj_set_flex_grow(col, 1);
        lv_obj_set_width(col, 0);
        label(col, x.item.length() ? x.item.c_str() : "Issue", &font_ui_16, P.onBg);
        String sub = x.stage;
        String d = dateShort(x.at);
        if (d.length()) sub += (sub.length() ? "  \xC2\xB7  " : "") + d;
        if (x.text.length()) sub += (sub.length() ? "  \xC2\xB7  " : "") + x.text;
        if (sub.length()) {
            lv_obj_t *sl = label(col, sub.c_str(), &font_ui_12, P.onBgDim);
            lv_label_set_long_mode(sl, LV_LABEL_LONG_DOT);
            lv_obj_set_width(sl, LV_PCT(100));
        }
        uint32_t id = x.id;
        String name = x.item;
        lv_obj_t *db = button(r, LV_SYMBOL_TRASH " Delete", P.surfaceVar, P.error, &font_ui_14, [id, name] {
            confirm("Delete this flag?", name.c_str(), "Delete", [id] {
                Kit::removeIssue(id);
                later();
            });
        });
        lv_obj_set_size(db, 96, 40);
    }
    if (open > 5)
        wide(body, (String("See all ") + open + " in Fix later").c_str(), P.surfaceVar, P.onBg,
             [] { lv_async_call([](void *) { issues(); }, nullptr); });
}
}  // namespace Flag

void flag() {
    if (Timer::state().isActive()) return;
    Flag::lastId = 0;
    Flag::number = 0;
    Flag::openFlag();
}

// ------------------------------------------------------------------ fix later list

namespace Issues {
static int tab = 0;  // 0 open, 1 fixed
static void fill() {
    int open = 0, fixed = 0;
    for (auto &i : Kit::issues()) (i.done ? fixed : open)++;
    seg(body, (String("Open (") + open + ")").c_str(), (String("Fixed (") + fixed + ")").c_str(), tab,
        [](int i) {
            tab = i;
            later();
        });
    wide(body, LV_SYMBOL_PLUS "  New flag", P.primary, P.onPrimary, [] { lv_async_call([](void *) { flag(); }, nullptr); });
    bool any = false;
    for (auto &i : Kit::issues()) {
        if (i.done != (tab == 1)) continue;
        any = true;
        lv_obj_t *c = card(body);
        lv_obj_t *r = row(c);
        lv_obj_t *t = label(r, i.item.length() ? i.item.c_str() : "Issue", &font_ui_20, P.onBg);
        lv_obj_set_flex_grow(t, 1);
        if (i.voice) label(r, LV_SYMBOL_AUDIO, &font_ui_16, P.primary);
        String sub = i.stage;
        String pn = Kit::profileName(i.profile);
        if (pn.length()) sub += (sub.length() ? "  \xC2\xB7  " : "") + pn;
        String d = dateShort(i.at);
        if (d.length()) sub += (sub.length() ? "  \xC2\xB7  " : "") + d;
        if (sub.length()) wrapLabel(c, sub.c_str(), &font_ui_14, P.onBgDim);
        if (i.text.length()) wrapLabel(c, i.text.c_str(), &font_ui_16, P.onBg);
        lv_obj_t *br = row(c, 42);
        lv_obj_set_width(br, LV_PCT(100));
        lv_obj_set_style_pad_column(br, 6, 0);
        uint32_t id = i.id;
        bool done = i.done;
        if (i.voice) {
            bool on = Kit::playingId() == id;
            lv_obj_t *pb = button(br, on ? LV_SYMBOL_STOP : LV_SYMBOL_PLAY, on ? P.primary : P.surfaceVar,
                                  on ? P.onPrimary : P.onBg, &font_ui_16, [id, on] {
                                      if (on) Kit::stopPlaying();
                                      else {
                                          Kit::play(id);
                                          toast(Kit::voiceStatus().c_str());
                                      }
                                      later();
                                  });
            lv_obj_set_size(pb, 52, 40);
        }
        lv_obj_t *fb = button(br, done ? "Reopen" : LV_SYMBOL_OK "  Fixed", done ? P.surfaceVar : P.go,
                              done ? P.onBg : lv_color_white(), &font_ui_16, [id, done] {
                                  Kit::setIssueDone(id, !done);
                                  later();
                              });
        lv_obj_set_height(fb, 40);
        lv_obj_set_flex_grow(fb, 1);
        lv_obj_t *db = button(br, LV_SYMBOL_TRASH " Delete", P.surfaceVar, P.error, &font_ui_14, [id] {
            confirm("Delete this flag?", "It will be gone from the timer and the phone app.", "Delete", [id] {
                Kit::removeIssue(id);
                later();
            });
        });
        lv_obj_set_size(db, 92, 40);
    }
    if (!any)
        wrapLabel(body, tab ? "Nothing fixed yet." : "No open items. Flag a problem with the " LV_SYMBOL_WARNING " button at the top of any timer screen.",
                  &font_ui_16, P.onBgDim);
}
}  // namespace Issues

void issues() {
    Issues::tab = 0;
    openPage("Fix later", Issues::fill);
}

// ------------------------------------------------------------------ supplies and batteries

namespace Supplies {
static String newName;
static void restockCard(lv_obj_t *parent) {
    auto list = Kit::restockList();
    lv_obj_t *c = card(parent);
    lv_obj_set_style_border_width(c, 2, 0);
    lv_obj_set_style_border_color(c, list.empty() ? P.go : P.primary, 0);
    label(c, "Before the next trip", &font_ui_16, P.primary);
    if (list.empty()) wrapLabel(c, "All stocked and charged.", &font_ui_16, P.onBg);
    for (auto &s : list) wrapLabel(c, ("\xE2\x80\xA2  " + s).c_str(), &font_ui_16, P.onBg);
}
static void group(bool battery) {
    section(body, battery ? "Charge" : "Stock");
    for (auto &s : Kit::supplies()) {
        if (s.battery != battery) continue;
        uint32_t id = s.id;
        String name = s.name;
        lv_obj_t *c = tapCard(
            body, [id] { Kit::toggleSupply(id); refill(); },
            [id, name] {
                confirm("Remove this item?", name.c_str(), "Remove", [id] {
                    Kit::removeSupply(id);
                    later();
                });
            });
        lv_obj_set_style_pad_ver(c, 12, 0);
        lv_obj_t *r = row(c);
        lv_obj_t *t = label(r, s.name.c_str(), &font_ui_16, P.onBg);
        lv_obj_set_flex_grow(t, 1);
        if (s.flagged) chip(r, battery ? LV_SYMBOL_CHARGE " CHARGE" : "LOW", P.primary, P.onPrimary);
        else chip(r, battery ? "Charged" : "OK", P.surfaceVar, P.onBgDim);
        noTaps(c);
    }
}
static void fill() {
    restockCard(body);
    wrapLabel(body, "Tap to flag low or needs charging. Hold to remove.", &font_ui_14, P.onBgDim);
    group(false);
    group(true);
    section(body, "Add an item");
    textField(body, "Name", newName, false, [](const char *t) { newName = t; });
    lv_obj_t *r = row(body, 46);
    lv_obj_set_width(r, LV_PCT(100));
    lv_obj_set_style_pad_column(r, 6, 0);
    for (int b = 0; b < 2; b++) {
        lv_obj_t *x = button(r, b ? "To charge" : "To stock", P.surfaceVar, P.onBg, &font_ui_16, [b] {
            hideKeyboard();
            String n = newName;
            n.trim();
            if (!n.length()) return toast("Type a name first.");
            Kit::addSupply(n, b);
            newName = "";
            later();
        });
        lv_obj_set_height(x, 44);
        lv_obj_set_flex_grow(x, 1);
    }
}
}  // namespace Supplies

void supplies() { openPage("Supplies & batteries", Supplies::fill); }

// ------------------------------------------------------------------ pack list

namespace Pack {
static int mode = 0;  // 0 packing, 1 pack-up
static String newName, lentTo;
static uint32_t lentId = 0;
static void fill();
static void openPack() { openPage("Pack list", fill); }

static void lend(uint32_t id, const String &name) {
    lentId = id;
    lentTo = "";
    lv_obj_t *b = openOverlay(("Lent: " + name).c_str(), [] { lv_async_call([](void *) { openPack(); }, nullptr); });
    wrapLabel(b, "Who has it? It goes on the next packing list as a reminder to get it back.", &font_ui_16, P.onBg);
    textField(b, "Lent to", "", false, [](const char *t) { lentTo = t; });
    lv_obj_t *s = button(b, "Save", P.primary, P.onPrimary, &font_ui_16, [] {
        hideKeyboard();
        Kit::setPackState(lentId, Kit::PackState::LENT, lentTo);
        lv_async_call([](void *) { closeOverlay(); }, nullptr);
    });
    lv_obj_set_size(s, LV_PCT(100), 48);
    finishScrollPage(b);
}

static void stateSheet(uint32_t id, const String &name) {
    lv_obj_t *s = openSheet(name.c_str());
    using Kit::PackState;
    struct O {
        PackState st;
        const char *t;
    };
    for (O o : {O{PackState::BACK, LV_SYMBOL_OK "  Back in the bag"}, O{PackState::MISSING, "Missing"},
                O{PackState::USED, "Used up / broken"}}) {
        PackState st = o.st;
        sheetButton(s, o.t, st == PackState::BACK ? P.go : P.surfaceVar, st == PackState::BACK ? lv_color_white() : P.onBg,
                    [id, st] { Kit::setPackState(id, st); refill(); });
    }
    sheetButton(s, "Lent to someone...", P.surfaceVar, P.onBg, [id, name] { lend(id, name); });
}

static void fill() {
    lv_obj_t *pc = tapCard(body, [] { pickProfile(later); });
    lv_obj_t *pr = row(pc);
    lv_obj_t *pt = label(pr, ("Gear: " + Kit::profileName(Kit::activeProfile())).c_str(), &font_ui_16, P.onBg);
    lv_obj_set_flex_grow(pt, 1);
    label(pr, LV_SYMBOL_DOWN, &font_ui_14, P.onBgDim);
    noTaps(pc);
    seg(body, "Packing", "Pack-up", mode, [](int i) {
        mode = i;
        later();
    });

    using Kit::PackState;
    int total = 0, done = 0;
    for (auto &p : Kit::pack()) {
        if (!Kit::packApplies(p)) continue;
        if (mode == 1 && p.state == PackState::NONE) continue;
        total++;
        bool ok = mode == 0 ? p.state != PackState::NONE : p.state == PackState::BACK;
        if (ok) done++;
    }
    String head = mode == 0 ? String(done) + " of " + total + " packed" : String(done) + " of " + total + " back in the bag";
    label(body, head.c_str(), &font_ui_14, P.onBgDim);

    for (auto &p : Kit::pack()) {
        if (!Kit::packApplies(p)) continue;
        if (mode == 1 && p.state == PackState::NONE) continue;
        uint32_t id = p.id;
        String name = p.name;
        PackState st = p.state;
        lv_obj_t *c = tapCard(
            body,
            [id, name, st] {
                if (mode == 0) {
                    Kit::setPackState(id, st == PackState::NONE ? PackState::PACKED : PackState::NONE);
                    refill();
                } else stateSheet(id, name);
            },
            [id, name] {
                confirm("Remove from the list?", name.c_str(), "Remove", [id] {
                    Kit::removePackItem(id);
                    later();
                });
            });
        lv_obj_set_style_pad_ver(c, 10, 0);
        lv_obj_t *r = row(c);
        if (mode == 0) {
            bool on = st != PackState::NONE;
            label(r, on ? LV_SYMBOL_OK : " ", &font_ui_20, on ? P.go : P.onBgDim);
            lv_obj_set_width(lv_obj_get_child(r, -1), 26);
        }
        lv_obj_t *t = label(r, name.c_str(), &font_ui_16, P.onBg);
        lv_obj_set_flex_grow(t, 1);
        if (p.profile == 0 && mode == 0) label(r, "every trip", &font_ui_12, P.onBgDim);
        if (mode == 1) {
            bool good = st == PackState::BACK;
            String tag = st == PackState::PACKED ? String("Tap to check") : String(Kit::packStateLabel(st));
            if (st == PackState::LENT && p.lentTo.length()) tag = "Lent: " + p.lentTo;
            chip(r, tag.c_str(), good ? P.go : (st == PackState::PACKED ? P.surfaceVar : P.primary),
                 good ? lv_color_white() : (st == PackState::PACKED ? P.onBgDim : P.onPrimary));
        }
        if (mode == 0 && p.need.length() && st == PackState::NONE) wrapLabel(c, p.need.c_str(), &font_ui_14, P.primary);
        noTaps(c);
    }
    if (mode == 1) {
        if (!total) wrapLabel(body, "Nothing was marked as packed. Tick items on the Packing tab as they go in the bag.", &font_ui_16, P.onBgDim);
        wide(body, "Start the next packing list", P.primary, P.onPrimary, [] {
            confirm("Start the next list?",
                    "Missing, used up and lent items become reminders on the next list. Everything else is cleared.",
                    "Start", [] {
                        Kit::startNextList();
                        mode = 0;
                        later();
                    });
        });
    } else {
        wrapLabel(body, "Tap as each item goes in the bag. Hold to remove an item.", &font_ui_14, P.onBgDim);
        section(body, "Add an item");
        textField(body, "Name", newName, false, [](const char *t) { newName = t; });
        lv_obj_t *r = row(body, 46);
        lv_obj_set_width(r, LV_PCT(100));
        lv_obj_set_style_pad_column(r, 6, 0);
        for (int b = 0; b < 2; b++) {
            lv_obj_t *x = button(r, b ? "Every trip" : "This gear", P.surfaceVar, P.onBg, &font_ui_16, [b] {
                hideKeyboard();
                String n = newName;
                n.trim();
                if (!n.length()) return toast("Type a name first.");
                Kit::addPackItem(n, b ? 0 : Kit::activeProfile());
                newName = "";
                later();
            });
            lv_obj_set_height(x, 44);
            lv_obj_set_flex_grow(x, 1);
        }
    }
}
}  // namespace Pack

void pack() { Pack::openPack(); }

// ------------------------------------------------------------------ scorecard

namespace Card {
static String match;
static String editSid, fHf, fPts, fPlace, fNote;
static Kit::ScoreState fState;
static void fill();
static void openCard() { openPage("Scorecard", fill); }

static String stageOf(const ShotString &s) { return s.stageName.length() ? s.stageName : "String " + String(s.number); }

static void edit(const ShotString &s) {
    editSid = s.id;
    const Kit::Score *sc = Kit::score(s.id);
    fState = sc ? sc->state : Kit::ScoreState::NONE;
    fHf = sc && sc->hf ? String(sc->hf, 4) : "";
    fPts = sc && sc->points ? Fmt::num(sc->points) : "";
    fPlace = sc && sc->place ? String(sc->place) : "";
    fNote = sc ? sc->note : "";
    lv_obj_t *b = openOverlay(stageOf(s).c_str(), [] { lv_async_call([](void *) { openCard(); }, nullptr); });
    String timer = "Your timer: " + Fmt::t(s.rawTime()) + " s";
    if (s.hasPoints) timer += "  \xC2\xB7  " + Fmt::num(s.points) + " pts";
    if (s.hasHitFactor()) timer += "  \xC2\xB7  HF " + String(s.hitFactor(), 4);
    wrapLabel(b, timer.c_str(), &font_ui_16, P.onBgDim);
    static lv_obj_t *segRow = nullptr;
    lv_obj_t *r = row(b, 44);
    lv_obj_set_width(r, LV_PCT(100));
    lv_obj_set_style_pad_column(r, 6, 0);
    segRow = r;
    const char *names[] = {"Not entered", "Pending", "Posted"};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *x = button(r, names[i], P.surface, P.onBg, &font_ui_14, nullptr);
        lv_obj_set_height(x, 42);
        lv_obj_set_flex_grow(x, 1);
        on(x, LV_EVENT_CLICKED, [i](lv_event_t *) {
            fState = (Kit::ScoreState)i;
            for (int j = 0; j < 3; j++) {
                lv_obj_t *o = lv_obj_get_child(segRow, j);
                lv_obj_set_style_bg_color(o, j == i ? P.primary : P.surface, 0);
                lv_obj_set_style_text_color(buttonLabel(o), j == i ? P.onPrimary : P.onBg, 0);
            }
        });
        if (i == (int)fState) {
            lv_obj_set_style_bg_color(x, P.primary, 0);
            lv_obj_set_style_text_color(buttonLabel(x), P.onPrimary, 0);
        }
    }
    label(b, "Posted hit factor", &font_ui_14, P.onBgDim);
    textField(b, "e.g. 6.1234", fHf, true, [](const char *t) { fHf = t; });
    label(b, "Posted stage points", &font_ui_14, P.onBgDim);
    textField(b, "e.g. 95.21", fPts, true, [](const char *t) { fPts = t; });
    label(b, "Place", &font_ui_14, P.onBgDim);
    textField(b, "e.g. 3", fPlace, true, [](const char *t) { fPlace = t; });
    label(b, "Note", &font_ui_14, P.onBgDim);
    textField(b, "Optional", fNote, false, [](const char *t) { fNote = t; });
    lv_obj_t *sv = button(b, "Save", P.primary, P.onPrimary, &font_ui_16, [] {
        hideKeyboard();
        Kit::Score s;
        s.stringId = editSid;
        s.state = fState;
        if (s.state == Kit::ScoreState::NONE && (fHf.length() || fPts.length())) s.state = Kit::ScoreState::POSTED;
        s.hf = fHf.toFloat();
        s.points = fPts.toFloat();
        s.place = fPlace.toInt();
        s.note = fNote;
        Kit::setScore(s);
        lv_async_call([](void *) { closeOverlay(); }, nullptr);
    });
    lv_obj_set_size(sv, LV_PCT(100), 48);
    finishScrollPage(b);
}

static void fill() {
    auto ms = Kit::matches();
    if (ms.empty()) {
        wrapLabel(body,
                  "No matches yet. Strings get a match name in USPSA, IPSC and ISSF modes: set it in Settings, Mode & "
                  "match, then shoot your stages.",
                  &font_ui_16, P.onBgDim);
        return;
    }
    if (!match.length() || std::find(ms.begin(), ms.end(), match) == ms.end())
        match = std::find(ms.begin(), ms.end(), S().matchName) != ms.end() ? S().matchName : ms.front();
    if (ms.size() > 1) {
        String opts;
        int sel = 0;
        for (size_t i = 0; i < ms.size(); i++) {
            if (i) opts += "\n";
            opts += ms[i];
            if (ms[i] == match) sel = i;
        }
        lv_obj_t *dd = lv_dropdown_create(body);
        lv_obj_set_width(dd, LV_PCT(100));
        lv_dropdown_set_options(dd, opts.c_str());
        lv_dropdown_set_selected(dd, sel);
        on(dd, LV_EVENT_VALUE_CHANGED, [dd](lv_event_t *) {
            char buf[64];
            lv_dropdown_get_selected_str(dd, buf, sizeof buf);
            match = buf;
            later();
        });
    } else label(body, match.c_str(), &font_ui_20, P.onBg);

    auto list = Kit::matchStrings(match);
    int posted = 0, pending = 0;
    float pts = 0;
    for (auto *s : list) {
        const Kit::Score *sc = Kit::score(s->id);
        if (sc && sc->state == Kit::ScoreState::POSTED) {
            posted++;
            pts += sc->points;
        }
        if (sc && sc->state == Kit::ScoreState::PENDING) pending++;
    }
    String sum = String(list.size()) + " stages  \xC2\xB7  " + posted + " posted  \xC2\xB7  " + pending + " pending";
    if (posted) sum += "  \xC2\xB7  " + Fmt::num(roundf(pts * 100) / 100) + " pts";
    wrapLabel(body, sum.c_str(), &font_ui_14, P.onBgDim);

    for (auto *s : list) {
        const ShotString *sp = s;
        lv_obj_t *c = tapCard(body, [sp] {
            const ShotString *x = Storage::get(sp->id);
            if (x) edit(*x);
        });
        lv_obj_t *r = row(c);
        lv_obj_t *t = label(r, stageOf(*s).c_str(), &font_ui_20, P.onBg);
        lv_obj_set_flex_grow(t, 1);
        label(r, (Fmt::t(s->rawTime()) + " s").c_str(), &font_mono_26, P.onBg);
        String tl = "Timer";
        if (s->hasPoints) tl += ": " + Fmt::num(s->points) + " pts";
        if (s->hasHitFactor()) tl += "  \xC2\xB7  HF " + String(s->hitFactor(), 4);
        if (!s->hasPoints) tl += ": not scored";
        label(c, tl.c_str(), &font_ui_14, P.onBgDim);
        const Kit::Score *sc = Kit::score(s->id);
        if (sc && sc->state == Kit::ScoreState::POSTED) {
            String p = "Posted:";
            if (sc->hf) p += " HF " + String(sc->hf, 4);
            if (sc->points) p += "  \xC2\xB7  " + Fmt::num(sc->points) + " pts";
            if (sc->place) p += "  \xC2\xB7  #" + String(sc->place);
            chip(c, p.c_str(), P.go, lv_color_white());
        } else if (sc && sc->state == Kit::ScoreState::PENDING) chip(c, "Score pending", P.primary, P.onPrimary);
        else chip(c, "Tap to enter the posted score", P.surfaceVar, P.onBgDim);
        if (sc && sc->note.length()) wrapLabel(c, sc->note.c_str(), &font_ui_14, P.onBg);
        noTaps(c);
    }
    wide(body, LV_SYMBOL_SD_CARD "  Save scorecard to SD card", P.surfaceVar, P.onBg, [] {
        String name = "scorecard-" + match + ".csv";
        name.replace("/", "-");
        name.replace(" ", "_");
        toast(Storage::writeExport(name.c_str(), Kit::scorecardCsv(match)) ? ("Saved /stagetimer/" + name).c_str()
                                                                           : "No SD card.");
    });
    wrapLabel(body, "The phone app shows and exports the same scorecard.", &font_ui_12, P.onBgDim);
}
}  // namespace Card

void scorecard() { Card::openCard(); }

// ------------------------------------------------------------------ gun safe

namespace SafeUI {
using namespace Safe;

static int invTab = 0;           // 0 firearms, 1 accessories, 2 gear
static uint32_t itemId = 0;      // item detail
static void (*itemBack)() = nullptr;
static Item form;                // add / edit item
static String fRounds;
static Ammo aform{0, "", "", 0, 0};
static String aCount, aLow;
static SafeKit draft;
static String tName, tRounds, tDays, logText;

static void openInventory();
static void openItem();
static void openKits();
static void openAmmo();
static void openMaint();

static String thousands(int64_t n) {
    String d = String((long long)(n < 0 ? -n : n)), o;
    for (int i = 0; i < (int)d.length(); i++) {
        if (i && (d.length() - i) % 3 == 0) o += ",";
        o += d[i];
    }
    return (n < 0 ? "-" : "") + o;
}

static lv_obj_t *segN(lv_obj_t *parent, std::initializer_list<const char *> names, int sel, void (*pick)(int)) {
    lv_obj_t *r = row(parent, 44);
    lv_obj_set_width(r, LV_PCT(100));
    lv_obj_set_style_pad_column(r, 6, 0);
    int i = 0;
    for (const char *n : names) {
        lv_obj_t *x = button(r, n, i == sel ? P.primary : P.surface, i == sel ? P.onPrimary : P.onBg, &font_ui_14,
                             [pick, i] { pick(i); });
        lv_obj_set_height(x, 42);
        lv_obj_set_flex_grow(x, 1);
        i++;
    }
    return r;
}

static void exportAll() {
    int ok = 0;
    for (const char *n : CSV_NAMES)
        if (Storage::writeExport((String("safe-") + n + ".csv").c_str(), csv(n))) ok++;
    toast(ok ? "Saved 5 spreadsheets (CSV) to /stagetimer/safe-*.csv" : "No SD card.");
}

static lv_obj_t *field(lv_obj_t *parent, const char *title, const char *ph, const String &v, bool num,
                       std::function<void(const char *)> fn) {
    label(parent, title, &font_ui_14, P.onBgDim);
    return textField(parent, ph, v, num, fn);
}

static void saveButton(lv_obj_t *b, const char *text, std::function<void()> fn) {
    lv_obj_t *sv = button(b, text, P.primary, P.onPrimary, &font_ui_16, [fn] {
        hideKeyboard();
        fn();
    });
    lv_obj_set_size(sv, LV_PCT(100), 48);
}

static lv_color_t dueColor(Due d) { return d == Due::DUE ? P.error : d == Due::SOON ? P.primary : P.go; }
static const char *dueText(Due d) { return d == Due::DUE ? "DUE" : d == Due::SOON ? "Soon" : "OK"; }

// One maintenance task: status, a progress bar, and Done.
static void taskCard(lv_obj_t *parent, const Task &t, bool showItem) {
    TaskStatus st = status(t);
    uint32_t tid = t.id, iid = t.item;
    String name = t.name;
    lv_obj_t *c = tapCard(
        parent,
        [iid, showItem] {
            if (!showItem) return;
            itemId = iid;
            itemBack = openMaint;
            openItem();
        },
        [tid, name] {
            confirm("Remove this task?", name.c_str(), "Remove", [tid] {
                removeTask(tid);
                later();
            });
        });
    lv_obj_set_style_pad_ver(c, 10, 0);
    lv_obj_t *r = row(c);
    lv_obj_t *col = column(r);
    lv_obj_set_flex_grow(col, 1);
    lv_obj_set_width(col, 0);
    const Item *it = item(t.item);
    if (showItem && it) {
        lv_obj_t *l = label(col, itemTitle(*it).c_str(), &font_ui_14, P.onBgDim);
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_width(l, LV_PCT(100));
    }
    label(col, t.name.c_str(), &font_ui_20, P.onBg);
    chip(r, dueText(st.due), dueColor(st.due), st.due == Due::OK ? lv_color_white() : P.onPrimary);
    lv_obj_t *bar = lv_bar_create(c);
    lv_obj_set_size(bar, LV_PCT(100), 8);
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, (int)std::min(100.0f, st.progress * 100), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, P.surfaceVar, 0);
    lv_obj_set_style_bg_color(bar, dueColor(st.due), LV_PART_INDICATOR);
    String sub;
    if (t.everyRounds) sub = thousands(st.roundsSince) + " / " + thousands(t.everyRounds) + " rds";
    if (t.everyDays) {
        if (sub.length()) sub += "  \xC2\xB7  ";
        sub += (st.daysSince >= 0 ? String(st.daysSince) : String("?")) + " / " + t.everyDays + " d";
    }
    lv_obj_t *r2 = row(c);
    lv_obj_t *sl = wrapLabel(r2, sub.c_str(), &font_ui_14, P.onBgDim);
    lv_obj_set_flex_grow(sl, 1);
    lv_obj_set_width(sl, 0);
    lv_obj_t *done = button(r2, LV_SYMBOL_OK " Done", P.go, lv_color_white(), &font_ui_14, [tid, name] {
        confirm(("Mark \"" + name + "\" done?").c_str(), "It goes in the work log and the count starts again.", "Done",
                [tid] {
                    completeTask(tid);
                    later();
                });
    });
    lv_obj_set_size(done, 92, 36);
    noTaps(c);
}

// ---- add / edit an item

static void openForm(bool isNew, Kind kind) {
    if (isNew) {
        form = Item{};
        form.id = 0;
        form.kind = kind;
    } else if (const Item *i = item(itemId)) form = *i;
    fRounds = form.rounds ? String(form.rounds) : "";
    String title = String(isNew ? "New " : "Edit ") + kindLabel(form.kind);
    title.toLowerCase();
    title[0] = toupper(title[0]);
    lv_obj_t *b = ovl(title.c_str(), [isNew] { goBack(isNew ? openInventory : openItem); });
    field(b, "Name", isNew && form.kind == Kind::FIREARM ? "e.g. Glock 34" : "e.g. RMR, Holster", form.name, false,
          [](const char *t) { form.name = t; });
    field(b, "Make", "Optional", form.make, false, [](const char *t) { form.make = t; });
    field(b, "Model", "Optional", form.model, false, [](const char *t) { form.model = t; });
    if (form.kind != Kind::GEAR) {
        field(b, "Serial number", "Optional", form.serial, false, [](const char *t) { form.serial = t; });
        field(b, "Caliber", "e.g. 9mm", form.caliber, false, [](const char *t) { form.caliber = t; });
        field(b, "Rounds fired so far", "0", fRounds, true, [](const char *t) { fRounds = t; });
    }
    field(b, "Notes", "Optional", form.notes, false, [](const char *t) { form.notes = t; });
    if (isNew && form.kind == Kind::FIREARM)
        wrapLabel(b, "New firearms get Clean, Lubricate and Recoil spring tasks. Change them on its page.", &font_ui_12,
                  P.onBgDim);
    saveButton(b, "Save", [isNew] {
        form.name.trim();
        if (!form.name.length() && !form.make.length() && !form.model.length()) return toast("Give it a name first.");
        form.rounds = std::max(0L, fRounds.toInt());
        if (isNew) {
            itemId = addItem(form);
            itemBack = openInventory;
        } else updateItem(form);
        lv_async_call([](void *) { closeOverlay(); }, nullptr);
    });
    finishScrollPage(b);
}

// ---- inventory

static void fillInventory() {
    segN(body, {"Firearms", "Accessories", "Gear"}, invTab, [](int i) {
        invTab = i;
        later();
    });
    Kind kind = (Kind)invTab;
    int n = 0;
    for (auto &i : items()) {
        if (i.kind != kind) continue;
        n++;
        uint32_t id = i.id;
        lv_obj_t *c = tapCard(body, [id] {
            itemId = id;
            itemBack = openInventory;
            openItem();
        });
        lv_obj_set_style_pad_ver(c, 10, 0);
        lv_obj_t *r = row(c);
        lv_obj_t *t = label(r, itemTitle(i).c_str(), &font_ui_20, P.onBg);
        lv_obj_set_flex_grow(t, 1);
        lv_obj_set_width(t, 0);
        lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
        if (kind != Kind::GEAR) label(r, (thousands(i.rounds) + " rds").c_str(), &font_ui_14, P.onBgDim);
        String sub;
        for (const String *p : {&i.make, &i.model, &i.caliber})
            if (p->length() && !(p == &i.make && i.name.indexOf(i.make) >= 0)) sub += (sub.length() ? "  \xC2\xB7  " : "") + *p;
        if (sub.length()) label(c, sub.c_str(), &font_ui_14, P.onBgDim);
        Due worst = Due::OK;
        String what;
        for (auto &tk : tasks())
            if (tk.item == id) {
                Due d = status(tk).due;
                if (d > worst) worst = d, what = tk.name;
            }
        if (worst != Due::OK) chip(c, ((worst == Due::DUE ? "Due: " : "Soon: ") + what).c_str(), dueColor(worst), P.onPrimary);
        noTaps(c);
    }
    if (!n)
        wrapLabel(body,
                  kind == Kind::FIREARM ? "No firearms yet. Add one below, or from the phone app's Safe tab."
                  : kind == Kind::ACCESSORY ? "Optics, lights, suppressors, mags: anything that goes on or with a firearm."
                                            : "Bags, belts, ear and eye pro, stands: everything else.",
                  &font_ui_16, P.onBgDim);
    static const char *ADD[] = {LV_SYMBOL_PLUS "  Add a firearm", LV_SYMBOL_PLUS "  Add an accessory",
                                LV_SYMBOL_PLUS "  Add gear"};
    wide(body, ADD[invTab], P.primary, P.onPrimary, [] { openForm(true, (Kind)invTab); });
    wide(body, LV_SYMBOL_SD_CARD "  Export spreadsheets to SD card", P.surfaceVar, P.onBg, exportAll);
}
static void openInventory() { openPage("Inventory", fillInventory); }

// ---- one item

static void roundsSheet() {
    lv_obj_t *s = openSheet("Add rounds fired");
    wrapLabel(s, "Rounds are added on their own when this item is in the kit you're using.", &font_ui_14, P.onBgDim);
    lv_obj_t *r = nullptr;
    int k = 0;
    for (int n : {50, 100, 200, 500, 1000, -50}) {
        if (k++ % 3 == 0) {
            r = row(s, 48);
            lv_obj_set_width(r, LV_PCT(100));
            lv_obj_set_style_pad_column(r, 6, 0);
        }
        lv_obj_t *b = button(r, (n > 0 ? "+" + String(n) : String(n)).c_str(), P.surfaceVar, P.onBg, &font_ui_16, [n] {
            closeSheet();
            addRounds(itemId, n);
            refill();
        });
        lv_obj_set_height(b, 44);
        lv_obj_set_flex_grow(b, 1);
    }
}

static void infoRow(lv_obj_t *c, const char *k, const String &v) {
    if (!v.length()) return;
    lv_obj_t *r = row(c);
    lv_obj_t *a = label(r, k, &font_ui_14, P.onBgDim);
    lv_obj_set_width(a, 96);
    lv_obj_t *b = wrapLabel(r, v.c_str(), &font_ui_16, P.onBg);
    lv_obj_set_flex_grow(b, 1);
    lv_obj_set_width(b, 0);
}

static void fillItem() {
    const Item *it = item(itemId);
    if (!it) {
        wrapLabel(body, "This item was removed.", &font_ui_16, P.onBgDim);
        return;
    }
    lv_obj_t *c = card(body);
    lv_obj_t *r = row(c);
    lv_obj_t *t = wrapLabel(r, itemTitle(*it).c_str(), &font_ui_24, P.onBg);
    lv_obj_set_flex_grow(t, 1);
    lv_obj_set_width(t, 0);
    chip(r, kindLabel(it->kind), P.surfaceVar, P.onBgDim);
    infoRow(c, "Make", it->make);
    infoRow(c, "Model", it->model);
    infoRow(c, "Serial", it->serial);
    infoRow(c, "Caliber", it->caliber);
    if (it->kind != Kind::GEAR) infoRow(c, "Rounds", thousands(it->rounds));
    infoRow(c, "Added", dateShort(it->added));
    String inKits;
    for (auto &k : kits())
        if (k.firearm == it->id || std::find(k.items.begin(), k.items.end(), it->id) != k.items.end())
            inKits += (inKits.length() ? ", " : "") + k.name;
    infoRow(c, "Kits", inKits);
    infoRow(c, "Notes", it->notes);
    lv_obj_t *br = row(body, 46);
    lv_obj_set_width(br, LV_PCT(100));
    lv_obj_set_style_pad_column(br, 6, 0);
    lv_obj_t *e = button(br, LV_SYMBOL_EDIT "  Edit", P.surfaceVar, P.onBg, &font_ui_16, [] { openForm(false, Kind::GEAR); });
    lv_obj_set_height(e, 44);
    lv_obj_set_flex_grow(e, 1);
    if (it->kind != Kind::GEAR) {
        lv_obj_t *rb = button(br, LV_SYMBOL_PLUS "  Rounds", P.surfaceVar, P.onBg, &font_ui_16, roundsSheet);
        lv_obj_set_height(rb, 44);
        lv_obj_set_flex_grow(rb, 1);
    }

    section(body, "Maintenance");
    int n = 0;
    for (auto &tk : tasks())
        if (tk.item == itemId) {
            taskCard(body, tk, false);
            n++;
        }
    if (!n) wrapLabel(body, "No maintenance tasks. Add one below.", &font_ui_14, P.onBgDim);
    else wrapLabel(body, "Hold a task to remove it.", &font_ui_12, P.onBgDim);
    lv_obj_t *ac = card(body);
    label(ac, "Add a task", &font_ui_16, P.primary);
    textField(ac, "Task, e.g. Clean", tName, false, [](const char *x) { tName = x; });
    label(ac, "Due every ... rounds, or days, or both", &font_ui_12, P.onBgDim);
    lv_obj_t *nr = row(ac);
    lv_obj_set_width(nr, LV_PCT(100));
    lv_obj_set_style_pad_column(nr, 6, 0);
    lv_obj_t *f1 = textField(nr, "Rounds", tRounds, true, [](const char *x) { tRounds = x; });
    lv_obj_set_flex_grow(f1, 1);
    lv_obj_set_width(f1, 0);
    lv_obj_t *f2 = textField(nr, "Days", tDays, true, [](const char *x) { tDays = x; });
    lv_obj_set_flex_grow(f2, 1);
    lv_obj_set_width(f2, 0);
    lv_obj_t *ab = button(ac, "Add task", P.surfaceVar, P.onBg, &font_ui_16, [] {
        hideKeyboard();
        Task t;
        t.item = itemId;
        t.name = tName;
        t.name.trim();
        t.everyRounds = std::max(0L, tRounds.toInt());
        t.everyDays = std::max(0L, tDays.toInt());
        if (!t.name.length()) return toast("Name the task first.");
        if (!t.everyRounds && !t.everyDays) return toast("Set a round count or a number of days.");
        addTask(t);
        tName = tRounds = tDays = "";
        later();
    });
    lv_obj_set_size(ab, LV_PCT(100), 44);

    section(body, "Work log");
    lv_obj_t *lc = card(body);
    textField(lc, "What was done?", logText, false, [](const char *x) { logText = x; });
    lv_obj_t *lb = button(lc, "Log it", P.surfaceVar, P.onBg, &font_ui_16, [] {
        hideKeyboard();
        String x = logText;
        x.trim();
        if (!x.length()) return toast("Type what was done first.");
        addLog(itemId, x);
        logText = "";
        later();
    });
    lv_obj_set_size(lb, LV_PCT(100), 44);
    int shown = 0;
    for (auto &l : log()) {
        if (l.item != itemId) continue;
        if (++shown > 12) break;
        lv_obj_t *e2 = card(body);
        lv_obj_set_style_pad_ver(e2, 8, 0);
        wrapLabel(e2, l.text.c_str(), &font_ui_16, P.onBg);
        String w = dateShort(l.at);
        if (it->kind != Kind::GEAR) w += (w.length() ? "  \xC2\xB7  " : "") + thousands(l.rounds) + " rds";
        if (w.length()) label(e2, w.c_str(), &font_ui_12, P.onBgDim);
    }
    wide(body, LV_SYMBOL_TRASH "  Remove from the safe", P.surface, P.error, [] {
        confirm("Remove this item?", "Its maintenance tasks and log go too, and it is taken out of any kit.", "Remove", [] {
            removeItem(itemId);
            lv_async_call([](void *) { closeOverlay(); }, nullptr);
        });
    });
}
static void openItem() {
    const Item *it = item(itemId);
    openPage(it ? itemTitle(*it).c_str() : "Item", fillItem, nullptr, itemBack);
}

// ---- kits

static void kitSheet() {
    lv_obj_t *s = openSheet("Count rounds for");
    wrapLabel(s, "Live-fire strings and counted shots add rounds to this kit's firearm and accessories, and take them off its ammo.",
              &font_ui_14, P.onBgDim);
    for (auto &k : kits()) {
        bool on = k.id == activeKit();
        uint32_t id = k.id;
        sheetButton(s, (String(on ? LV_SYMBOL_OK "  " : "") + k.name).c_str(), on ? P.primary : P.surfaceVar,
                    on ? P.onPrimary : P.onBg, [id] { selectKit(id); });
    }
    sheetButton(s, activeKit() ? "Don't count rounds" : LV_SYMBOL_OK "  Don't count rounds", P.surfaceVar, P.onBg,
                [] { selectKit(0); });
}

static void activeKitCard(lv_obj_t *parent) {
    lv_obj_t *c = tapCard(parent, kitSheet);
    label(c, "Counting rounds for", &font_ui_14, P.onBgDim);
    lv_obj_t *r = row(c);
    const SafeKit *k = kit(activeKit());
    lv_obj_t *t = label(r, k ? k->name.c_str() : "Nothing (off)", &font_ui_20, k ? P.onBg : P.onBgDim);
    lv_obj_set_flex_grow(t, 1);
    label(r, LV_SYMBOL_DOWN, &font_ui_14, P.onBgDim);
    noTaps(c);
}

static void pickSheet(const char *title, bool firearms) {
    lv_obj_t *s = openSheet(title);
    if (firearms) {
        for (auto &i : items())
            if (i.kind == Kind::FIREARM) {
                uint32_t id = i.id;
                bool on = draft.firearm == id;
                sheetButton(s, (String(on ? LV_SYMBOL_OK "  " : "") + itemTitle(i)).c_str(), on ? P.primary : P.surfaceVar,
                            on ? P.onPrimary : P.onBg, [id] {
                                draft.firearm = id;
                                refill();
                            });
            }
        sheetButton(s, "None", P.surfaceVar, P.onBg, [] {
            draft.firearm = 0;
            refill();
        });
    } else {
        for (auto &a : ammo()) {
            uint32_t id = a.id;
            bool on = draft.ammo == id;
            sheetButton(s, (String(on ? LV_SYMBOL_OK "  " : "") + ammoTitle(a)).c_str(), on ? P.primary : P.surfaceVar,
                        on ? P.onPrimary : P.onBg, [id] {
                            draft.ammo = id;
                            refill();
                        });
        }
        sheetButton(s, "None", P.surfaceVar, P.onBg, [] {
            draft.ammo = 0;
            refill();
        });
    }
}

static void pickRow(const char *what, const String &value, std::function<void()> fn) {
    lv_obj_t *c = tapCard(body, fn);
    label(c, what, &font_ui_14, P.onBgDim);
    lv_obj_t *r = row(c);
    lv_obj_t *t = label(r, value.length() ? value.c_str() : "Tap to pick", &font_ui_16, value.length() ? P.onBg : P.onBgDim);
    lv_obj_set_flex_grow(t, 1);
    label(r, LV_SYMBOL_DOWN, &font_ui_14, P.onBgDim);
    noTaps(c);
}

static bool commitDraft() {
    draft.name.trim();
    if (!draft.name.length()) {
        if (const Item *f = item(draft.firearm)) draft.name = itemTitle(*f) + " kit";
        else return toast("Name the kit or pick a firearm."), false;
    }
    draft.id = saveKit(draft);
    return true;
}

static void fillKitEdit() {
    field(body, "Kit name", "e.g. Carry Optics", draft.name, false, [](const char *t) { draft.name = t; });
    const Item *f = item(draft.firearm);
    pickRow("Firearm", f ? itemTitle(*f) : "", [] { pickSheet("Firearm", true); });
    const Ammo *a = ammoById(draft.ammo);
    pickRow("Ammo", a ? ammoTitle(*a) : "", [] { pickSheet("Ammo", false); });
    section(body, "Accessories & gear");
    int n = 0;
    for (auto &i : items()) {
        if (i.kind == Kind::FIREARM) continue;
        n++;
        uint32_t id = i.id;
        bool on = std::find(draft.items.begin(), draft.items.end(), id) != draft.items.end();
        lv_obj_t *c = tapCard(body, [id, on] {
            if (on) draft.items.erase(std::remove(draft.items.begin(), draft.items.end(), id), draft.items.end());
            else draft.items.push_back(id);
            refill();
        });
        lv_obj_set_style_pad_ver(c, 10, 0);
        lv_obj_t *r = row(c);
        lv_obj_t *ck = label(r, on ? LV_SYMBOL_OK : " ", &font_ui_20, on ? P.go : P.onBgDim);
        lv_obj_set_width(ck, 26);
        lv_obj_t *t = label(r, itemTitle(i).c_str(), &font_ui_16, P.onBg);
        lv_obj_set_flex_grow(t, 1);
        label(r, kindLabel(i.kind), &font_ui_12, P.onBgDim);
        noTaps(c);
    }
    if (!n) wrapLabel(body, "Add accessories and gear in Inventory first.", &font_ui_14, P.onBgDim);
    wide(body, "Save kit", P.primary, P.onPrimary, [] {
        hideKeyboard();
        if (commitDraft()) lv_async_call([](void *) { closeOverlay(); }, nullptr);
    });
    if (draft.id != activeKit())
        wide(body, "Save and count rounds for it", P.surfaceVar, P.onBg, [] {
            hideKeyboard();
            if (!commitDraft()) return;
            selectKit(draft.id);
            lv_async_call([](void *) { closeOverlay(); }, nullptr);
        });
    if (draft.id)
        wide(body, LV_SYMBOL_TRASH "  Delete kit", P.surface, P.error, [] {
            confirm("Delete this kit?", "The firearm, accessories and ammo stay in the safe.", "Delete", [] {
                removeKit(draft.id);
                lv_async_call([](void *) { closeOverlay(); }, nullptr);
            });
        });
}
static void openKitEdit(uint32_t id) {
    const SafeKit *k = kit(id);
    if (k) draft = *k;
    else draft = SafeKit{0, "", 0, {}, 0};
    openPage(k ? "Edit kit" : "New kit", fillKitEdit, nullptr, openKits);
}

static void fillKits() {
    activeKitCard(body);
    wrapLabel(body, "A kit is a firearm saved with its accessories and ammo.", &font_ui_14, P.onBgDim);
    for (auto &k : kits()) {
        uint32_t id = k.id;
        lv_obj_t *c = tapCard(body, [id] { openKitEdit(id); });
        lv_obj_t *r = row(c);
        lv_obj_t *t = label(r, k.name.c_str(), &font_ui_20, P.onBg);
        lv_obj_set_flex_grow(t, 1);
        lv_obj_set_width(t, 0);
        lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
        if (id == activeKit()) chip(r, "In use", P.go, lv_color_white());
        String sum = kitSummary(k);
        wrapLabel(c, sum.length() ? sum.c_str() : "Empty", &font_ui_14, P.onBgDim);
        if (const Ammo *a = ammoById(k.ammo))
            if (a->low > 0 && a->count <= a->low) chip(c, ("Ammo low: " + thousands(a->count)).c_str(), P.primary, P.onPrimary);
        noTaps(c);
    }
    wide(body, LV_SYMBOL_PLUS "  New kit", P.primary, P.onPrimary, [] { openKitEdit(0); });
}
static void openKits() { openPage("Kits", fillKits); }

// ---- ammo

static void openAmmoForm(uint32_t id) {
    const Ammo *a = ammoById(id);
    aform = a ? *a : Ammo{0, "", "", 0, 0};
    aCount = a ? String(a->count) : "";
    aLow = a && a->low ? String(a->low) : "";
    lv_obj_t *b = ovl(a ? "Edit ammo" : "New ammo", [] { goBack(openAmmo); });
    field(b, "Caliber", "e.g. 9mm", aform.caliber, false, [](const char *t) { aform.caliber = t; });
    field(b, "Load / brand", "e.g. 124 gr FMJ", aform.name, false, [](const char *t) { aform.name = t; });
    field(b, "Rounds on hand", "0", aCount, true, [](const char *t) { aCount = t; });
    field(b, "Warn when at or below", "e.g. 500 (optional)", aLow, true, [](const char *t) { aLow = t; });
    saveButton(b, "Save", [] {
        aform.caliber.trim();
        aform.name.trim();
        if (!aform.caliber.length() && !aform.name.length()) return toast("Give it a caliber or a name.");
        aform.count = std::max(0L, aCount.toInt());
        aform.low = std::max(0L, aLow.toInt());
        if (aform.id) updateAmmo(aform);
        else addAmmo(aform);
        lv_async_call([](void *) { closeOverlay(); }, nullptr);
    });
    if (a)
        wide(b, LV_SYMBOL_TRASH "  Remove", P.surface, P.error, [] {
            confirm("Remove this ammo?", ammoTitle(aform).c_str(), "Remove", [] {
                removeAmmo(aform.id);
                lv_async_call([](void *) { closeOverlay(); }, nullptr);
            });
        });
    finishScrollPage(b);
}

static void ammoSheet(uint32_t id) {
    const Ammo *a = ammoById(id);
    if (!a) return;
    lv_obj_t *s = openSheet((ammoTitle(*a) + ": " + thousands(a->count)).c_str());
    lv_obj_t *r = nullptr;
    int k = 0;
    for (int n : {50, 100, 500, 1000, -50, -100}) {
        if (k++ % 3 == 0) {
            r = row(s, 48);
            lv_obj_set_width(r, LV_PCT(100));
            lv_obj_set_style_pad_column(r, 6, 0);
        }
        lv_obj_t *b = button(r, (n > 0 ? "+" + String(n) : String(n)).c_str(), n > 0 ? P.surfaceVar : P.surface, P.onBg,
                             &font_ui_16, [id, n] {
                                 closeSheet();
                                 adjustAmmo(id, n);
                                 refill();
                             });
        lv_obj_set_height(b, 44);
        lv_obj_set_flex_grow(b, 1);
    }
    sheetButton(s, LV_SYMBOL_EDIT "  Edit or set the count", P.surfaceVar, P.onBg, [id] { openAmmoForm(id); });
}

static void fillAmmo() {
    int64_t total = 0;
    for (auto &a : ammo()) total += a.count;
    lv_obj_t *sc = card(body);
    lv_obj_set_style_border_width(sc, 2, 0);
    lv_obj_set_style_border_color(sc, lowAmmoCount() ? P.primary : P.go, 0);
    label(sc, (thousands(total) + " rounds on hand").c_str(), &font_ui_20, P.onBg);
    String low;
    for (auto &a : ammo())
        if (a.low > 0 && a.count <= a.low) low += (low.length() ? ", " : "") + ammoTitle(a);
    wrapLabel(sc, low.length() ? ("Low: " + low).c_str() : "Nothing low.", &font_ui_14, low.length() ? P.primary : P.onBgDim);
    if (const SafeKit *k = kit(activeKit()))
        if (k->ammo) wrapLabel(sc, ("Strings with " + k->name + " take rounds off its ammo.").c_str(), &font_ui_12, P.onBgDim);
    for (auto &a : ammo()) {
        uint32_t id = a.id;
        lv_obj_t *c = tapCard(body, [id] { ammoSheet(id); });
        lv_obj_set_style_pad_ver(c, 10, 0);
        lv_obj_t *r = row(c);
        lv_obj_t *col = column(r);
        lv_obj_set_flex_grow(col, 1);
        lv_obj_set_width(col, 0);
        label(col, a.caliber.length() ? a.caliber.c_str() : "Ammo", &font_ui_20, P.onBg);
        if (a.name.length()) wrapLabel(col, a.name.c_str(), &font_ui_14, P.onBgDim);
        bool isLow = a.low > 0 && a.count <= a.low;
        label(r, thousands(a.count).c_str(), &font_mono_26, isLow ? P.primary : P.onBg);
        if (isLow) chip(c, ("LOW  \xC2\xB7  warn at " + thousands(a.low)).c_str(), P.primary, P.onPrimary);
        noTaps(c);
    }
    if (ammo().empty()) wrapLabel(body, "No ammo yet. Add each caliber and load you keep.", &font_ui_16, P.onBgDim);
    else wrapLabel(body, "Tap to add or take off rounds.", &font_ui_12, P.onBgDim);
    wide(body, LV_SYMBOL_PLUS "  Add ammo", P.primary, P.onPrimary, [] { openAmmoForm(0); });
}
static void openAmmo() { openPage("Ammo", fillAmmo); }

// ---- maintenance dashboard

static void statBox(lv_obj_t *r, int n, const char *what, lv_color_t col) {
    lv_obj_t *b = card(r);
    lv_obj_set_flex_grow(b, 1);
    lv_obj_set_width(b, 0);
    lv_obj_set_style_pad_all(b, 8, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, n ? col : P.surfaceVar, 0);
    lv_obj_t *v = label(b, String(n).c_str(), &font_ui_28, n ? col : P.onBgDim);
    lv_obj_set_width(v, LV_PCT(100));
    lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *w = label(b, what, &font_ui_12, P.onBgDim);
    lv_obj_set_width(w, LV_PCT(100));
    lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_CENTER, 0);
}

static void fillMaint() {
    int due = 0, soon = 0, ok = 0;
    for (auto &t : tasks()) {
        Due d = status(t).due;
        (d == Due::DUE ? due : d == Due::SOON ? soon : ok)++;
    }
    lv_obj_t *r = row(body);
    lv_obj_set_width(r, LV_PCT(100));
    lv_obj_set_style_pad_column(r, 6, 0);
    statBox(r, due, "DUE", P.error);
    statBox(r, soon, "SOON", P.primary);
    statBox(r, ok, "OK", P.go);
    statBox(r, lowAmmoCount(), "AMMO LOW", P.primary);
    activeKitCard(body);
    if (tasks().empty()) {
        wrapLabel(body, "No maintenance tasks yet. Add a firearm in Inventory: it comes with Clean, Lubricate and Recoil spring tasks.",
                  &font_ui_16, P.onBgDim);
    } else {
        section(body, "Most due first");
        for (const Task *t : tasksByDue()) taskCard(body, *t, true);
        wrapLabel(body, "Tap a task for its item. Hold to remove it.", &font_ui_12, P.onBgDim);
    }
    if (!log().empty()) {
        section(body, "Recent work");
        int n = 0;
        for (auto &l : log()) {
            if (++n > 8) break;
            lv_obj_t *c = card(body);
            lv_obj_set_style_pad_ver(c, 8, 0);
            const Item *it = item(l.item);
            wrapLabel(c, ((it ? itemTitle(*it) + ": " : String("")) + l.text).c_str(), &font_ui_16, P.onBg);
            String w = dateShort(l.at);
            if (l.rounds) w += (w.length() ? "  \xC2\xB7  " : "") + thousands(l.rounds) + " rds";
            if (w.length()) label(c, w.c_str(), &font_ui_12, P.onBgDim);
        }
    }
    wide(body, LV_SYMBOL_SD_CARD "  Export spreadsheets to SD card", P.surfaceVar, P.onBg, exportAll);
    wrapLabel(body, "Inventory, ammo, kits, maintenance and the work log, as CSV files for Excel, Numbers or Google Sheets. The phone app downloads the same files.",
              &font_ui_12, P.onBgDim);
}
static void openMaint() { openPage("Maintenance", fillMaint); }

}  // namespace SafeUI

void safeInventory() { SafeUI::openInventory(); }
void safeKits() { SafeUI::openKits(); }
void safeAmmo() { SafeUI::openAmmo(); }
void safeMaintenance() { SafeUI::openMaint(); }

// ------------------------------------------------------------------ shot scan

namespace ScanUI {
static uint32_t scanId = 0;
static Scan::Detail det;
static bool detOk = false;
static void openList();

static lv_obj_t *disc(lv_obj_t *parent, int cx, int cy, int d, lv_color_t fill, lv_opa_t fillOpa, lv_color_t border, int bw) {
    lv_obj_t *o = plain(parent);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(o, d, d);
    lv_obj_set_pos(o, cx - d / 2, cy - d / 2);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(o, fill, 0);
    lv_obj_set_style_bg_opa(o, fillOpa, 0);
    lv_obj_set_style_border_color(o, border, 0);
    lv_obj_set_style_border_width(o, bw, 0);
    return o;
}

// The target drawn from the scan: rings, the black, and every hole to scale.
static void diagram(lv_obj_t *parent, const Scan::Detail &d) {
    const Scan::TargetType &t = *Scan::targetType(d.s.target);
    const int S = 288;
    float outer = t.ten + (t.rings - 1) * t.step;
    // Zoomed to the shots: the whole target only when they are spread over it.
    float far = 0;
    for (auto &h : d.holes) far = std::max(far, hypotf(h.x, h.y));
    float span = std::max(t.ten * 1.6f, std::min(outer * 1.02f, 2 * far + 4 * d.caliber));
    if (2 * far + d.caliber > span) span = 2 * far + 2 * d.caliber;
    float k = (S - 8) / span;  // px per mm
    lv_obj_t *box = plain(parent);
    lv_obj_set_size(box, S, S);
    lv_obj_set_style_bg_color(box, lv_color_hex(0xF4F1E8), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(box, 10, 0);
    lv_obj_set_style_clip_corner(box, true, 0);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_align(box, LV_ALIGN_TOP_MID, 0);
    int c = S / 2;
    disc(box, c, c, (int)(t.black * k), lv_color_hex(0x151515), LV_OPA_COVER, lv_color_hex(0x151515), 0);
    for (int r = 10 - t.rings + 1; r <= 10; r++) {
        float dia = t.ten + (10 - r) * t.step;
        bool inBlack = dia < t.black - 0.01f;
        int px = std::max(2, (int)(dia * k));
        disc(box, c, c, px, lv_color_black(), LV_OPA_TRANSP, inBlack ? lv_color_hex(0xDDDDDD) : lv_color_hex(0x333333), 1);
    }
    if (t.innerTen > 0) disc(box, c, c, std::max(2, (int)(t.innerTen * k)), lv_color_black(), LV_OPA_TRANSP, lv_color_hex(0xAAAAAA), 1);
    int hd = std::max(7, (int)(d.caliber * k));
    for (auto &h : d.holes) {
        lv_color_t f = h.score >= 9 ? P.go : h.score >= 7 ? P.primary : P.error;
        disc(box, c + (int)(h.x * k), c + (int)(h.y * k), hd, f, LV_OPA_80, h.close ? lv_color_hex(0xFFD400) : lv_color_white(),
             h.close ? 3 : 1);
    }
}

static String pct(int s, int m) { return m ? String(100.0f * s / m, 1) + "%" : String(""); }

static void fillDetail() {
    if (!detOk) {
        wrapLabel(body, "This scan could not be read.", &font_ui_16, P.onBgDim);
        return;
    }
    const Scan::Detail &d = det;
    const Scan::TargetType &t = *Scan::targetType(d.s.target);
    lv_obj_t *hc = card(body);
    lv_obj_t *r = row(hc);
    lv_obj_t *sc = label(r, (String(d.s.score) + " / " + d.s.max).c_str(), &font_ui_28, P.onBg);
    lv_obj_set_flex_grow(sc, 1);
    if (d.s.x) chip(r, (String(d.s.x) + " X").c_str(), P.go, lv_color_white());
    String sub = String(d.s.shots) + " shots  \xC2\xB7  " + pct(d.s.score, d.s.max) + "  \xC2\xB7  group " + String(d.s.group, 1) + " mm";
    wrapLabel(hc, sub.c_str(), &font_ui_14, P.onBgDim);
    String when = dateShort(d.s.at);
    wrapLabel(hc, ((when.length() ? when + "  \xC2\xB7  " : String("")) + t.name).c_str(), &font_ui_14, P.onBgDim);
    diagram(body, d);
    int close = 0;
    for (auto &h : d.holes) close += h.close;
    String mpi;
    if (d.s.shots) {
        auto side = [](float v, const char *neg, const char *pos) {
            return fabsf(v) < 0.5f ? String("") : String(fabsf(v), 1) + " mm " + (v < 0 ? neg : pos);
        };
        String a = side(d.mpiX, "left", "right"), b = side(d.mpiY, "high", "low");
        mpi = a.length() || b.length() ? "Group centre: " + a + (a.length() && b.length() ? ", " : "") + b : "Group centre: dead on";
    }
    if (mpi.length()) wrapLabel(body, mpi.c_str(), &font_ui_14, P.onBg);
    if (close)
        wrapLabel(body, (String(close) + (close == 1 ? " close call" : " close calls") + " (yellow ring): within a whisker of the next ring. Check them on the phone photo.").c_str(),
                  &font_ui_14, P.onBgDim);
    // Scores, highest first
    std::vector<const Scan::Hole *> hs;
    for (auto &h : d.holes) hs.push_back(&h);
    std::sort(hs.begin(), hs.end(), [](const Scan::Hole *a, const Scan::Hole *b) { return a->score * 2 + a->inner > b->score * 2 + b->inner; });
    lv_obj_t *wr = plain(body);
    lv_obj_set_width(wr, LV_PCT(100));
    lv_obj_set_height(wr, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(wr, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(wr, 6, 0);
    lv_obj_set_style_pad_column(wr, 6, 0);
    for (auto *h : hs) {
        String v = h->inner && h->score == 10 ? String("X") : String(h->score);
        chip(wr, v.c_str(), h->close ? lv_color_hex(0xFFD400) : P.surfaceVar, h->close ? lv_color_black() : P.onBg);
    }
    if (d.notes.length()) {
        section(body, "Notes");
        wrapLabel(body, d.notes.c_str(), &font_ui_16, P.onBg);
    }
    wrapLabel(body, d.s.photo ? "The photo is saved on the timer. Open it, edit notes and export a PDF in the phone app's Scan tab."
                              : "No photo saved with this scan.",
              &font_ui_12, P.onBgDim);
    if (!Scan::onCard())
        wide(body, LV_SYMBOL_SD_CARD "  Save hole list to SD card", P.surfaceVar, P.onBg, [] {
            String n = "shot-scan-" + String(scanId) + ".csv";
            toast(Storage::writeExport(n.c_str(), Scan::holesCsv(scanId)) ? ("Saved /stagetimer/" + n).c_str() : "No SD card.");
        });
    wide(body, LV_SYMBOL_TRASH "  Delete scan", P.surface, P.error, [] {
        confirm("Delete this scan?", "The score, notes and photo are removed from the timer.", "Delete", [] {
            Scan::remove(scanId);
            lv_async_call([](void *) { closeOverlay(); }, nullptr);
        });
    });
}

static void openDetail(uint32_t id) {
    scanId = id;
    detOk = Scan::load(id, det);
    openPage(detOk ? det.s.name.c_str() : "Scan", fillDetail, nullptr, openList);
}

static void fillList() {
    const auto &L = Scan::list();
    if (L.empty()) {
        wrapLabel(body,
                  "No targets yet. In the phone app, open the Scan tab, photograph a paper target and save it: the score, "
                  "the holes and the photo are kept here.",
                  &font_ui_16, P.onBgDim);
        return;
    }
    // Trend: score % of the last 20 scans, oldest on the left.
    int n = std::min<int>(20, L.size());
    if (n >= 2) {
        lv_obj_t *cc = card(body);
        label(cc, "Score % over time", &font_ui_14, P.onBgDim);
        lv_obj_t *ch = lv_chart_create(cc);
        lv_obj_set_size(ch, LV_PCT(100), 110);
        lv_chart_set_type(ch, LV_CHART_TYPE_LINE);
        lv_chart_set_point_count(ch, n);
        int lo = 100;
        for (int i = 0; i < n; i++)
            if (L[i].max) lo = std::min(lo, 100 * L[i].score / L[i].max);
        lo = std::max(0, lo / 10 * 10 - 10);
        lv_chart_set_range(ch, LV_CHART_AXIS_PRIMARY_Y, lo, 100);
        lv_chart_set_div_line_count(ch, 3, 0);
        lv_obj_set_style_bg_opa(ch, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(ch, 0, 0);
        lv_obj_set_style_pad_all(ch, 4, 0);
        lv_obj_set_style_line_color(ch, P.divider, LV_PART_MAIN);
        lv_obj_set_style_size(ch, 6, 6, LV_PART_INDICATOR);
        lv_chart_series_t *se = lv_chart_add_series(ch, P.primary, LV_CHART_AXIS_PRIMARY_Y);
        for (int i = n - 1; i >= 0; i--) lv_chart_set_next_value(ch, se, L[i].max ? 100 * L[i].score / L[i].max : 0);
        String r = "Latest " + pct(L[0].score, L[0].max);
        int prev = 0, pn = 0;
        for (int i = 1; i < n; i++)
            if (L[i].max) prev += 1000 * L[i].score / L[i].max, pn++;
        if (pn) r += "  \xC2\xB7  average before it " + String(prev / pn / 10.0f, 1) + "%";
        label(cc, r.c_str(), &font_ui_12, P.onBgDim);
    }
    for (auto &s : L) {
        uint32_t id = s.id;
        lv_obj_t *c = tapCard(body, [id] { openDetail(id); });
        lv_obj_set_style_pad_ver(c, 10, 0);
        lv_obj_t *r = row(c);
        lv_obj_t *t = label(r, s.name.c_str(), &font_ui_20, P.onBg);
        lv_obj_set_flex_grow(t, 1);
        lv_obj_set_width(t, 0);
        lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
        label(r, (String(s.score) + "/" + s.max).c_str(), &font_ui_20, P.primary);
        String sub = dateShort(s.at);
        sub += (sub.length() ? "  \xC2\xB7  " : "") + String(s.shots) + " shots";
        if (s.x) sub += "  \xC2\xB7  " + String(s.x) + " X";
        sub += "  \xC2\xB7  " + String(s.group, 0) + " mm";
        label(c, sub.c_str(), &font_ui_14, P.onBgDim);
        label(c, Scan::targetType(s.target)->name, &font_ui_12, P.onBgDim);
        noTaps(c);
    }
    wrapLabel(body, Scan::onCard() ? "Saved on the SD card in /stagetimer/scans." : "Saved in the timer's memory. Insert an SD card for more room.",
              &font_ui_12, P.onBgDim);
    wide(body, LV_SYMBOL_SD_CARD "  Export all as spreadsheet (CSV)", P.surfaceVar, P.onBg, [] {
        toast(Storage::writeExport("shot-scan.csv", Scan::csv()) ? "Saved /stagetimer/shot-scan.csv" : "No SD card.");
    });
}
static void openList() { openPage("Shot Scan", fillList); }
}  // namespace ScanUI

void shotScan() { ScanUI::openList(); }

// ------------------------------------------------------------------ logbook (save session)

namespace LogUI {
static Logbook::Entry fe;
static String fScore, fNote;
static void (*formBack)() = nullptr;
static void openList();

static String secs(float s) { return String(s, 2) + " s"; }

static void kitSheet() {
    lv_obj_t *s = openSheet("Equipment kit");
    wrapLabel(s, "The string's rounds go to this kit's firearm, accessories and ammo.", &font_ui_14, P.onBgDim);
    for (auto &k : Safe::kits()) {
        bool on = k.id == fe.kit;
        uint32_t id = k.id;
        sheetButton(s, (String(on ? LV_SYMBOL_OK "  " : "") + k.name).c_str(), on ? P.primary : P.surfaceVar,
                    on ? P.onPrimary : P.onBg, [id] {
                        fe.kit = id;
                        refill();
                    });
    }
    sheetButton(s, fe.kit ? "No kit" : LV_SYMBOL_OK "  No kit", P.surfaceVar, P.onBg, [] {
        fe.kit = 0;
        refill();
    });
    if (Safe::kits().empty()) wrapLabel(s, "Make kits in Gun safe, Kits on the home screen.", &font_ui_12, P.onBgDim);
}

static void fillForm() {
    // What the timer filled in
    lv_obj_t *c = card(body);
    String head = dateShort(fe.at);
    head += (head.length() ? "  \xC2\xB7  " : "") + fe.mode;
    label(c, head.c_str(), &font_ui_14, P.onBgDim);
    label(c, fe.what.c_str(), &font_ui_20, P.onBg);
    lv_obj_t *r = row(c);
    lv_obj_t *t = label(r, Fmt::t(fe.time).c_str(), &font_mono_26, P.onBg);
    lv_obj_set_flex_grow(t, 1);
    String sub = String(fe.shots) + (fe.shots == 1 ? " shot" : " shots");
    if (fe.shots) sub += "  \xC2\xB7  first " + secs(fe.first);
    label(r, sub.c_str(), &font_ui_14, P.onBgDim);

    label(body, "Score", &font_ui_14, P.onBgDim);
    textField(body, "Points, e.g. 95", fScore, true, [](const char *x) { fScore = x; });
    const Safe::SafeKit *k = Safe::kit(fe.kit);
    lv_obj_t *kc = tapCard(body, kitSheet);
    label(kc, "Equipment kit", &font_ui_14, P.onBgDim);
    lv_obj_t *kr = row(kc);
    lv_obj_t *kt = label(kr, k ? k->name.c_str() : (fe.kitName.length() && fe.kit ? fe.kitName.c_str() : "None"),
                         &font_ui_16, k ? P.onBg : P.onBgDim);
    lv_obj_set_flex_grow(kt, 1);
    label(kr, LV_SYMBOL_DOWN, &font_ui_14, P.onBgDim);
    if (k) {
        String ks = Safe::kitSummary(*k);
        if (ks.length()) wrapLabel(kc, ks.c_str(), &font_ui_12, P.onBgDim);
    }
    noTaps(kc);
    label(body, "Note", &font_ui_14, P.onBgDim);
    textField(body, "How did it go?", fNote, false, [](const char *x) { fNote = x; });
    wide(body, LV_SYMBOL_SAVE "  Save to the logbook", P.primary, P.onPrimary, [] {
        hideKeyboard();
        String v = fScore;
        v.trim();
        v.replace(',', '.');
        fe.hasScore = v.length() > 0;
        fe.score = v.toFloat();
        fe.note = fNote;
        bool isNew = !fe.id;
        fe.id = Logbook::save(fe);
        toast(isNew ? "Saved to the logbook." : "Saved.");
        lv_async_call([](void *) { closeOverlay(); }, nullptr);
    });
    if (fe.id)
        wide(body, LV_SYMBOL_TRASH "  Delete entry", P.surface, P.error, [] {
            confirm("Delete this entry?", "The string stays in History. Rounds stay with the kit.", "Delete", [] {
                Logbook::remove(fe.id);
                lv_async_call([](void *) { closeOverlay(); }, nullptr);
            });
        });
    wrapLabel(body, "Also on the phone, and in logbook.csv on the SD card.", &font_ui_12, P.onBgDim);
}

static void openForm(const Logbook::Entry &e, void (*back)()) {
    fe = e;
    fScore = e.hasScore ? Fmt::num(e.score) : "";
    fNote = e.note;
    formBack = back;
    openPage(e.id ? "Logbook entry" : "Save session", fillForm, nullptr, back);
}

static void fillList() {
    const auto &L = Logbook::entries();
    if (L.empty()) {
        wrapLabel(body, "No sessions yet. After a string, tap Session on the timer screen to save it here with a score, "
                        "the kit you used and a note.",
                  &font_ui_16, P.onBgDim);
        return;
    }
    int n = 0;
    for (auto &e : L) {
        if (++n > 100) break;
        uint32_t id = e.id;
        lv_obj_t *c = tapCard(body, [id] {
            if (const Logbook::Entry *x = Logbook::get(id)) openForm(*x, openList);
        });
        lv_obj_set_style_pad_ver(c, 10, 0);
        lv_obj_t *r = row(c);
        lv_obj_t *t = label(r, e.what.c_str(), &font_ui_20, P.onBg);
        lv_obj_set_flex_grow(t, 1);
        lv_obj_set_width(t, 0);
        lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
        label(r, Fmt::t(e.time).c_str(), &font_mono_26, P.onBg);
        String sub = dateShort(e.at);
        sub += (sub.length() ? "  \xC2\xB7  " : "") + String(e.shots) + " shots";
        if (e.hasScore) sub += "  \xC2\xB7  " + Fmt::num(e.score) + " pts";
        label(c, sub.c_str(), &font_ui_14, P.onBgDim);
        if (e.kitName.length()) chip(c, e.kitName.c_str(), P.surfaceVar, P.onBg);
        if (e.note.length()) {
            lv_obj_t *nl = label(c, e.note.c_str(), &font_ui_14, P.onBg);
            lv_label_set_long_mode(nl, LV_LABEL_LONG_DOT);
            lv_obj_set_width(nl, LV_PCT(100));
        }
        noTaps(c);
    }
    wide(body, LV_SYMBOL_SD_CARD "  Save logbook.csv to SD card", P.surfaceVar, P.onBg, [] {
        toast(Storage::writeExport("logbook.csv", Logbook::csv()) ? "Saved /stagetimer/logbook.csv" : "No SD card.");
    });
}
static void openList() { openPage("Logbook", fillList); }
}  // namespace LogUI

void saveSession(const ShotString &s) {
    if (const Logbook::Entry *e = Logbook::forString(s.id)) LogUI::openForm(*e, nullptr);
    else LogUI::openForm(Logbook::draft(s), nullptr);
}
void logbook() { LogUI::openList(); }

}  // namespace KitUI
