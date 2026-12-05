#include "ui_common.h"

#include "storage.h"
#include "timer.h"

namespace UI {

Palette P;

void makePalette(bool outdoor) {
    if (outdoor) {
        P.bg = lv_color_hex(0xFFFFFF);
        P.surface = lv_color_hex(0xF2F2F2);
        P.surfaceVar = lv_color_hex(0xDDDDDD);
        P.onBg = lv_color_hex(0x000000);
        P.onBgDim = lv_color_hex(0x555555);
        P.primary = lv_color_hex(0xBF360C);
        P.secondary = lv_color_hex(0xE65100);
        P.onPrimary = lv_color_hex(0xFFFFFF);
        P.error = lv_color_hex(0xC62828);
        P.divider = lv_color_hex(0xE6E6E6);
    } else {
        P.bg = lv_color_hex(0x000000);
        P.surface = lv_color_hex(0x161616);
        P.surfaceVar = lv_color_hex(0x2C2C2C);
        P.onBg = lv_color_hex(0xFFFFFF);
        P.onBgDim = lv_color_hex(0xA0A0A0);
        P.primary = lv_color_hex(0xFF9800);
        P.secondary = lv_color_hex(0xFFB74D);
        P.onPrimary = lv_color_hex(0x000000);
        P.error = lv_color_hex(0xFF5252);
        P.divider = lv_color_hex(0x262626);
    }
    P.go = lv_color_hex(0x2E7D32);
    P.stop = lv_color_hex(0xC62828);
}

// ------------------------------------------------------------------ settings

static TimerSettings settingsCopy;
static uint32_t sVersion = 1;
static bool dirty = false;
static uint32_t changedAt = 0;
static bool rebuild = false;

TimerSettings &S() { return settingsCopy; }

void settingsChanged() {
    Timer::updateSettings(settingsCopy);
    sVersion++;
    dirty = true;
    changedAt = millis();
}

uint32_t settingsVersion() { return sVersion; }
void requestRebuild() { rebuild = true; }

// Called by ui.cpp
bool takeRebuild() {
    bool r = rebuild;
    rebuild = false;
    return r;
}

void saveSettingsIfIdle(bool force) {
    if (dirty && (force || millis() - changedAt > 3000)) {
        Storage::saveSettings(settingsCopy);
        dirty = false;
    }
}

// ------------------------------------------------------------------ building blocks

lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color) {
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    return l;
}

lv_obj_t *wrapLabel(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color) {
    lv_obj_t *l = label(parent, text, font, color);
    lv_obj_set_width(l, LV_PCT(100));
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    return l;
}

lv_obj_t *plain(lv_obj_t *parent) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    return o;
}

lv_obj_t *row(lv_obj_t *parent, int height) {
    lv_obj_t *r = plain(parent);
    lv_obj_set_size(r, LV_PCT(100), height);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 8, 0);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    return r;
}

lv_obj_t *column(lv_obj_t *parent) {
    lv_obj_t *c = plain(parent);
    lv_obj_set_size(c, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(c, 4, 0);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    return c;
}

lv_obj_t *card(lv_obj_t *parent) {
    lv_obj_t *c = column(parent);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(c, P.surface, 0);
    lv_obj_set_style_radius(c, 10, 0);
    lv_obj_set_style_pad_all(c, 10, 0);
    lv_obj_set_style_pad_row(c, 6, 0);
    return c;
}

lv_obj_t *divider(lv_obj_t *parent) {
    lv_obj_t *d = plain(parent);
    lv_obj_set_size(d, LV_PCT(100), 1);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(d, P.divider, 0);
    return d;
}

// Callbacks with captured state, freed with the object.
struct Cb {
    lv_event_code_t code;
    std::function<void(lv_event_t *)> fn;
};

static void cbTrampoline(lv_event_t *e) {
    Cb *c = (Cb *)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == c->code) c->fn(e);
    if (code == LV_EVENT_DELETE) delete c;
}

void on(lv_obj_t *obj, lv_event_code_t code, std::function<void(lv_event_t *)> fn) {
    lv_obj_add_event_cb(obj, cbTrampoline, LV_EVENT_ALL, new Cb{code, fn});
}

lv_obj_t *button(lv_obj_t *parent, const char *text, lv_color_t bg, lv_color_t fg, const lv_font_t *font,
                 std::function<void()> click) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_style_bg_color(b, bg, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_t *l = label(b, text, font, fg);
    lv_obj_center(l);
    if (click) on(b, LV_EVENT_CLICKED, [click](lv_event_t *) { click(); });
    return b;
}

lv_obj_t *buttonLabel(lv_obj_t *b) { return lv_obj_get_child(b, 0); }

// ------------------------------------------------------------------ scroll pages and the keyboard

static constexpr uint32_t SCROLL_MAGIC = 0x5C40115C;
struct ScrollInfo {
    uint32_t magic;
    lv_obj_t *spacer;
};

lv_obj_t *scrollPage(lv_obj_t *parent) {
    lv_obj_t *pg = plain(parent);
    lv_obj_set_width(pg, LV_PCT(100));
    lv_obj_set_flex_grow(pg, 1);
    lv_obj_set_flex_flow(pg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_hor(pg, 12, 0);
    lv_obj_set_style_pad_ver(pg, 8, 0);
    lv_obj_set_style_pad_row(pg, 10, 0);
    lv_obj_set_scroll_dir(pg, LV_DIR_VER);
    ScrollInfo *si = new ScrollInfo{SCROLL_MAGIC, nullptr};
    lv_obj_set_user_data(pg, si);
    on(pg, LV_EVENT_DELETE, [si](lv_event_t *) { delete si; });
    return pg;
}

void finishScrollPage(lv_obj_t *pg) {
    ScrollInfo *si = (ScrollInfo *)lv_obj_get_user_data(pg);
    lv_obj_t *sp = plain(pg);
    lv_obj_set_size(sp, LV_PCT(100), 0);
    if (si && si->magic == SCROLL_MAGIC) si->spacer = sp;
}

static lv_obj_t *findSpacer(lv_obj_t *o) {
    for (; o; o = lv_obj_get_parent(o)) {
        ScrollInfo *si = (ScrollInfo *)lv_obj_get_user_data(o);
        if (si && si->magic == SCROLL_MAGIC) return si->spacer;
    }
    return nullptr;
}

static lv_obj_t *keyboard = nullptr;
static lv_obj_t *kbSpacer = nullptr;

void hideKeyboard() {
    if (!keyboard) return;
    lv_obj_t *ta = lv_keyboard_get_textarea(keyboard);
    if (ta) lv_obj_remove_state(ta, LV_STATE_FOCUSED);
    lv_keyboard_set_textarea(keyboard, nullptr);
    lv_obj_add_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
    if (kbSpacer) lv_obj_set_height(kbSpacer, 0);
    kbSpacer = nullptr;
}

static void ensureKeyboard() {
    if (keyboard) return;
    keyboard = lv_keyboard_create(lv_layer_top());
    lv_obj_set_size(keyboard, 320, 200);
    lv_obj_align(keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(
        keyboard, [](lv_event_t *) { hideKeyboard(); }, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(
        keyboard, [](lv_event_t *) { hideKeyboard(); }, LV_EVENT_CANCEL, nullptr);
}

lv_obj_t *textField(lv_obj_t *parent, const char *placeholder, const String &value, bool numeric,
                    std::function<void(const char *)> changed) {
    lv_obj_t *ta = lv_textarea_create(parent);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_placeholder_text(ta, placeholder);
    lv_textarea_set_text(ta, value.c_str());
    lv_obj_set_width(ta, LV_PCT(100));
    lv_obj_set_style_text_font(ta, &lv_font_montserrat_20, 0);
    if (numeric) lv_textarea_set_accepted_chars(ta, "0123456789., ");
    on(ta, LV_EVENT_CLICKED, [ta, numeric](lv_event_t *) {
        ensureKeyboard();
        lv_keyboard_set_mode(keyboard, numeric ? LV_KEYBOARD_MODE_NUMBER : LV_KEYBOARD_MODE_TEXT_LOWER);
        lv_keyboard_set_textarea(keyboard, ta);
        lv_obj_remove_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_obj_t *sp = findSpacer(ta);
        if (sp) {
            kbSpacer = sp;
            lv_obj_set_height(kbSpacer, 210);
        }
        lv_obj_scroll_to_view_recursive(ta, LV_ANIM_ON);
    });
    on(ta, LV_EVENT_VALUE_CHANGED, [ta, changed](lv_event_t *) { changed(lv_textarea_get_text(ta)); });
    return ta;
}

// ------------------------------------------------------------------ overlay

static lv_obj_t *overlay = nullptr;
static std::function<void()> overlayClose;

bool overlayOpen() { return overlay != nullptr; }

void closeOverlay() {
    hideKeyboard();
    if (!overlay) return;
    lv_obj_t *o = overlay;
    overlay = nullptr;
    auto cb = overlayClose;
    overlayClose = nullptr;
    lv_obj_delete_async(o);
    if (cb) cb();
}

lv_obj_t *openOverlay(const char *title, std::function<void()> onClose, lv_obj_t **headerRight) {
    hideKeyboard();
    if (overlay) {
        auto cb = overlayClose;
        overlayClose = nullptr;
        lv_obj_delete(overlay);
        overlay = nullptr;
        if (cb) cb();
    }
    overlay = lv_obj_create(lv_screen_active());
    overlayClose = onClose;
    lv_obj_set_size(overlay, 320, 480);
    lv_obj_set_pos(overlay, 0, 0);
    lv_obj_set_style_radius(overlay, 0, 0);
    lv_obj_set_style_border_width(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, P.bg, 0);
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_set_style_pad_row(overlay, 0, 0);
    lv_obj_set_flex_flow(overlay, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *top = row(overlay, 52);
    lv_obj_set_style_bg_opa(top, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(top, P.surface, 0);
    lv_obj_set_style_pad_hor(top, 6, 0);
    lv_obj_t *back = button(top, LV_SYMBOL_LEFT, P.surfaceVar, P.onBg, &lv_font_montserrat_20,
                            [] { lv_async_call([](void *) { closeOverlay(); }, nullptr); });
    lv_obj_set_size(back, 48, 42);
    lv_obj_t *t = label(top, title, &lv_font_montserrat_20, P.onBg);
    lv_obj_set_flex_grow(t, 1);
    lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
    if (headerRight) *headerRight = top;
    return scrollPage(overlay);
}

// ------------------------------------------------------------------ toast and confirm

static lv_obj_t *toastObj = nullptr;
static lv_timer_t *toastTimer = nullptr;

void toast(const char *msg) {
    if (!toastObj) {
        toastObj = lv_label_create(lv_layer_top());
        lv_obj_set_style_bg_opa(toastObj, LV_OPA_90, 0);
        lv_obj_set_style_pad_all(toastObj, 12, 0);
        lv_obj_set_style_radius(toastObj, 10, 0);
        lv_obj_set_width(toastObj, 290);
        lv_label_set_long_mode(toastObj, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(toastObj, &lv_font_montserrat_16, 0);
        lv_obj_align(toastObj, LV_ALIGN_BOTTOM_MID, 0, -96);
    }
    lv_obj_set_style_bg_color(toastObj, P.onBg, 0);
    lv_obj_set_style_text_color(toastObj, P.bg, 0);
    lv_label_set_text(toastObj, msg);
    lv_obj_remove_flag(toastObj, LV_OBJ_FLAG_HIDDEN);
    if (toastTimer) lv_timer_delete(toastTimer);
    toastTimer = lv_timer_create(
        [](lv_timer_t *) {
            if (toastObj) lv_obj_add_flag(toastObj, LV_OBJ_FLAG_HIDDEN);
            toastTimer = nullptr;
        },
        2800, nullptr);
    lv_timer_set_repeat_count(toastTimer, 1);
}

void confirm(const char *title, const char *text, const char *okText, std::function<void()> ok) {
    lv_obj_t *mb = lv_msgbox_create(nullptr);
    lv_msgbox_add_title(mb, title);
    lv_msgbox_add_text(mb, text);
    lv_obj_t *b1 = lv_msgbox_add_footer_button(mb, okText);
    lv_obj_t *b2 = lv_msgbox_add_footer_button(mb, "Cancel");
    on(b1, LV_EVENT_CLICKED, [mb, ok](lv_event_t *) {
        lv_msgbox_close_async(mb);
        ok();
    });
    on(b2, LV_EVENT_CLICKED, [mb](lv_event_t *) { lv_msgbox_close_async(mb); });
}

// ------------------------------------------------------------------ settings rows

lv_obj_t *section(lv_obj_t *parent, const char *title) {
    lv_obj_t *l = label(parent, title, &lv_font_montserrat_16, P.primary);
    lv_obj_set_style_pad_top(l, 8, 0);
    return l;
}

static lv_obj_t *titleBlock(lv_obj_t *parent, const char *title, const char *hint) {
    lv_obj_t *c = column(parent);
    lv_obj_set_style_pad_row(c, 2, 0);
    wrapLabel(c, title, &lv_font_montserrat_16, P.onBg);
    if (hint) wrapLabel(c, hint, &lv_font_montserrat_12, P.onBgDim);
    return c;
}

lv_obj_t *stepper(lv_obj_t *parent, const char *title, const char *hint, float *value, float step, float lo, float hi,
                  std::function<String(float)> fmt, std::function<void()> after) {
    lv_obj_t *box = column(parent);
    lv_obj_set_style_pad_row(box, 6, 0);
    titleBlock(box, title, hint);
    lv_obj_t *r = row(box, 46);
    lv_obj_t *minus = button(r, LV_SYMBOL_MINUS, P.surfaceVar, P.onBg, &lv_font_montserrat_20, nullptr);
    lv_obj_set_size(minus, 64, 44);
    lv_obj_t *val = label(r, fmt(*value).c_str(), &lv_font_montserrat_24, P.onBg);
    lv_obj_set_flex_grow(val, 1);
    lv_obj_set_style_text_align(val, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *plus = button(r, LV_SYMBOL_PLUS, P.surfaceVar, P.onBg, &lv_font_montserrat_20, nullptr);
    lv_obj_set_size(plus, 64, 44);
    auto change = [=](float d) {
        float v = *value + d;
        v = roundf(v / step) * step;
        *value = constrain(v, lo, hi);
        lv_label_set_text(val, fmt(*value).c_str());
        settingsChanged();
        if (after) after();
    };
    on(minus, LV_EVENT_SHORT_CLICKED, [=](lv_event_t *) { change(-step); });
    on(plus, LV_EVENT_SHORT_CLICKED, [=](lv_event_t *) { change(step); });
    on(minus, LV_EVENT_LONG_PRESSED_REPEAT, [=](lv_event_t *) { change(-step); });
    on(plus, LV_EVENT_LONG_PRESSED_REPEAT, [=](lv_event_t *) { change(step); });
    divider(parent);
    return val;
}

struct IntShadow {
    int *target;
    float v;
};

lv_obj_t *intStepper(lv_obj_t *parent, const char *title, const char *hint, int *value, int step, int lo, int hi,
                     std::function<String(int)> fmt, std::function<void()> after) {
    IntShadow *sh = new IntShadow{value, (float)*value};
    lv_obj_t *val = stepper(
        parent, title, hint, &sh->v, step, lo, hi,
        [sh, fmt](float v) {
            *sh->target = (int)lroundf(v);
            return fmt(*sh->target);
        },
        after);
    on(val, LV_EVENT_DELETE, [sh](lv_event_t *) { delete sh; });
    return val;
}

lv_obj_t *switchRow(lv_obj_t *parent, const char *title, const char *hint, bool *value, std::function<void()> after) {
    lv_obj_t *r = row(parent);
    lv_obj_t *c = titleBlock(r, title, hint);
    lv_obj_set_width(c, 0);
    lv_obj_set_flex_grow(c, 1);
    lv_obj_t *sw = lv_switch_create(r);
    lv_obj_set_size(sw, 60, 32);
    if (*value) lv_obj_add_state(sw, LV_STATE_CHECKED);
    on(sw, LV_EVENT_VALUE_CHANGED, [sw, value, after](lv_event_t *) {
        *value = lv_obj_has_state(sw, LV_STATE_CHECKED);
        settingsChanged();
        if (after) after();
    });
    divider(parent);
    return sw;
}

lv_obj_t *dropdownRow(lv_obj_t *parent, const char *title, const char *options, int selected,
                      std::function<void(int)> changed) {
    lv_obj_t *box = column(parent);
    lv_obj_set_style_pad_row(box, 6, 0);
    label(box, title, &lv_font_montserrat_16, P.onBg);
    lv_obj_t *dd = lv_dropdown_create(box);
    lv_obj_set_width(dd, LV_PCT(100));
    lv_obj_set_style_text_font(dd, &lv_font_montserrat_20, 0);
    lv_dropdown_set_options(dd, options);
    lv_dropdown_set_selected(dd, selected);
    on(dd, LV_EVENT_VALUE_CHANGED, [dd, changed](lv_event_t *) { changed((int)lv_dropdown_get_selected(dd)); });
    divider(parent);
    return dd;
}

// ------------------------------------------------------------------ meter

static constexpr int METER_MIN_DB = -60;

lv_obj_t *meter(lv_obj_t *parent, lv_obj_t **thrMarker) {
    lv_obj_t *wrap = plain(parent);
    lv_obj_set_size(wrap, LV_PCT(100), 16);
    lv_obj_remove_flag(wrap, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *bar = lv_bar_create(wrap);
    lv_obj_set_size(bar, LV_PCT(100), 16);
    lv_bar_set_range(bar, METER_MIN_DB, 0);
    lv_bar_set_value(bar, METER_MIN_DB, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, P.surfaceVar, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, P.primary, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, 4, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 4, LV_PART_INDICATOR);
    lv_obj_set_style_anim_duration(bar, 0, 0);
    lv_obj_t *m = plain(wrap);
    lv_obj_set_size(m, 3, 16);
    lv_obj_set_style_bg_opa(m, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(m, P.onBg, 0);
    lv_obj_set_user_data(m, nullptr);
    *thrMarker = m;
    return bar;
}

void setMeter(lv_obj_t *bar, lv_obj_t *marker, float db, float thrDb) {
    int v = (int)constrain(db, (float)METER_MIN_DB, 0.0f);
    lv_bar_set_value(bar, v, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, db >= thrDb ? P.stop : P.primary, LV_PART_INDICATOR);
    // Threshold line: only re-placed when the threshold changes (layout updates are costly).
    intptr_t key = (intptr_t)lroundf(thrDb * 10) + 100000;
    if ((intptr_t)lv_obj_get_user_data(marker) == key) return;
    lv_obj_set_user_data(marker, (void *)key);
    lv_obj_update_layout(bar);
    int w = lv_obj_get_width(bar);
    float f = constrain((thrDb - METER_MIN_DB) / (float)(-METER_MIN_DB), 0.0f, 1.0f);
    lv_obj_set_x(marker, (int)(f * (w - 3)));
}

void resetCommon() {
    hideKeyboard();
    if (keyboard) {
        lv_obj_delete(keyboard);
        keyboard = nullptr;
    }
    if (toastObj) {
        lv_obj_delete(toastObj);
        toastObj = nullptr;
    }
    if (toastTimer) {
        lv_timer_delete(toastTimer);
        toastTimer = nullptr;
    }
    overlay = nullptr;
    overlayClose = nullptr;
}

}  // namespace UI
