#include "ui/ui_style.h"
#include "../conf/ui.h"
#include "ui/ui_theme.h"

const lv_style_prop_t props[] = {LV_STYLE_BG_COLOR, 0};
lv_style_transition_dsc_t transition_dsc;

lv_style_t style_rootmenu;
lv_style_t style_submenu;
lv_style_t style_statusbar;
lv_style_t style_subpage;
lv_style_t style_context;
lv_style_t style_silder_main;
lv_style_t style_silder_select;
lv_style_t style_silder_indicator;
lv_style_t style_silder_knob;
lv_style_t style_silder_pressed_color;
lv_style_t style_scan;
lv_style_t style_select;
lv_style_t style_osd;
lv_style_t style_dropdown;
lv_style_t style_keyboard[KB_STYLE_COUNT];
lv_style_t style_pb, style_pb_dark;

int style_init(void) {
    lv_style_reset(&style_rootmenu);
    lv_style_init(&style_rootmenu);
    lv_style_set_bg_color(&style_rootmenu, lv_color_make(19, 19, 19));
    lv_style_set_text_color(&style_rootmenu, lv_color_hex(TEXT_COLOR_DEFAULT));
    lv_style_set_pad_top(&style_rootmenu, 0);
    lv_style_set_pad_bottom(&style_rootmenu, 0);
    lv_style_set_pad_left(&style_rootmenu, 0);
    lv_style_set_pad_right(&style_rootmenu, 0);
    lv_style_set_radius(&style_rootmenu, 0);
    lv_style_set_border_width(&style_rootmenu, 0);
    lv_style_set_border_color(&style_rootmenu, lv_palette_main(LV_PALETTE_RED));

    lv_style_reset(&style_submenu);
    lv_style_init(&style_submenu);
    lv_style_set_bg_opa(&style_submenu, LV_OPA_TRANSP);
    lv_style_set_border_width(&style_submenu, 0);
    lv_style_set_text_color(&style_submenu, lv_color_hex(TEXT_COLOR_DEFAULT));
    lv_style_set_pad_top(&style_submenu, UI_STYLE_SUBMENU_PAD_TOP);
    lv_style_set_pad_bottom(&style_submenu, 0);
    lv_style_set_pad_left(&style_submenu, UI_STYLE_SUBMENU_PAD_LEFT);
    lv_style_set_pad_right(&style_submenu, 0);
    lv_style_set_radius(&style_submenu, 0);
    lv_style_set_align(&style_submenu, LV_ALIGN_TOP_LEFT);

    lv_style_reset(&style_pb);
    lv_style_init(&style_pb);
    lv_style_set_border_width(&style_pb, 3);
    lv_style_set_border_color(&style_pb, THEME_ACCENT);
    lv_style_set_radius(&style_pb, THEME_CONTROL_RADIUS);

    lv_style_reset(&style_pb_dark);
    lv_style_init(&style_pb_dark);
    lv_style_set_border_width(&style_pb_dark, 3);
    lv_style_set_border_color(&style_pb_dark, THEME_PANEL);
    lv_style_set_radius(&style_pb_dark, THEME_CONTROL_RADIUS);

    lv_style_reset(&style_context);
    lv_style_init(&style_context);
    //    lv_style_set_border_color(&style_context, lv_palette_main(LV_PALETTE_GREEN));
    lv_style_set_border_width(&style_context, 0);
    lv_style_set_bg_opa(&style_context, LV_OPA_TRANSP);
    lv_style_set_text_color(&style_context, lv_color_make(0xff, 0xff, 0xff));
    lv_style_set_pad_top(&style_context, 0);
    lv_style_set_pad_bottom(&style_context, 0);
    lv_style_set_pad_left(&style_context, 0);
    lv_style_set_pad_right(&style_context, 0);
    lv_style_set_radius(&style_context, 0);

    lv_style_reset(&style_subpage);
    lv_style_init(&style_subpage);
    lv_style_set_border_color(&style_subpage, lv_palette_main(LV_PALETTE_GREEN));
    lv_style_set_pad_top(&style_subpage, 0);
    lv_style_set_pad_bottom(&style_subpage, 0);
    lv_style_set_pad_left(&style_subpage, 0);
    lv_style_set_pad_right(&style_subpage, 0);
    lv_style_set_radius(&style_subpage, 0);

    lv_style_reset(&style_statusbar);
    lv_style_init(&style_statusbar);
    lv_style_set_bg_color(&style_statusbar, lv_color_make(19, 19, 19));
    // lv_style_set_border_width(&style_statusbar, 2);
    // lv_style_set_border_color(&style_statusbar, lv_palette_main(LV_PALETTE_RED));
    // lv_style_set_text_color(&style_statusbar, lv_color_hex(TEXT_COLOR_DEFAULT));

    lv_style_reset(&style_silder_main);
    lv_style_init(&style_silder_main);
    lv_style_set_bg_opa(&style_silder_main, THEME_FILL_OPA);
    lv_style_set_bg_color(&style_silder_main, THEME_WHITE);
    lv_style_set_radius(&style_silder_main, LV_RADIUS_CIRCLE);

    lv_style_reset(&style_silder_select);
    lv_style_init(&style_silder_select);
    lv_style_set_bg_opa(&style_silder_select, LV_OPA_COVER);
    lv_style_set_bg_color(&style_silder_select, THEME_ACCENT_EDIT);
    lv_style_set_radius(&style_silder_select, LV_RADIUS_CIRCLE);

    lv_style_reset(&style_silder_indicator);
    lv_style_init(&style_silder_indicator);
    lv_style_set_bg_opa(&style_silder_indicator, LV_OPA_COVER);
    lv_style_set_bg_color(&style_silder_indicator, THEME_ACCENT);
    lv_style_set_radius(&style_silder_indicator, LV_RADIUS_CIRCLE);

    lv_style_reset(&style_silder_knob);
    lv_style_init(&style_silder_knob);
    lv_style_set_bg_opa(&style_silder_knob, LV_OPA_COVER);
    lv_style_set_bg_color(&style_silder_knob, THEME_WHITE);
    lv_style_set_radius(&style_silder_knob, LV_RADIUS_CIRCLE);
    lv_style_set_pad_all(&style_silder_knob, THEME_KNOB_PAD);

    lv_style_reset(&style_silder_pressed_color);
    lv_style_init(&style_silder_pressed_color);
    lv_style_set_bg_color(&style_silder_pressed_color, THEME_ACCENT_EDIT);

    lv_style_reset(&style_scan);
    lv_style_init(&style_scan);
    lv_style_set_bg_opa(&style_scan, LV_OPA_TRANSP);
    lv_style_set_border_width(&style_scan, 0);

    lv_style_reset(&style_select);
    lv_style_init(&style_select);
    lv_style_set_bg_color(&style_select, THEME_WHITE);
    lv_style_set_bg_opa(&style_select, THEME_FOCUS_OPA);
    lv_style_set_border_width(&style_select, THEME_FOCUS_RING);
    lv_style_set_border_color(&style_select, THEME_ACCENT);
    lv_style_set_radius(&style_select, THEME_ROW_RADIUS);

    lv_style_reset(&style_osd);
    lv_style_init(&style_osd);
    lv_style_set_bg_color(&style_osd, lv_color_hex(0x7f7f7f));
    lv_style_set_border_width(&style_osd, 0);
    lv_style_set_radius(&style_osd, THEME_CONTROL_RADIUS);

    lv_style_reset(&style_dropdown);
    lv_style_init(&style_dropdown);
    lv_style_set_bg_color(&style_dropdown, lv_color_hex(UI_STYLE_DROPDOWN_BG_COLOR));
    lv_style_set_text_color(&style_dropdown, lv_color_hex(UI_STYLE_DROPDOWN_TEXT_COLOR));
    lv_style_set_border_width(&style_dropdown, 2);
    lv_style_set_border_color(&style_dropdown, THEME_ACCENT);
    lv_style_set_radius(&style_dropdown, THEME_CONTROL_RADIUS);

    lv_style_reset(&style_keyboard[KB_STYLE_MAIN]);
    lv_style_init(&style_keyboard[KB_STYLE_MAIN]);
    lv_style_set_bg_color(&style_keyboard[KB_STYLE_MAIN], lv_color_hex(UI_STYLE_KEYBOARD_BG_COLOR));
    lv_style_set_text_color(&style_keyboard[KB_STYLE_MAIN], lv_color_hex(UI_STYLE_KEYBOARD_TEXT_COLOR));
    lv_style_set_border_width(&style_keyboard[KB_STYLE_MAIN], 0);
    lv_style_set_radius(&style_keyboard[KB_STYLE_MAIN], THEME_ROW_RADIUS);

    lv_style_reset(&style_keyboard[KB_STYLE_KEY]);
    lv_style_init(&style_keyboard[KB_STYLE_KEY]);
    lv_style_set_bg_color(&style_keyboard[KB_STYLE_KEY], lv_color_hex(0x404040));
    lv_style_set_text_color(&style_keyboard[KB_STYLE_KEY], lv_color_hex(TEXT_COLOR_DEFAULT));
    lv_style_set_border_width(&style_keyboard[KB_STYLE_KEY], 2);
    lv_style_set_border_color(&style_keyboard[KB_STYLE_KEY], THEME_ACCENT);
    lv_style_set_radius(&style_keyboard[KB_STYLE_KEY], THEME_CONTROL_RADIUS);

    lv_style_reset(&style_keyboard[KB_STYLE_TEXT]);
    lv_style_init(&style_keyboard[KB_STYLE_TEXT]);
    lv_style_set_bg_color(&style_keyboard[KB_STYLE_TEXT], lv_color_hex(0x404040));
    lv_style_set_text_align(&style_keyboard[KB_STYLE_TEXT], LV_TEXT_ALIGN_CENTER);
    lv_style_set_text_color(&style_keyboard[KB_STYLE_TEXT], lv_color_hex(TEXT_COLOR_DEFAULT));
    lv_style_set_border_width(&style_keyboard[KB_STYLE_TEXT], 0);
    lv_style_set_bg_opa(&style_keyboard[KB_STYLE_TEXT], LV_OPA_COVER);
    lv_style_set_radius(&style_keyboard[KB_STYLE_TEXT], THEME_CONTROL_RADIUS);

    lv_style_reset(&style_keyboard[KB_STYLE_CURSOR]);
    lv_style_init(&style_keyboard[KB_STYLE_CURSOR]);
    lv_style_set_border_color(&style_keyboard[KB_STYLE_CURSOR], THEME_ACCENT);

    return 0;
}
