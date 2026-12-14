#include "page_common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../conf/ui.h"

#include "lang/language.h"
#include "ui/ui_attribute.h"
#include "ui/ui_theme.h"

///////////////////////////////////////////////////////////////////////////////
bool g_sdcard_enable = false;
bool g_sdcard_ready = false;
bool g_sdcard_det_req = false;
bool g_autoscan_exit = true;
bool g_scanning = false;
bool g_latency_locked = false;
source_info_t g_source_info;

/////////////////////////////////////////////////////////////////////////////

LV_IMG_DECLARE(img_arrow);
LV_IMG_DECLARE(img_arrow0);
LV_IMG_DECLARE(img_arrow1);
int create_text(struct menu_obj_s *s, lv_obj_t *parent, bool is_icon, const char *txt,
                lv_menu_builder_variant_t builder_variant) {
    lv_obj_t *obj = lv_menu_cont_create(parent);

    lv_obj_t *img = NULL;
    lv_obj_t *label = NULL;

    if (txt) {
        label = lv_label_create(obj);
        lv_label_set_text(label, _lang(txt));
        lv_obj_set_style_text_font(label, UI_PAGE_TEXT_FONT, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(TEXT_COLOR_DEFAULT), 0);
        lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL_CIRCULAR);
        //    lv_obj_set_flex_grow(label, 1);

        if (!s && !is_icon) {
            // A page title (Power:): show it as a headline without the colon,
            // lined up with the row labels below it.
            const char *t = lv_label_get_text(label);
            size_t n = strlen(t);
            if (n > 1 && t[n - 1] == ':') {
                char buf[64];
                snprintf(buf, sizeof(buf), "%.*s", (int)(n - 1), t);
                lv_label_set_text(label, buf);
            }
            lv_obj_set_style_text_font(label, THEME_FONT_HEADLINE, 0);
            lv_obj_set_style_text_color(label, THEME_WHITE, 0);
            lv_obj_set_style_pad_left(obj, THEME_ROW_PAD_X, 0);
            lv_obj_set_style_pad_bottom(obj, THEME_TITLE_GAP, 0);
        }
    }
    if (is_icon) {
        img = lv_img_create(obj);
        lv_img_set_src(img, &img_arrow);
        lv_obj_set_style_img_recolor(img, THEME_ACCENT, 0);
        lv_obj_set_style_img_recolor_opa(img, LV_OPA_COVER, 0);
    }

    if (builder_variant == LV_MENU_ITEM_BUILDER_VARIANT_2 && is_icon && txt) {
        lv_obj_add_flag(img, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK);
        lv_obj_swap(img, label);
    }

    if (s) {
        s->cont = obj;
        s->icon = img;
    }
    return 0;
}

void create_select_item(panel_arr_t *arr, lv_obj_t *parent) {
    int i;
    for (i = 0; i < MAX_PANELS; ++i) {
        arr->panel[i] = lv_obj_create(parent);
        lv_obj_clear_flag(arr->panel[i], LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(arr->panel[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(arr->panel[i], FLAG_SELECTABLE);
        lv_obj_add_style(arr->panel[i], &style_select, LV_PART_MAIN);
        lv_obj_set_grid_cell(arr->panel[i], LV_GRID_ALIGN_STRETCH, 0, 6,
                             LV_GRID_ALIGN_STRETCH, i, 1);
    }
}
void set_select_item(const panel_arr_t *arr, int row) {
    int i;
    for (i = 0; i < MAX_PANELS; ++i) {
        lv_obj_add_flag(arr->panel[i], LV_OBJ_FLAG_HIDDEN);
    }

    if (row >= 0 && row < MAX_PANELS) {
        lv_obj_clear_flag(arr->panel[row], LV_OBJ_FLAG_HIDDEN);
        // The focus highlight fades in on its new row.
        lv_obj_fade_in(arr->panel[row], THEME_MOTION_FAST, 0);
        // Keep the active row visible on pages that opt into scrolling. Pages
        // without a scrollable ancestor are unaffected.
        lv_obj_scroll_to_view_recursive(arr->panel[row], LV_ANIM_OFF);
    }
}

lv_obj_t *create_msgbox_item(const char *title, const char *message) {
    lv_obj_t *msgbox = lv_msgbox_create(lv_scr_act(), title, message, NULL, false);
    lv_obj_set_width(msgbox, UI_PAGE_MSG_BOX_SIZE);
    lv_obj_center(msgbox);

    lv_obj_set_style_bg_color(msgbox, THEME_CONTROL, 0);
    lv_obj_set_style_bg_opa(msgbox, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(msgbox, THEME_ROW_RADIUS * 2, 0);
    lv_obj_set_style_pad_all(msgbox, THEME_CONTENT_PAD_X, 0);
    lv_obj_set_style_shadow_width(msgbox, 40, 0);
    lv_obj_set_style_shadow_color(msgbox, lv_color_black(), 0);
    lv_obj_set_style_shadow_opa(msgbox, LV_OPA_50, 0);
    lv_obj_set_style_border_width(msgbox, 1, 0);
    lv_obj_set_style_border_color(msgbox, THEME_WHITE, 0);
    lv_obj_set_style_border_opa(msgbox, THEME_BORDER_OPA, 0);

    lv_obj_set_style_text_font(lv_msgbox_get_title(msgbox), THEME_FONT_HEADLINE, 0);
    lv_obj_set_style_text_color(lv_msgbox_get_title(msgbox), THEME_WHITE, 0);
    lv_obj_set_style_text_font(lv_msgbox_get_text(msgbox), THEME_FONT_BODY, 0);
    lv_obj_set_style_text_color(lv_msgbox_get_text(msgbox), THEME_WHITE, 0);
    lv_obj_set_style_text_opa(lv_msgbox_get_text(msgbox), THEME_TEXT_SECONDARY + 60, 0);

    return msgbox;
}

lv_obj_t *create_label_item_compact(lv_obj_t *parent, const char *name, int col, int row, int cols, int height, lv_text_align_t text_align, lv_grid_align_t col_align, const lv_font_t *font) {
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, name);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_align(label, text_align, 0);
    lv_obj_set_style_pad_top(label, (height - lv_font_get_line_height(font)) >> 1, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_size(label, UI_PAGE_LABEL_COMPACT_SIZE(cols), height);

    lv_label_set_recolor(label, true);
    lv_obj_set_style_text_color(label, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);

    lv_obj_set_grid_cell(label, col_align, col, cols,
                         LV_GRID_ALIGN_CENTER, row, 1);
    return label;
}

lv_obj_t *create_label_item(lv_obj_t *parent, const char *name, int col, int row, int cols) {
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, name);
    lv_obj_set_style_text_font(label, UI_PAGE_TEXT_FONT, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_pad_top(label, UI_PAGE_TEXT_PAD, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_size(label, UI_PAGE_LABEL_SIZE(cols));

    lv_label_set_recolor(label, true);
    lv_obj_set_style_text_color(label, lv_color_hex(TEXT_COLOR_DEFAULT), 0);
    lv_obj_set_style_text_color(label, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);

    lv_obj_set_grid_cell(label, LV_GRID_ALIGN_START, col, cols,
                         LV_GRID_ALIGN_CENTER, row, 1);
    return label;
}

lv_obj_t *create_info_item(lv_obj_t *parent, const char *name, int col, int row, int cols) {
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, name);
    lv_obj_set_style_text_font(label, UI_PAGE_INFO_FONT, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_pad_top(label, UI_PAGE_TEXT_PAD, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_size(label, UI_PAGE_INFO_SIZE(cols));

    lv_label_set_recolor(label, true);

    lv_obj_set_grid_cell(label, LV_GRID_ALIGN_START, col, cols,
                         LV_GRID_ALIGN_CENTER, row, 1);
    return label;
}

void create_slider_item_compact(slider_group_t *slider_group, lv_obj_t *parent, const char *name, int range, int default_value, int row, const lv_font_t *font) {
    slider_group->name = lv_label_create(parent);
    lv_label_set_text(slider_group->name, name);
    lv_obj_set_style_text_font(slider_group->name, font, 0);
    lv_obj_set_style_text_align(slider_group->name, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_pad_top(slider_group->name, lv_font_get_line_height(font) >> 1, 0);
    lv_label_set_long_mode(slider_group->name, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_size(slider_group->name, UI_PAGE_SLIDER_COMPACT_SIZE);
    lv_obj_set_grid_cell(slider_group->name, LV_GRID_ALIGN_START, 1, 1,
                         LV_GRID_ALIGN_CENTER, row, 1);
    lv_obj_set_style_text_color(slider_group->name, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);

    slider_group->slider = lv_slider_create(parent);

    lv_obj_remove_style_all(slider_group->slider);
    lv_obj_add_style(slider_group->slider, &style_silder_main, LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider_group->slider, lv_color_hex(TEXT_COLOR_DISABLE), LV_PART_MAIN | STATE_DISABLED);

    lv_obj_add_style(slider_group->slider, &style_silder_indicator, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider_group->slider, lv_color_hex(TEXT_COLOR_DISABLE), LV_PART_INDICATOR | STATE_DISABLED);
    lv_obj_add_style(slider_group->slider, &style_silder_pressed_color, LV_PART_INDICATOR | LV_STATE_PRESSED);

    lv_obj_add_style(slider_group->slider, &style_silder_knob, LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider_group->slider, THEME_KNOB_PAD - 1, LV_PART_KNOB);
    lv_obj_set_style_bg_color(slider_group->slider, lv_color_hex(TEXT_COLOR_DISABLE), LV_PART_KNOB | STATE_DISABLED);
    lv_obj_add_style(slider_group->slider, &style_silder_pressed_color, LV_PART_KNOB | LV_STATE_PRESSED);

    lv_obj_set_size(slider_group->slider, 0, 4);
    lv_slider_set_range(slider_group->slider, 0, range);
    lv_slider_set_value(slider_group->slider, default_value, LV_ANIM_OFF);
    lv_obj_set_grid_cell(slider_group->slider, LV_GRID_ALIGN_STRETCH, 2, 2,
                         LV_GRID_ALIGN_CENTER, row, 1);

    slider_group->label = lv_label_create(parent);
    char buf[25];
    memset(buf, 0, sizeof(buf));
    snprintf(buf, sizeof(buf), "%d", default_value);
    lv_label_set_text(slider_group->label, buf);
    lv_obj_set_style_text_font(slider_group->label, font, 0);
    lv_obj_set_style_text_align(slider_group->label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_pad_top(slider_group->label, lv_font_get_line_height(font) >> 1, 0);
    lv_label_set_long_mode(slider_group->label, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_size(slider_group->label, UI_PAGE_SLIDER_COMPACT_GROUP_SIZE);
    lv_obj_set_grid_cell(slider_group->label, LV_GRID_ALIGN_START, 4, 1,
                         LV_GRID_ALIGN_CENTER, row, 1);
    lv_obj_set_style_text_color(slider_group->label, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);
}

void create_slider_item(slider_group_t *slider_group, lv_obj_t *parent, const char *name, int range, int default_value, int row) {
    slider_group->name = lv_label_create(parent);
    lv_label_set_text(slider_group->name, name);
    lv_obj_set_style_text_font(slider_group->name, UI_PAGE_TEXT_FONT, 0);
    lv_obj_set_style_text_align(slider_group->name, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_pad_top(slider_group->name, UI_PAGE_TEXT_PAD, 0);
    lv_label_set_long_mode(slider_group->name, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_size(slider_group->name, UI_PAGE_SLIDER_SIZE);
    lv_obj_set_grid_cell(slider_group->name, LV_GRID_ALIGN_START, 1, 2,
                         LV_GRID_ALIGN_CENTER, row, 1);
    lv_obj_set_style_text_color(slider_group->name, lv_color_hex(TEXT_COLOR_DEFAULT), 0);
    lv_obj_set_style_text_color(slider_group->name, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);

    slider_group->slider = lv_slider_create(parent);

    lv_obj_remove_style_all(slider_group->slider);
    lv_obj_add_style(slider_group->slider, &style_silder_main, LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider_group->slider, lv_color_hex(TEXT_COLOR_DISABLE), LV_PART_MAIN | STATE_DISABLED);

    lv_obj_add_style(slider_group->slider, &style_silder_indicator, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider_group->slider, lv_color_hex(TEXT_COLOR_DISABLE), LV_PART_INDICATOR | STATE_DISABLED);
    lv_obj_add_style(slider_group->slider, &style_silder_pressed_color, LV_PART_INDICATOR | LV_STATE_PRESSED);

    lv_obj_add_style(slider_group->slider, &style_silder_knob, LV_PART_KNOB);
    lv_obj_set_style_bg_color(slider_group->slider, lv_color_hex(TEXT_COLOR_DISABLE), LV_PART_KNOB | STATE_DISABLED);
    lv_obj_add_style(slider_group->slider, &style_silder_pressed_color, LV_PART_KNOB | LV_STATE_PRESSED);

    lv_obj_set_size(slider_group->slider, UI_PAGE_SLIDER_RANGE_SIZE);
    lv_slider_set_range(slider_group->slider, 0, range);
    lv_slider_set_value(slider_group->slider, default_value, LV_ANIM_OFF);
    lv_obj_set_grid_cell(slider_group->slider, LV_GRID_ALIGN_STRETCH, 3, 2,
                         LV_GRID_ALIGN_CENTER, row, 1);

    slider_group->label = lv_label_create(parent);
    char buf[25];
    memset(buf, 0, sizeof(buf));
    snprintf(buf, sizeof(buf), "%d", default_value);
    lv_label_set_text(slider_group->label, buf);
    lv_obj_set_style_text_font(slider_group->label, UI_PAGE_TEXT_FONT, 0);
    lv_obj_set_style_text_align(slider_group->label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_top(slider_group->label, UI_PAGE_TEXT_PAD, 0);
    lv_label_set_long_mode(slider_group->label, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_size(slider_group->label, UI_PAGE_SLIDER_GROUP_SIZE);
    lv_obj_set_grid_cell(slider_group->label, LV_GRID_ALIGN_START, 5, 1,
                         LV_GRID_ALIGN_CENTER, row, 1);
    lv_obj_set_style_text_color(slider_group->label, lv_color_hex(TEXT_COLOR_DEFAULT), 0);
    lv_obj_set_style_text_color(slider_group->label, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);
}

void update_slider_item_with_value(slider_group_t *slider_group, int value) {
    char str[20];
    snprintf(str, sizeof(str), "%d", value);
    lv_slider_set_value(slider_group->slider, value, LV_ANIM_OFF);
    lv_label_set_text(slider_group->label, str);
}

void create_btn_item(lv_obj_t *parent, const char *name, int col, int row) {

    lv_obj_t *btn = lv_btn_create(parent);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, name);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);

    lv_obj_set_style_text_font(btn, UI_PAGE_TEXT_FONT, 0);
    lv_obj_set_style_text_align(btn, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_bg_color(btn, lv_color_make(19, 19, 19), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);
    lv_obj_set_style_bg_opa(btn, 0x0, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_pad_top(btn, 0, 0);
    lv_obj_set_size(btn, UI_PAGE_BUTTON_SIZE);
    lv_obj_set_grid_cell(btn, LV_GRID_ALIGN_START, col, 1,
                         LV_GRID_ALIGN_CENTER, row, 1);
}

lv_obj_t *create_dropdown_item(lv_obj_t *parent, const char *options, int col, int row, int width, int height, int col_span, int pad_top, lv_grid_align_t column_align, const lv_font_t *font) {

    lv_obj_t *obj = lv_dropdown_create(parent);
    lv_dropdown_set_options(obj, options);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    lv_obj_set_style_pad_top(obj, pad_top, 0);
    lv_obj_set_size(obj, width, height);
    lv_obj_set_style_text_color(obj, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);
    lv_obj_set_style_bg_color(obj, THEME_CONTROL, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(obj, THEME_WHITE, 0);
    lv_obj_set_style_radius(obj, THEME_CONTROL_RADIUS, 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, THEME_WHITE, 0);
    lv_obj_set_style_border_opa(obj, THEME_BORDER_OPA, 0);
    // Inter has no symbol glyphs; draw the chevron from the built-in font.
    lv_obj_set_style_text_font(obj, &lv_font_montserrat_16, LV_PART_INDICATOR);
    lv_obj_set_style_text_opa(obj, THEME_TEXT_SECONDARY, LV_PART_INDICATOR);

    lv_obj_t *list = lv_dropdown_get_list(obj);
    lv_obj_set_style_text_font(list, font, 0);
    lv_obj_set_style_text_color(list, THEME_WHITE, 0);
    lv_obj_set_style_bg_color(list, THEME_CONTROL, 0);
    lv_obj_set_style_radius(list, THEME_CONTROL_RADIUS, 0);
    lv_obj_set_style_border_width(list, 1, 0);
    lv_obj_set_style_border_color(list, THEME_WHITE, 0);
    lv_obj_set_style_border_opa(list, THEME_BORDER_OPA, 0);
    lv_obj_set_style_bg_color(list, THEME_ACCENT, LV_PART_SELECTED | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(list, THEME_ACCENT, LV_PART_SELECTED | LV_STATE_PRESSED);
    lv_obj_set_grid_cell(obj, column_align, col, col_span, LV_GRID_ALIGN_CENTER, row, 1);

    return obj;
}

static lv_coord_t col_dsc[] = {40, 150, LV_GRID_TEMPLATE_LAST};
static lv_coord_t row_dsc[] = {60, LV_GRID_TEMPLATE_LAST};

static void create_btn_with_arrow(lv_obj_t *parent, btn_with_arr_t *btn_a, const char *name, int row, int col) {
    btn_a->container = lv_obj_create(parent);
    lv_obj_set_size(btn_a->container, UI_PAGE_ARROW_SIZE);
    lv_obj_set_pos(btn_a->container, 0, 0);
    lv_obj_set_layout(btn_a->container, LV_LAYOUT_GRID);
    lv_obj_clear_flag(btn_a->container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_style(btn_a->container, &style_context, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(btn_a->container, 0x0, 0);
    lv_obj_set_style_grid_column_dsc_array(btn_a->container, col_dsc, 0);
    lv_obj_set_style_grid_row_dsc_array(btn_a->container, row_dsc, 0);
    lv_obj_set_grid_cell(btn_a->container, LV_GRID_ALIGN_START, col, 1,
                         LV_GRID_ALIGN_CENTER, row, 1);

    btn_a->arrow = lv_img_create(btn_a->container);
    lv_img_set_src(btn_a->arrow, &img_arrow1);
    lv_obj_set_style_img_recolor(btn_a->arrow, THEME_ACCENT, 0);
    lv_obj_set_style_img_recolor_opa(btn_a->arrow, LV_OPA_COVER, 0);
    lv_obj_add_flag(btn_a->arrow, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_grid_cell(btn_a->arrow, LV_GRID_ALIGN_END, 0, 1,
                         LV_GRID_ALIGN_CENTER, 0, 1);

    btn_a->btn = lv_btn_create(btn_a->container);
    btn_a->label = lv_label_create(btn_a->btn);
    lv_label_set_text(btn_a->label, name);
    lv_obj_set_style_text_align(btn_a->label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_text_font(btn_a->btn, UI_PAGE_TEXT_FONT, 0);
    lv_obj_set_style_text_align(btn_a->btn, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_bg_color(btn_a->btn, lv_color_make(19, 19, 19), 0);
    lv_obj_set_style_bg_opa(btn_a->btn, 0x0, 0);
    lv_obj_set_style_shadow_width(btn_a->btn, 0, 0);
    lv_obj_set_style_pad_top(btn_a->btn, UI_PAGE_TEXT_PAD, 0);
    lv_obj_set_size(btn_a->btn, UI_PAGE_ARROW_GROUP_SIZE);
    lv_obj_set_grid_cell(btn_a->btn, LV_GRID_ALIGN_START, 1, 1,
                         LV_GRID_ALIGN_CENTER, 0, 1);
    lv_obj_set_style_text_color(btn_a->label, lv_color_hex(TEXT_COLOR_DEFAULT), 0);
    lv_obj_set_style_text_color(btn_a->label, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);
    lv_obj_set_style_pad_column(btn_a->container, 0, 0);

#ifdef HDZBOXPRO
    lv_obj_set_style_translate_y(btn_a->arrow, -10, LV_PART_MAIN);
    lv_obj_set_style_translate_y(btn_a->btn, -10, LV_PART_MAIN);
#endif
}

// Two options that read as on/off show as a switch instead. Returns the option
// index meaning "on", or -1 when the pair is something else (4x3/16x9 etc).
static int btn_group_switch_on_index(const char *name0, const char *name1) {
    const char *on[] = {_lang("On"), _lang("Yes")};
    const char *off[] = {_lang("Off"), _lang("No")};
    for (int i = 0; i < 2; i++) {
        if (!strcmp(name0, on[i]) && !strcmp(name1, off[i]))
            return 0;
        if (!strcmp(name0, off[i]) && !strcmp(name1, on[i]))
            return 1;
    }
    return -1;
}

static void btn_group_create_switch(btn_group_t *btn_group, lv_obj_t *parent, int row) {
    for (int i = 0; i < btn_group->valid; i++)
        lv_obj_add_flag(btn_group->btn_a[i].container, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *sw = lv_switch_create(parent);
    btn_group->sw = sw;
    lv_obj_clear_flag(sw, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(sw, THEME_SWITCH_W, THEME_SWITCH_H);
    lv_obj_set_style_bg_color(sw, THEME_WHITE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(sw, THEME_FILL_OPA, LV_PART_MAIN);
    lv_obj_set_style_border_width(sw, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(sw, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sw, THEME_ACCENT, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, THEME_WHITE, LV_PART_KNOB);
    lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_pad_all(sw, -3, LV_PART_KNOB);
    lv_obj_set_style_opa(sw, LV_OPA_40, STATE_DISABLED);
    // Right edge of the row, inside the focus highlight.
    lv_obj_set_grid_cell(sw, LV_GRID_ALIGN_END, 2, 4, LV_GRID_ALIGN_CENTER, row, 1);
    lv_obj_set_style_translate_x(sw, -THEME_ROW_PAD_X, 0);
}

void btn_group_set_sel(btn_group_t *btn_group, int sel) {
    if (btn_group->sw) {
        if (sel == btn_group->on_index)
            lv_obj_add_state(btn_group->sw, LV_STATE_CHECKED);
        else
            lv_obj_clear_state(btn_group->sw, LV_STATE_CHECKED);
    }
    // LOGI("set sel, valid=%d, sel=%d", btn_group->valid, sel);
    for (int i = 0; i < btn_group->valid; i++) {
        if (i == sel) {
            btn_group->current = sel;
            lv_obj_clear_flag(btn_group->btn_a[i].arrow, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(btn_group->btn_a[i].arrow, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

int btn_group_get_sel(btn_group_t *btn_group) {
    return btn_group->current;
}

void btn_group_toggle_sel(btn_group_t *btn_group) {
    int sel = btn_group_get_sel(btn_group);
    int total = btn_group->valid;

    if (sel < total - 1) {
        sel++;
    } else {
        sel = 0;
    }
    btn_group_set_sel(btn_group, sel);
}

static void create_btn_with_arrow_compact(lv_obj_t *parent, btn_with_arr_t *btn_a, const char *name, int row, int col, int height, int arrow_scale_percent, const lv_font_t *font) {
    uint16_t zoom_factor = (arrow_scale_percent * 256) / 100;

    btn_a->container = lv_obj_create(parent);
    lv_obj_set_size(btn_a->container, UI_PAGE_ARROW_COMPACT_SIZE, height);
    lv_obj_set_pos(btn_a->container, 0, 0);
    lv_obj_set_layout(btn_a->container, LV_LAYOUT_GRID);
    lv_obj_clear_flag(btn_a->container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_style(btn_a->container, &style_context, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(btn_a->container, 0x0, 0);
    lv_obj_set_style_grid_column_dsc_array(btn_a->container, col_dsc, 0);
    lv_obj_set_style_grid_row_dsc_array(btn_a->container, row_dsc, 0);
    lv_obj_set_grid_cell(btn_a->container, LV_GRID_ALIGN_START, col, 1,
                         LV_GRID_ALIGN_CENTER, row, 1);

    btn_a->arrow = lv_img_create(btn_a->container);
    lv_img_set_src(btn_a->arrow, &img_arrow1);
    lv_obj_set_style_img_recolor(btn_a->arrow, THEME_ACCENT, 0);
    lv_obj_set_style_img_recolor_opa(btn_a->arrow, LV_OPA_COVER, 0);
    lv_img_set_zoom(btn_a->arrow, zoom_factor);

    lv_obj_set_style_pad_top(btn_a->arrow, 0, 0);
    lv_obj_set_style_pad_bottom(btn_a->arrow, height >> 1, 0);

    lv_obj_add_flag(btn_a->arrow, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_grid_cell(btn_a->arrow, LV_GRID_ALIGN_END, 0, 1,
                         LV_GRID_ALIGN_CENTER, 0, 1);

    btn_a->btn = lv_btn_create(btn_a->container);
    btn_a->label = lv_label_create(btn_a->btn);
    lv_label_set_text(btn_a->label, name);
    lv_obj_set_style_text_align(btn_a->label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_text_font(btn_a->btn, font, 0);
    lv_obj_set_style_text_align(btn_a->btn, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_bg_color(btn_a->btn, lv_color_make(19, 19, 19), 0);
    lv_obj_set_style_bg_opa(btn_a->btn, 0x0, 0);
    lv_obj_set_style_shadow_width(btn_a->btn, 0, 0);
    lv_obj_set_style_text_color(btn_a->label, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);

    lv_obj_set_style_pad_top(btn_a->btn, 0, 0);
    lv_obj_set_style_pad_bottom(btn_a->btn, 0, 0);

    lv_obj_set_size(btn_a->btn, UI_PAGE_ARROW_COMPACT_GROUP_SIZE, height);
    lv_obj_set_grid_cell(btn_a->btn, LV_GRID_ALIGN_START, 1, 1,
                         LV_GRID_ALIGN_CENTER, 0, 1);

    lv_obj_set_style_pad_column(btn_a->container, 0, 0);
}

void create_btn_group_item_compact(btn_group_t *btn_group, lv_obj_t *parent, int count, const char *name, const char *name0, const char *name1, const char *name2, const char *name3, int row, int height, int arrow_scale_percent, const lv_font_t *font) {
    if (count > 3)
        return;
    btn_group->valid = count;
    btn_group->current = 0;
    btn_group->sw = NULL;
    btn_group->on_index = -1;

    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, name);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_pad_top(label, 10, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_size(label, UI_PAGE_BUTTON_COMPACT_SIZE, height);
    lv_obj_set_grid_cell(label, LV_GRID_ALIGN_START, 1, 1,
                         LV_GRID_ALIGN_CENTER, row, 1);

    create_btn_with_arrow_compact(parent, &btn_group->btn_a[0], name0, row, 2, height, arrow_scale_percent, font);
    if (count >= 2) {
        create_btn_with_arrow_compact(parent, &btn_group->btn_a[1], name1, row, 3, height, arrow_scale_percent, font);
    }

    if (count >= 3) {
        create_btn_with_arrow_compact(parent, &btn_group->btn_a[2], name2, row, 4, height, arrow_scale_percent, font);
    }

    btn_group_set_sel(btn_group, 0);
}

void create_btn_group_item(btn_group_t *btn_group, lv_obj_t *parent, int count, const char *name, const char *name0, const char *name1, const char *name2, const char *name3, int row) {
    if (count > 4)
        return;
    btn_group->valid = count;
    btn_group->current = 0;
    btn_group->sw = NULL;
    btn_group->on_index = (count == 2) ? btn_group_switch_on_index(name0, name1) : -1;

    btn_group->label = lv_label_create(parent);
    lv_label_set_text(btn_group->label, name);
    lv_obj_set_style_text_font(btn_group->label, UI_PAGE_TEXT_FONT, 0);
    lv_obj_set_style_text_align(btn_group->label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_pad_top(btn_group->label, UI_PAGE_TEXT_PAD, 0);
    lv_label_set_long_mode(btn_group->label, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_size(btn_group->label, UI_PAGE_TEXT_SIZE);
    lv_obj_set_grid_cell(btn_group->label, LV_GRID_ALIGN_START, 1, 2,
                         LV_GRID_ALIGN_CENTER, row, 1);
    lv_obj_set_style_text_color(btn_group->label, lv_color_hex(TEXT_COLOR_DEFAULT), 0);
    lv_obj_set_style_text_color(btn_group->label, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);

    create_btn_with_arrow(parent, &btn_group->btn_a[0], name0, row, 2);
    if (count >= 2) {
        create_btn_with_arrow(parent, &btn_group->btn_a[1], name1, row, 3);
    }

    if (count >= 3) {
        create_btn_with_arrow(parent, &btn_group->btn_a[2], name2, row, 4);
    }

    if (count >= 4) {
        create_btn_with_arrow(parent, &btn_group->btn_a[3], name3, row, 5);
    }

    if (btn_group->on_index >= 0)
        btn_group_create_switch(btn_group, parent, row);

    btn_group_set_sel(btn_group, 0);
}

void create_btn_group_item2(btn_group_t *btn_group, lv_obj_t *parent, int count, const char *name, const char *name0, const char *name1,
                            const char *name2, const char *name3, const char *name4, const char *name5, int row) {
    if (count > 6)
        return;
    btn_group->valid = count;
    btn_group->current = 0;
    btn_group->sw = NULL;
    btn_group->on_index = -1;

    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, name);
    lv_obj_set_style_text_font(label, UI_PAGE_TEXT_FONT, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_pad_top(label, UI_PAGE_TEXT_PAD, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_size(label, UI_PAGE_TEXT_SIZE);
    lv_obj_set_grid_cell(label, LV_GRID_ALIGN_START, 1, 2,
                         LV_GRID_ALIGN_CENTER, row, 1);
    lv_obj_set_style_text_color(label, lv_color_hex(TEXT_COLOR_DEFAULT), 0);
    lv_obj_set_style_text_color(label, lv_color_hex(TEXT_COLOR_DISABLE), STATE_DISABLED);

    create_btn_with_arrow(parent, &btn_group->btn_a[0], name0, row, 2);
    if (count >= 2) {
        create_btn_with_arrow(parent, &btn_group->btn_a[1], name1, row, 3);
    }

    if (count >= 3) {
        create_btn_with_arrow(parent, &btn_group->btn_a[2], name2, row, 4);
    }

    if (count >= 4) {
        create_btn_with_arrow(parent, &btn_group->btn_a[3], name3, row + 1, 2);
    }

    if (count >= 5) {
        create_btn_with_arrow(parent, &btn_group->btn_a[4], name4, row + 1, 3);
    }

    if (count == 6) {
        create_btn_with_arrow(parent, &btn_group->btn_a[5], name5, row + 1, 4);
    }

    btn_group_set_sel(btn_group, 0);
}

void slider_show(slider_group_t *slider_group, bool visible) {
    if (visible) {
        lv_obj_clear_flag(slider_group->slider, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(slider_group->name, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(slider_group->label, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(slider_group->slider, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(slider_group->name, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(slider_group->label, LV_OBJ_FLAG_HIDDEN);
    }
}

void slider_enable(slider_group_t *slider_group, bool enable) {
    if (enable) {
        lv_obj_clear_state(slider_group->slider, STATE_DISABLED);
        lv_obj_clear_state(slider_group->label, STATE_DISABLED);
        lv_obj_clear_state(slider_group->name, STATE_DISABLED);
    } else {
        lv_obj_add_state(slider_group->slider, STATE_DISABLED);
        lv_obj_add_state(slider_group->label, STATE_DISABLED);
        lv_obj_add_state(slider_group->name, STATE_DISABLED);
    }
}

void btn_group_show(btn_group_t *btn_group, bool visible) {
    for (int i = 0; i < btn_group->valid; ++i) {
        if (visible) {
            lv_obj_clear_flag(btn_group->btn_a[i].label, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(btn_group->btn_a[i].label, LV_OBJ_FLAG_HIDDEN);
        }
    }

    if (btn_group->sw) {
        if (visible)
            lv_obj_clear_flag(btn_group->sw, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(btn_group->sw, LV_OBJ_FLAG_HIDDEN);
    }

    int sel = btn_group_get_sel(btn_group);
    if (visible) {
        lv_obj_clear_flag(btn_group->btn_a[sel].arrow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(btn_group->btn_a[sel].label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(btn_group->label, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(btn_group->btn_a[sel].arrow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(btn_group->btn_a[sel].label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(btn_group->label, LV_OBJ_FLAG_HIDDEN);
    }
}

void btn_group_enable(btn_group_t *btn_group, bool enable) {
    for (int i = 0; i < btn_group->valid; ++i) {
        if (enable) {
            lv_obj_clear_state(btn_group->btn_a[i].label, STATE_DISABLED);
        } else {
            lv_obj_add_state(btn_group->btn_a[i].label, STATE_DISABLED);
        }
    }

    if (btn_group->sw) {
        if (enable)
            lv_obj_clear_state(btn_group->sw, STATE_DISABLED);
        else
            lv_obj_add_state(btn_group->sw, STATE_DISABLED);
    }

    const int sel = btn_group_get_sel(btn_group);
    if (enable) {
        lv_obj_clear_state(btn_group->label, STATE_DISABLED);
        lv_obj_clear_flag(btn_group->btn_a[sel].arrow, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_state(btn_group->label, STATE_DISABLED);
        lv_obj_add_flag(btn_group->btn_a[sel].arrow, LV_OBJ_FLAG_HIDDEN);
    }
}
