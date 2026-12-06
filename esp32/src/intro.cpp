#include "intro.h"

#include "drill_art.h"
#include "drills.h"
#include "ui_common.h"

namespace Intro {
using namespace UI;

// Layout (screen 320 x 480). Picture coordinates come from tools/drill_art.py (intro_shooter / intro_target).
static constexpr int SCENE_Y = 196, SHOOTER_X = -6, TARGET_X = 56;
static constexpr int MUZZLE_X = SHOOTER_X + 187, MUZZLE_Y = SCENE_Y + 55;
static constexpr int TARGET_Y = SCENE_Y + 12;
static constexpr int HIT_X = TARGET_X + 200, HIT_Y = TARGET_Y + 75;
static constexpr uint32_t T_SHOT = 2000, T_TITLE = 2350, T_END = 4700;

static lv_obj_t *root = nullptr, *scene = nullptr, *laser = nullptr, *readout = nullptr;
static uint8_t *buf[2] = {nullptr, nullptr};
static lv_image_dsc_t dsc[2];
static lv_timer_t *clock = nullptr;
static uint32_t t0 = 0;
static bool ending = false;
static lv_point_precise_t laserPts[2];

static const lv_color_t BG = lv_color_hex(0x0d0f11), INK = lv_color_hex(0xeceff2), ORANGE = lv_color_hex(0xff6b1a),
                        DIM = lv_color_hex(0x8b939c);

static void setX(void *o, int32_t v) { lv_obj_set_x((lv_obj_t *)o, v); }
static void setY(void *o, int32_t v) { lv_obj_set_y((lv_obj_t *)o, v); }
static void setOpa(void *o, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)o, v, 0); }
static void setW(void *o, int32_t v) { lv_obj_set_width((lv_obj_t *)o, v); }
// Grows or shrinks a circle around the centre stored in its user data (x << 16 | y).
static void setSize(void *o, int32_t v) {
    lv_obj_t *obj = (lv_obj_t *)o;
    uint32_t c = (uint32_t)(uintptr_t)lv_obj_get_user_data(obj);
    lv_obj_set_size(obj, v, v);
    lv_obj_set_pos(obj, (int32_t)(c >> 16) - v / 2, (int32_t)(c & 0xFFFF) - v / 2);
}
static void centreAt(lv_obj_t *o, int x, int y) { lv_obj_set_user_data(o, (void *)(uintptr_t)((x << 16) | y)); }
static void setLaser(void *, int32_t v) {  // v: 0..1000 of the way to the target
    laserPts[1].x = MUZZLE_X + (HIT_X - MUZZLE_X) * v / 1000;
    laserPts[1].y = MUZZLE_Y + (HIT_Y - MUZZLE_Y) * v / 1000;
    lv_line_set_points(laser, laserPts, 2);
}

static void anim(lv_obj_t *o, lv_anim_exec_xcb_t cb, int32_t from, int32_t to, uint32_t delay, uint32_t dur,
                 lv_anim_path_cb_t path = lv_anim_path_ease_out) {
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, cb);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_delay(&a, delay);
    lv_anim_set_duration(&a, dur);
    lv_anim_set_path_cb(&a, path);
    lv_anim_start(&a);
}

static lv_obj_t *picture(uint8_t art, int i, int x, int y) {
    const size_t bytes = (ART_W + 1) / 2 * ART_H;
    buf[i] = (uint8_t *)lv_malloc(bytes);
    if (!buf[i] || !Drills::unpackArt(art, 0, buf[i])) return nullptr;
    lv_image_dsc_t &d = dsc[i];
    memset(&d, 0, sizeof d);
    d.header.magic = LV_IMAGE_HEADER_MAGIC;
    d.header.cf = LV_COLOR_FORMAT_A4;
    d.header.w = ART_W;
    d.header.h = ART_H;
    d.header.stride = (ART_W + 1) / 2;
    d.data_size = bytes;
    d.data = buf[i];
    lv_obj_t *img = lv_image_create(scene);
    lv_image_set_src(img, &d);
    lv_obj_set_pos(img, x, y);
    lv_obj_set_style_image_recolor(img, INK, 0);
    lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
    return img;
}

static lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t c, int radius = 0) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, c, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

static void cleanup() {
    if (clock) lv_timer_delete(clock);
    clock = nullptr;
    if (root) {
        lv_anim_delete(root, nullptr);
        lv_obj_delete(root);
    }
    root = scene = laser = readout = nullptr;
    for (int i = 0; i < 2; i++) {
        lv_image_cache_drop(&dsc[i]);
        lv_free(buf[i]);
        buf[i] = nullptr;
    }
    ending = false;
}

static void finish(uint32_t fadeMs) {
    if (!root || ending) return;
    ending = true;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, root);
    lv_anim_set_exec_cb(&a, setOpa);
    lv_anim_set_values(&a, 255, 0);
    lv_anim_set_duration(&a, fadeMs);
    lv_anim_set_completed_cb(&a, [](lv_anim_t *) { lv_async_call([](void *) { cleanup(); }, nullptr); });
    lv_anim_start(&a);
}

bool active() { return root != nullptr; }
void skip() { finish(200); }

static void tick(lv_timer_t *) {
    if (!root) return;
    uint32_t t = lv_tick_elaps(t0);
    // Shot clock: runs from when the shooter is on aim until the shot.
    if (t >= 1150 && readout) {
        uint32_t ms = (t < T_SHOT ? t : T_SHOT) - 1150;
        char s[12];
        snprintf(s, sizeof s, "%lu.%02lu", (unsigned long)(ms / 1000), (unsigned long)(ms % 1000 / 10));
        lv_label_set_text(readout, s);
        lv_obj_set_style_text_color(readout, t >= T_SHOT ? ORANGE : INK, 0);
        lv_obj_set_style_opa(readout, LV_OPA_COVER, 0);
    }
    if (t >= T_END) finish(450);
}

void play() {
    if (root) return;
    t0 = lv_tick_get();
    root = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, 320, 480);
    lv_obj_set_style_bg_color(root, BG, 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_add_flag(root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(root, [](lv_event_t *) { skip(); }, LV_EVENT_CLICKED, nullptr);

    // Faint range grid
    for (int x = 0; x <= 320; x += 32) lv_obj_set_style_opa(box(root, x, 0, 1, 480, INK), 10, 0);
    for (int y = 0; y <= 480; y += 32) lv_obj_set_style_opa(box(root, 0, y, 320, 1, INK), 10, 0);

    scene = lv_obj_create(root);
    lv_obj_remove_style_all(scene);
    lv_obj_set_size(scene, 320, 480);
    lv_obj_remove_flag(scene, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(scene, LV_OBJ_FLAG_SCROLLABLE);

    // Ground line draws across, then the shooter and target slide in.
    lv_obj_t *ground = box(scene, 0, SCENE_Y + 124, 0, 3, DIM, 1);
    anim(ground, setW, 0, 320, 0, 450);
    lv_obj_t *shooter = picture(ART_INTRO_SHOOTER, 0, SHOOTER_X, SCENE_Y);
    lv_obj_t *target = picture(ART_INTRO_TARGET, 1, TARGET_X, TARGET_Y);
    if (shooter) {
        lv_obj_set_style_opa(shooter, 0, 0);
        anim(shooter, setX, SHOOTER_X - 140, SHOOTER_X, 150, 750);
        anim(shooter, setOpa, 0, 255, 150, 500);
    }
    if (target) {
        lv_obj_set_style_opa(target, 0, 0);
        anim(target, setX, TARGET_X + 180, TARGET_X, 350, 750);
        anim(target, setOpa, 0, 255, 350, 500);
    }

    // Aim line from the muzzle to the target.
    laserPts[0].x = MUZZLE_X;
    laserPts[0].y = MUZZLE_Y;
    laserPts[1] = laserPts[0];
    laser = lv_line_create(scene);
    lv_line_set_points(laser, laserPts, 2);
    lv_obj_set_style_line_color(laser, ORANGE, 0);
    lv_obj_set_style_line_width(laser, 2, 0);
    lv_obj_set_style_line_dash_width(laser, 6, 0);
    lv_obj_set_style_line_dash_gap(laser, 5, 0);
    lv_obj_set_style_line_opa(laser, LV_OPA_80, 0);
    anim(laser, setLaser, 0, 1000, 1150, 600, lv_anim_path_ease_in_out);
    anim(laser, setOpa, 255, 0, T_SHOT, 60, lv_anim_path_step);

    // Reticle closes in on the target.
    lv_obj_t *ret = lv_obj_create(scene);
    lv_obj_remove_style_all(ret);
    lv_obj_set_style_radius(ret, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_color(ret, ORANGE, 0);
    lv_obj_set_style_border_width(ret, 2, 0);
    lv_obj_set_style_border_opa(ret, LV_OPA_COVER, 0);
    lv_obj_set_size(ret, 90, 90);
    lv_obj_set_pos(ret, HIT_X - 45, HIT_Y - 45);
    centreAt(ret, HIT_X, HIT_Y);
    lv_obj_set_style_opa(ret, 0, 0);
    anim(ret, setOpa, 0, 255, 1300, 200);
    anim(ret, setSize, 90, 26, 1300, 650, lv_anim_path_ease_in_out);
    anim(ret, setOpa, 255, 0, T_SHOT, 120);

    // The shot: muzzle flash, a kick of the whole scene, the hit and a ripple.
    lv_obj_t *flash = box(scene, MUZZLE_X - 2, MUZZLE_Y - 2, 4, 4, ORANGE, LV_RADIUS_CIRCLE);
    centreAt(flash, MUZZLE_X, MUZZLE_Y);
    lv_obj_set_style_opa(flash, 0, 0);
    anim(flash, setOpa, 255, 255, T_SHOT, 1, lv_anim_path_step);
    anim(flash, setSize, 4, 30, T_SHOT, 90);
    anim(flash, setOpa, 255, 0, T_SHOT + 90, 160);
    anim(scene, setX, -7, 0, T_SHOT, 260, lv_anim_path_bounce);

    lv_obj_t *hit = lv_obj_create(scene);
    lv_obj_remove_style_all(hit);
    lv_obj_set_size(hit, 20, 20);
    lv_obj_set_pos(hit, HIT_X - 10, HIT_Y - 10);
    static lv_point_precise_t a1[2] = {{0, 0}, {20, 20}}, a2[2] = {{0, 20}, {20, 0}};
    for (auto *pts : {a1, a2}) {
        lv_obj_t *l = lv_line_create(hit);
        lv_line_set_points(l, pts, 2);
        lv_obj_set_style_line_color(l, ORANGE, 0);
        lv_obj_set_style_line_width(l, 4, 0);
        lv_obj_set_style_line_rounded(l, true, 0);
    }
    lv_obj_set_style_opa(hit, 0, 0);
    anim(hit, setOpa, 0, 255, T_SHOT + 40, 60, lv_anim_path_step);
    lv_obj_t *ripple = lv_obj_create(scene);
    lv_obj_remove_style_all(ripple);
    lv_obj_set_style_radius(ripple, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_color(ripple, ORANGE, 0);
    lv_obj_set_style_border_width(ripple, 3, 0);
    lv_obj_set_style_border_opa(ripple, LV_OPA_COVER, 0);
    lv_obj_set_size(ripple, 10, 10);
    lv_obj_set_pos(ripple, HIT_X - 5, HIT_Y - 5);
    centreAt(ripple, HIT_X, HIT_Y);
    lv_obj_set_style_opa(ripple, 0, 0);
    anim(ripple, setOpa, 255, 0, T_SHOT + 40, 600);
    anim(ripple, setSize, 10, 110, T_SHOT + 40, 600);

    // Title: STAGE in white, TIMER in orange, a bar and the tagline.
    const char *words[2] = {"STAGE", "TIMER"};
    for (int i = 0; i < 2; i++) {
        lv_obj_t *t = lv_label_create(root);
        lv_label_set_text(t, words[i]);
        lv_obj_set_style_text_font(t, &font_ui_48, 0);
        lv_obj_set_style_text_color(t, i ? ORANGE : INK, 0);
        lv_obj_set_style_text_letter_space(t, 6, 0);
        lv_obj_set_width(t, 320);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_opa(t, 0, 0);
        int y = 28 + i * 54;
        anim(t, setOpa, 0, 255, T_TITLE + i * 180, 350);
        anim(t, setY, y + 22, y, T_TITLE + i * 180, 450);
    }

    lv_obj_t *bar = box(root, 160, 148, 0, 4, ORANGE, 2);
    anim(bar, setW, 0, 120, T_TITLE + 400, 450);
    anim(bar, setX, 160, 100, T_TITLE + 400, 450);

    lv_obj_t *sub = lv_label_create(root);
    lv_label_set_text(sub, "SHOT TIMER  \xC2\xB7  DRILLS  \xC2\xB7  SCORING");
    lv_obj_set_style_text_font(sub, &font_ui_14, 0);
    lv_obj_set_style_text_color(sub, DIM, 0);
    lv_obj_set_style_text_letter_space(sub, 2, 0);
    lv_obj_set_width(sub, 320);
    lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_y(sub, 162);
    lv_obj_set_style_opa(sub, 0, 0);
    anim(sub, setOpa, 0, 255, T_TITLE + 600, 450);

    // Shot clock under the scene
    readout = lv_label_create(root);
    lv_label_set_text(readout, "0.00");
    lv_obj_set_style_text_font(readout, &font_mono_96, 0);
    lv_obj_set_width(readout, 320);
    lv_obj_set_style_text_align(readout, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_y(readout, 340);
    lv_obj_set_style_opa(readout, 0, 0);

    lv_obj_t *hint = lv_label_create(root);
    lv_label_set_text(hint, "tap to skip");
    lv_obj_set_style_text_font(hint, &font_ui_12, 0);
    lv_obj_set_style_text_color(hint, DIM, 0);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -10);

    clock = lv_timer_create(tick, 30, nullptr);
}
}  // namespace Intro
