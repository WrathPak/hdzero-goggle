#pragma once

// Design tokens for the menu UI. Pages take colors, fonts and metrics from here
// rather than defining their own, so the whole menu stays consistent.
//
// Goggle and Goggle 2 draw the menu at 1920x1080, BoxPro at 1280x720. The BoxPro
// set is not a straight 2/3 scale: its text stays large enough to read through
// the BoxPro optics, and the geometry fits the pages' 780x600 views.

#include <lvgl/lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

LV_FONT_DECLARE(inter_regular_15);
LV_FONT_DECLARE(inter_regular_16);
LV_FONT_DECLARE(inter_regular_17);
LV_FONT_DECLARE(inter_regular_18);
LV_FONT_DECLARE(inter_regular_19);
LV_FONT_DECLARE(inter_regular_21);
LV_FONT_DECLARE(inter_medium_13);
LV_FONT_DECLARE(inter_medium_15);
LV_FONT_DECLARE(inter_medium_17);
LV_FONT_DECLARE(inter_medium_18);
LV_FONT_DECLARE(inter_medium_19);
LV_FONT_DECLARE(inter_medium_21);
LV_FONT_DECLARE(inter_semibold_22);
LV_FONT_DECLARE(inter_semibold_26);
LV_FONT_DECLARE(inter_semibold_36);

// Colors. Text and fills are white at reduced opacity over the dark panel.
#define THEME_ACCENT         lv_color_hex(0x0A84FF)
#define THEME_POSITIVE       lv_color_hex(0x30D158)
#define THEME_WARNING        lv_color_hex(0xFF9F0A)
#define THEME_NEGATIVE       lv_color_hex(0xFF375F)
#define THEME_BACKDROP       lv_color_hex(0x0B0B0D)
#define THEME_PANEL          lv_color_hex(0x1E1E22)
#define THEME_WHITE          lv_color_hex(0xFFFFFF)

#define THEME_TEXT_SECONDARY ((lv_opa_t)140) // ~55%
#define THEME_TEXT_TERTIARY  ((lv_opa_t)115) // ~45%
#define THEME_HAIRLINE_OPA   ((lv_opa_t)20)  // ~8%
#define THEME_BORDER_OPA     ((lv_opa_t)31)  // ~12%
#define THEME_GROUP_OPA      ((lv_opa_t)15)  // ~6%
#define THEME_HIGHLIGHT_OPA  ((lv_opa_t)36)  // ~14%, selected sidebar entry
#define THEME_FOCUS_OPA      ((lv_opa_t)31)  // ~12%, focused row
#define THEME_FILL_OPA       ((lv_opa_t)46)  // ~18%, slider track, idle controls
#define THEME_ACCENT_EDIT    lv_color_hex(0x64D2FF) // a control being adjusted
#define THEME_CONTROL        lv_color_hex(0x2C2C30) // opaque control fill

// Wallpaper glass: how strongly the panel tints the blurred picture behind it.
#define THEME_GLASS_TINT_OPA 160

// Startup logo: how long it stays, and its fade out.
#define THEME_STARTUP_HOLD_MS 2500
#define THEME_STARTUP_FADE_MS 400

// Motion. Kept short: the dial steps quickly and the goggle CPU is modest.
#define THEME_MOTION_FAST    120 // ms, highlights moving between rows
#define THEME_MOTION_PAGE    160 // ms, a page fading in

#if defined(HDZBOXPRO)

#define THEME_FONT_TITLE      (&inter_semibold_26)
#define THEME_FONT_HEADLINE   (&inter_semibold_22)
#define THEME_FONT_BODY       (&inter_regular_18)
#define THEME_FONT_BODY_EMPH  (&inter_medium_18)
#define THEME_FONT_SUBTITLE   (&inter_regular_16)
#define THEME_FONT_STATUS     (&inter_medium_15)
#define THEME_FONT_CAPTION    (&inter_regular_15)
#define THEME_FONT_CAPTION_EM (&inter_medium_15)
#define THEME_FONT_SECTION    (&inter_medium_13)

#define THEME_PANEL_W        1072
#define THEME_PANEL_H        620
#define THEME_PANEL_Y        56
#define THEME_PANEL_RADIUS   28
#define THEME_SIDEBAR_W      240
#define THEME_SIDEBAR_PAD_X  12
#define THEME_SIDEBAR_PAD_Y  24
#define THEME_SIDEBAR_ROW_H  44
#define THEME_SIDEBAR_RADIUS 12
#define THEME_SIDEBAR_GAP    2
#define THEME_TITLE_GAP      14
#define THEME_CONTENT_PAD_X  24
#define THEME_CONTENT_PAD_Y  24
#define THEME_GROUP_RADIUS   16
#define THEME_ROW_H          48
#define THEME_ROW_FOCUS_H    52
#define THEME_ROW_PAD_X      16
#define THEME_TILE           24
#define THEME_TILE_RADIUS    7
#define THEME_FOCUS_RING     2
#define THEME_ROW_RADIUS     12
#define THEME_CONTROL_RADIUS 10
#define THEME_KNOB_PAD       6
#define THEME_SWITCH_W       44
#define THEME_SWITCH_H       26
#define THEME_HINT_Y         688
#define THEME_STATUS_H       36
#define THEME_STATUS_Y       10
#define THEME_STATUS_PAD_X   18
#define THEME_STATUS_GAP     20

#else

#define THEME_FONT_TITLE      (&inter_semibold_36)
#define THEME_FONT_HEADLINE   (&inter_semibold_26)
#define THEME_FONT_BODY       (&inter_regular_21)
#define THEME_FONT_BODY_EMPH  (&inter_medium_21)
#define THEME_FONT_SUBTITLE   (&inter_regular_19)
#define THEME_FONT_STATUS     (&inter_medium_19)
#define THEME_FONT_CAPTION    (&inter_regular_17)
#define THEME_FONT_CAPTION_EM (&inter_medium_17)
#define THEME_FONT_SECTION    (&inter_medium_15)

// Sized for the pages' current 1053x900 views; shrinks to the design's
// 1280x784 once every page uses the new layout.
#define THEME_PANEL_W        1472
#define THEME_PANEL_H        940
#define THEME_PANEL_Y        100
#define THEME_PANEL_RADIUS   40
#define THEME_SIDEBAR_W      360
#define THEME_SIDEBAR_PAD_X  20
#define THEME_SIDEBAR_PAD_Y  36
#define THEME_SIDEBAR_ROW_H  60
#define THEME_SIDEBAR_RADIUS 16
#define THEME_SIDEBAR_GAP    4
#define THEME_TITLE_GAP      20
#define THEME_CONTENT_PAD_X  48
#define THEME_CONTENT_PAD_Y  36
#define THEME_GROUP_RADIUS   22
#define THEME_ROW_H          64
#define THEME_ROW_FOCUS_H    72
#define THEME_ROW_PAD_X      24
#define THEME_TILE           36
#define THEME_TILE_RADIUS    10
#define THEME_FOCUS_RING     2
#define THEME_ROW_RADIUS     16
#define THEME_CONTROL_RADIUS 14
#define THEME_KNOB_PAD       10
#define THEME_SWITCH_W       60
#define THEME_SWITCH_H       36
#define THEME_HINT_Y         1046
#define THEME_STATUS_H       52
#define THEME_STATUS_Y       40
#define THEME_STATUS_PAD_X   26
#define THEME_STATUS_GAP     28

#endif

#ifdef __cplusplus
}
#endif
