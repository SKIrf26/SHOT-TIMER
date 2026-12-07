/* LVGL 9.2 configuration for Stage Timer. Anything not set here uses LVGL's default. */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16

/* Screens live in PSRAM (src/lv_mem_psram.c) so the internal RAM stays free for Wi-Fi. */
#ifdef SIM
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#else
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CUSTOM
#endif
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

#define LV_DEF_REFR_PERIOD 15
#define LV_DPI_DEF 160

#define LV_USE_OS LV_OS_NONE
#define LV_USE_LOG 0
#define LV_USE_ASSERT_NULL 0
#define LV_USE_ASSERT_MALLOC 0
/* Speed: cache style lookups and keep press transitions short. */
#define LV_OBJ_STYLE_CACHE 1
#define LV_THEME_DEFAULT_TRANSITION_TIME 40

#define LV_FONT_MONTSERRAT_12 0
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 0
#define LV_FONT_MONTSERRAT_20 0
#define LV_FONT_MONTSERRAT_24 0
#define LV_FONT_MONTSERRAT_28 0
#define LV_FONT_MONTSERRAT_48 0
/* Break lines only at spaces and dashes, so a wrapped line never starts with a space. */
#define LV_TXT_BREAK_CHARS " -/"
#define LV_USE_QRCODE 1
#define LV_FONT_CUSTOM_DECLARE LV_FONT_DECLARE(font_ui_16)
#define LV_FONT_DEFAULT &font_ui_16

#define LV_USE_THEME_DEFAULT 1
#define LV_THEME_DEFAULT_DARK 1
#define LV_THEME_DEFAULT_GROW 0

#define LV_USE_DEMO_WIDGETS 0
#define LV_BUILD_EXAMPLES 0

#endif
