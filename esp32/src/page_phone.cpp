// Phone link: the timer's own Wi-Fi hotspot with a phone app (settings, drills and lessons, history).
// A QR code joins the network; the app then opens by itself on most phones (captive portal).
#include "ui_pages.h"
#include "webexport.h"

namespace PhoneLink {
using namespace UI;

static lv_obj_t *body = nullptr;

static lv_obj_t *qr(lv_obj_t *parent, const String &data, int size) {
    lv_obj_t *q = lv_qrcode_create(parent);
    lv_qrcode_set_size(q, size);
    lv_qrcode_set_dark_color(q, lv_color_black());
    lv_qrcode_set_light_color(q, lv_color_white());
    lv_qrcode_update(q, data.c_str(), data.length());
    lv_obj_set_style_border_color(q, lv_color_white(), 0);
    lv_obj_set_style_border_width(q, 6, 0);
    return q;
}

static void fill() {
    if (!body) return;
    lv_obj_clean(body);
    bool on = WebExport::running();
    if (!on) {
        wrapLabel(body,
                  "Turn on the phone link to change settings, read the drill lessons and download your history "
                  "from your phone. The timer makes its own Wi-Fi network; no internet is needed.",
                  &font_ui_16, P.onBg);
        lv_obj_t *b = button(body, LV_SYMBOL_WIFI "  Turn on phone link", P.primary, P.onPrimary, &font_ui_20, [] {
            WebExport::start();
            lv_async_call([](void *) { fill(); }, nullptr);
        });
        lv_obj_set_size(b, LV_PCT(100), 56);
        wrapLabel(body, "Shots can't be timed while the phone link is on, so turn it off before you shoot.",
                  &font_ui_14, P.onBgDim);
    } else {
        lv_obj_t *st = label(body, LV_SYMBOL_WIFI "  Phone link is on", &font_ui_20, P.go);
        (void)st;
        label(body, "1. SCAN TO JOIN", &font_ui_14, P.primary);
        String wifi = "WIFI:T:WPA;S:" + WebExport::ssid() + ";P:" + WebExport::password() + ";;";
        lv_obj_t *q = qr(body, wifi, 170);
        lv_obj_set_style_align(q, LV_ALIGN_CENTER, 0);
        String t = "Or join " + WebExport::ssid() + ", password " + WebExport::password() + ".";
        wrapLabel(body, t.c_str(), &font_ui_14, P.onBg);
        label(body, "2. OPEN THE APP", &font_ui_14, P.primary);
        String t2 = "It opens by itself on most phones. If not, open " + WebExport::url() + " in the browser.";
        wrapLabel(body, t2.c_str(), &font_ui_14, P.onBg);
        lv_obj_t *b = button(body, "Turn off phone link", P.surfaceVar, P.onBg, &font_ui_16, [] {
            WebExport::stop();
            lv_async_call([](void *) { fill(); }, nullptr);
        });
        lv_obj_set_size(b, LV_PCT(100), 48);
    }
    finishScrollPage(body);
}

void open() {
    body = openOverlay("Phone link", [] { body = nullptr; });
    lv_obj_set_flex_align(body, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    fill();
}
}  // namespace PhoneLink
