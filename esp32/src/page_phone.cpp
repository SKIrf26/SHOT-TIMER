// Phone link. Two ways to connect the phone app (settings, drills and lessons, history):
//  - Join my phone's hotspot (recommended): the phone keeps its internet, so drill video links work.
//  - The timer's own Wi-Fi: works anywhere, but the phone has no internet while it is joined.
#include "storage.h"
#include "ui_pages.h"
#include "webexport.h"

namespace PhoneLink {
using namespace UI;
using WebExport::Link;

static lv_obj_t *body = nullptr;
static lv_timer_t *poll = nullptr;
static Link shown = Link::OFF;
static String editSsid, editPass;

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

static void fill();
static void later() { lv_async_call([](void *) { fill(); }, nullptr); }

static void joinPhone() {
    hideKeyboard();
    Storage::setHotspot(editSsid, editPass);
    if (!editSsid.length()) {
        toast("Type your phone hotspot's name first.");
        return;
    }
    WebExport::join(editSsid, editPass);
    later();
}

static lv_obj_t *wideButton(const char *t, lv_color_t bg, lv_color_t fg, std::function<void()> fn, int h = 52) {
    lv_obj_t *b = button(body, t, bg, fg, &font_ui_16, fn);
    lv_obj_set_size(b, LV_PCT(100), h);
    return b;
}

static void fill() {
    if (!body) return;
    hideKeyboard();
    lv_obj_clean(body);
    Link st = WebExport::link();
    shown = st;
    switch (st) {
        case Link::OFF:
        case Link::FAILED: {
            if (st == Link::FAILED && WebExport::apStartFailed()) {
                String t = "The timer's Wi-Fi didn't start (" + String(WebExport::freeRamKb()) +
                           " KB memory free). Restart the timer and try again.";
                wrapLabel(body, t.c_str(), &font_ui_16, P.error);
            } else if (st == Link::FAILED) {
                String t = "Couldn't join " + WebExport::ssid() +
                           ". Check that the phone's hotspot is on and the name and password are right.";
                wrapLabel(body, t.c_str(), &font_ui_16, P.error);
            } else {
                wrapLabel(body, "Change settings, read the drill lessons and get your history on your phone.",
                          &font_ui_16, P.onBg);
            }
            section(body, "Join my phone's hotspot (best)");
            wrapLabel(body,
                      "Turn on your phone's personal hotspot and type its name and password here. The phone keeps "
                      "its internet, so the drill video links work.",
                      &font_ui_14, P.onBgDim);
            editSsid = Storage::hotspotSsid();
            editPass = Storage::hotspotPass();
            textField(body, "Hotspot name", editSsid, false, [](const char *t) { editSsid = t; });
            lv_obj_t *pw = textField(body, "Hotspot password", editPass, false, [](const char *t) { editPass = t; });
            lv_textarea_set_password_mode(pw, true);
            wideButton(LV_SYMBOL_WIFI "  Join my phone's hotspot", P.primary, P.onPrimary, joinPhone);
            section(body, "Or use the timer's own Wi-Fi");
            wrapLabel(body, "Works anywhere, but the phone has no internet while it's joined, so videos won't open.",
                      &font_ui_14, P.onBgDim);
            wideButton("Start the timer's Wi-Fi", P.surfaceVar, P.onBg, [] {
                hideKeyboard();
                WebExport::start();
                later();
            });
            wrapLabel(body, "Shots can't be timed while the phone link is on, so turn it off before you shoot.",
                      &font_ui_14, P.onBgDim);
            break;
        }
        case Link::JOINING: {
            label(body, LV_SYMBOL_REFRESH "  Joining...", &font_ui_20, P.primary);
            String t = "Connecting to " + WebExport::ssid() + ". Keep the phone's hotspot screen open.";
            wrapLabel(body, t.c_str(), &font_ui_16, P.onBg);
            wideButton("Cancel", P.surfaceVar, P.onBg, [] {
                WebExport::stop();
                later();
            });
            break;
        }
        case Link::JOINED: {
            label(body, LV_SYMBOL_OK "  On your phone's hotspot", &font_ui_20, P.go);
            label(body, "SCAN TO OPEN THE APP", &font_ui_14, P.primary);
            qr(body, WebExport::url() + "/", 170);
            String t = "Or open " + WebExport::url() + " (or stagetimer.local) in the phone's browser. Video links "
                       "use the phone's internet.";
            wrapLabel(body, t.c_str(), &font_ui_14, P.onBg);
            wideButton("Turn off phone link", P.surfaceVar, P.onBg, [] {
                WebExport::stop();
                later();
            }, 48);
            break;
        }
        case Link::AP: {
            label(body, LV_SYMBOL_WIFI "  Timer Wi-Fi is on", &font_ui_20, P.go);
            label(body, "1. SCAN TO JOIN", &font_ui_14, P.primary);
            String wifi = "WIFI:T:WPA;S:" + WebExport::ssid() + ";P:" + WebExport::password() + ";;";
            qr(body, wifi, 160);
            String t = "Or join " + WebExport::ssid() + ", password " + WebExport::password() +
                       ". 2. The app opens by itself on most phones, or open " + WebExport::url() + ".";
            wrapLabel(body, t.c_str(), &font_ui_14, P.onBg);
            wrapLabel(body, "No internet on this Wi-Fi: for videos, use your phone's hotspot instead.", &font_ui_14,
                      P.onBgDim);
            wrapLabel(body, "If the page doesn't load: turn off mobile data on the phone, then open the address above.",
                      &font_ui_14, P.onBgDim);
            wideButton("Turn off phone link", P.surfaceVar, P.onBg, [] {
                WebExport::stop();
                later();
            }, 48);
            break;
        }
    }
    finishScrollPage(body);
}

void open() {
    body = openOverlay("Phone link", [] {
        body = nullptr;
        if (poll) lv_timer_delete(poll);
        poll = nullptr;
    });
    lv_obj_set_flex_align(body, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    fill();
    poll = lv_timer_create([](lv_timer_t *) {
        if (body && WebExport::link() != shown) fill();
    }, 400, nullptr);
}
}  // namespace PhoneLink
