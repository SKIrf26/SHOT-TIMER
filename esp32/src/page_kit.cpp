// Range kit screens: Fix later, Supplies & batteries, Pack list, Scorecard and the gear profile picker.
// Each is a full-screen overlay that redraws itself when the data changes (also from the phone app).
#include "kit.h"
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
    shownVer = Kit::version();
    fillFn();
    finishScrollPage(body);
    lv_obj_update_layout(body);
    lv_obj_scroll_to_y(body, y, LV_ANIM_OFF);
}
static void later() { lv_async_call([](void *) { refill(); }, nullptr); }

static lv_obj_t *openPage(const char *title, void (*fill)(), lv_obj_t **header = nullptr) {
    body = openOverlay(title, stopPoll, header);
    fillFn = fill;
    refill();
    poll = lv_timer_create(
        [](lv_timer_t *) {
            static int lastState = 0;
            int st = Kit::recording() ? 1 : Kit::savingVoice() ? 2 : Kit::playing() ? 3 : 0;
            if (Kit::version() != shownVer || st != lastState) {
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
    wrapLabel(body, "One tap saves the flag against the stage above. See them all in Fix later on the home screen.",
              &font_ui_12, P.onBgDim);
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
        lv_obj_t *db = button(br, LV_SYMBOL_TRASH, P.surfaceVar, P.error, &font_ui_16, [id] {
            confirm("Delete this flag?", "It will be gone from the timer and the phone app.", "Delete", [id] {
                Kit::removeIssue(id);
                later();
            });
        });
        lv_obj_set_size(db, 52, 40);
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

}  // namespace KitUI
