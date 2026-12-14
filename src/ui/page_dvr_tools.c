/* DVR Tools: pilot logo for recordings, phone download, SD card time left and
 * clip clean-up. */
#include "page_dvr_tools.h"

#include <stdio.h>
#include <string.h>

#include <minIni.h>

#include "../conf/ui.h"

#include "core/common.hh"
#include "core/dvr_extras.h"
#include "core/flight_log.h"
#include "core/web_ctl.h"
#include "core/settings.h"
#include "lang/language.h"
#include "record/logo_file.h"
#include "ui/page_common.h"
#include "ui/ui_style.h"

enum {
    ROW_LOGO = 0,
    ROW_CORNER,
    ROW_SIZE,
    ROW_WEB,
    ROW_CLEAN,
    ROW_BACK,
    ROW_NOTE,

    ROW_COUNT
};

static lv_coord_t col_dsc[] = {UI_DVRTOOLS_COLS};
static lv_coord_t row_dsc[] = {UI_RECORD_ROWS};

static btn_group_t btn_logo;
static btn_group_t btn_corner;
static btn_group_t btn_size;
static btn_group_t btn_web;
static lv_obj_t *clean_label;
static lv_obj_t *note;
static int confirm_clean = 0;
static lv_timer_t *note_timer = NULL;

static char logo_names[DVR_LOGO_LIST_MAX][DVR_LOGO_NAME_MAX];
static int logo_count = 0;

static void show_logo_choice(void) {
    char buf[24];
    if (g_setting.record.logo[0] == '\0') {
        snprintf(buf, sizeof(buf), "%s", _lang("None"));
    } else {
        // Drop ".png" and keep it short enough for the button.
        int n = (int)strlen(g_setting.record.logo) - 4;
        if (n > 14)
            snprintf(buf, sizeof(buf), "%.12s..", g_setting.record.logo);
        else
            snprintf(buf, sizeof(buf), "%.*s", n, g_setting.record.logo);
    }
    lv_label_set_text(btn_logo.btn_a[0].label, buf);
}

static void flight_time(char *buf, size_t size, long s) {
    if (s >= 3600)
        snprintf(buf, size, "%ldh %02ldm", s / 3600, s / 60 % 60);
    else
        snprintf(buf, size, "%ldm %02lds", s / 60, s % 60);
}

static void update_note(void) {
    static char buf[800];
    char sd[160];
    dvr_sd_summary(sd, sizeof(sd));

    // Session stats: today's recorded flights from lumen/flights.csv.
    flight_stats_t today;
    flight_log_today(&today);
    char stats[320];
    if (today.flights == 0) {
        snprintf(stats, sizeof(stats), "Today: no flights recorded yet.");
    } else {
        char total[24], longest[24];
        flight_time(total, sizeof(total), today.seconds);
        flight_time(longest, sizeof(longest), today.longest);
        int n = snprintf(stats, sizeof(stats), "Today: %d flight%s, %s in the air, longest %s.",
                         today.flights, today.flights == 1 ? "" : "s", total, longest);
        // the latest three, newest first
        for (int i = 0; i < today.last_count && i < 3 && n > 0 && n < (int)sizeof(stats); i++)
            n += snprintf(stats + n, sizeof(stats) - n, "%s%s", i ? "    " : "\n    ", today.last[i]);
    }

    const char *addr = dvr_web_address();
    char web[200];
    if (!g_setting.record.web)
        snprintf(web, sizeof(web), "Phone page is off.");
    else if (addr)
        snprintf(web, sizeof(web), "Phone page (clips, settings, stats): open  http://lumen.local  (or http://%s) on the same Wi-Fi.", addr);
    else
        snprintf(web, sizeof(web), "Phone page: turn on Wi-Fi to use clips, settings and stats from your phone.");

    snprintf(buf, sizeof(buf), "%s\n%s\n%s\n%s",
             sd, stats, web,
             logo_count ? "The logo is added to recordings only, never to what you see."
                        : "Put PNG logos in /lumen/logos on the SD card to pick one here.");
    lv_label_set_text(note, buf);
}

static void cancel_clean(void) {
    confirm_clean = 0;
    lv_label_set_text(clean_label, _lang("Delete Unstarred Clips"));
}

static void note_timer_cb(lv_timer_t *t) {
    (void)t;
    update_note();
}

static lv_obj_t *page_dvr_tools_create(lv_obj_t *parent, panel_arr_t *arr) {
    char buf[128];
    lv_obj_t *page = lv_menu_page_create(parent, NULL);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(page, UI_PAGE_VIEW_SIZE);
    lv_obj_add_style(page, &style_subpage, LV_PART_MAIN);

    lv_obj_t *section = lv_menu_section_create(page);
    lv_obj_add_style(section, &style_submenu, LV_PART_MAIN);
    lv_obj_set_size(section, UI_PAGE_VIEW_SIZE);

    snprintf(buf, sizeof(buf), "%s:", _lang("DVR Tools"));
    create_text(NULL, section, false, buf, LV_MENU_ITEM_BUILDER_VARIANT_2);

    lv_obj_t *cont = lv_obj_create(section);
    lv_obj_set_size(cont, UI_PAGE_VIEW_SIZE);
    lv_obj_set_pos(cont, 0, 0);
    lv_obj_set_layout(cont, LV_LAYOUT_GRID);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_style(cont, &style_context, LV_PART_MAIN);
    lv_obj_set_style_grid_column_dsc_array(cont, col_dsc, 0);
    lv_obj_set_style_grid_row_dsc_array(cont, row_dsc, 0);

    create_select_item(arr, cont);

    create_btn_group_item(&btn_logo, cont, 1, _lang("Pilot Logo"), _lang("None"), "", "", "", ROW_LOGO);
    create_btn_group_item(&btn_corner, cont, 4, _lang("Logo Corner"), _lang("Top L"), _lang("Top R"), _lang("Bot L"), _lang("Bot R"), ROW_CORNER);
    create_btn_group_item(&btn_size, cont, 3, _lang("Logo Size"), _lang("Small"), _lang("Medium"), _lang("Large"), "", ROW_SIZE);
    create_btn_group_item(&btn_web, cont, 2, _lang("Phone Download"), _lang("On"), _lang("Off"), "", "", ROW_WEB);
    clean_label = create_label_item(cont, _lang("Delete Unstarred Clips"), 1, ROW_CLEAN, 3);
    snprintf(buf, sizeof(buf), "< %s", _lang("Back"));
    create_label_item(cont, buf, 1, ROW_BACK, 1);

    note = lv_label_create(cont);
    lv_obj_set_style_text_font(note, UI_PAGE_LABEL_FONT, 0);
    lv_obj_set_style_text_align(note, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_text_color(note, lv_color_hex(TEXT_COLOR_DEFAULT), 0);
    lv_obj_set_style_pad_top(note, UI_PAGE_TEXT_PAD, 0);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    lv_obj_set_grid_cell(note, LV_GRID_ALIGN_START, 1, 5, LV_GRID_ALIGN_START, ROW_NOTE, 4);
    lv_obj_clear_flag(arr->panel[ROW_NOTE], FLAG_SELECTABLE);

    btn_group_set_sel(&btn_logo, 0);
    btn_group_set_sel(&btn_corner, g_setting.record.logo_corner);
    btn_group_set_sel(&btn_size, g_setting.record.logo_size);
    btn_group_set_sel(&btn_web, g_setting.record.web ? 0 : 1);
    show_logo_choice();
    logo_count = dvr_logo_list(logo_names, DVR_LOGO_LIST_MAX);
    update_note();

    return page;
}

static void page_dvr_tools_enter(void) {
    logo_count = dvr_logo_list(logo_names, DVR_LOGO_LIST_MAX);
    cancel_clean();
    show_logo_choice();
    update_note();
    if (note_timer == NULL)
        note_timer = lv_timer_create(note_timer_cb, 3000, NULL);
}

static void page_dvr_tools_exit(void) {
    cancel_clean();
    if (note_timer) {
        lv_timer_del(note_timer);
        note_timer = NULL;
    }
}

static void page_dvr_tools_on_roller(uint8_t key) {
    (void)key;
    if (confirm_clean == 1)
        cancel_clean();
}

// Steps through None and each PNG on the card.
static void next_logo(void) {
    logo_count = dvr_logo_list(logo_names, DVR_LOGO_LIST_MAX);
    int current = -1;
    for (int i = 0; i < logo_count; i++) {
        if (strcmp(logo_names[i], g_setting.record.logo) == 0)
            current = i;
    }
    int const next = current + 1; // -1 (None) -> 0, last -> logo_count (None)
    if (next >= logo_count)
        g_setting.record.logo[0] = '\0';
    else
        snprintf(g_setting.record.logo, sizeof(g_setting.record.logo), "%s", logo_names[next]);
    ini_puts("record", "logo", g_setting.record.logo, SETTING_INI);
    show_logo_choice();
    dvr_logo_refresh();
    update_note();
}

static void page_dvr_tools_on_click(uint8_t key, int sel) {
    (void)key;
    char buf[160];

    if (sel != ROW_CLEAN && confirm_clean)
        cancel_clean();

    switch (sel) {
    case ROW_LOGO:
        next_logo();
        break;
    case ROW_CORNER:
        btn_group_toggle_sel(&btn_corner);
        g_setting.record.logo_corner = btn_group_get_sel(&btn_corner);
        ini_putl("record", "logo_corner", g_setting.record.logo_corner, SETTING_INI);
        dvr_logo_refresh();
        break;
    case ROW_SIZE:
        btn_group_toggle_sel(&btn_size);
        g_setting.record.logo_size = btn_group_get_sel(&btn_size);
        ini_putl("record", "logo_size", g_setting.record.logo_size, SETTING_INI);
        dvr_logo_refresh();
        break;
    case ROW_WEB:
        btn_group_toggle_sel(&btn_web);
        g_setting.record.web = btn_group_get_sel(&btn_web) == 0;
        settings_put_bool("record", "web", g_setting.record.web);
        dvr_web_apply();
        update_note();
        break;
    case ROW_CLEAN:
        if (confirm_clean == 1) {
            int const n = dvr_delete_unmarked();
            if (n < 0)
                snprintf(buf, sizeof(buf), "%s #FF9F0A %s#", _lang("Delete Unstarred Clips"), _lang("Stop recording first"));
            else
                snprintf(buf, sizeof(buf), "%s #30D158 %d %s#", _lang("Delete Unstarred Clips"), n, _lang("deleted"));
            lv_label_set_text(clean_label, buf);
            confirm_clean = 2;
            update_note();
        } else {
            snprintf(buf, sizeof(buf), "%s #FF453A %s#", _lang("Delete Unstarred Clips"), _lang("Press again to delete, scroll to cancel"));
            lv_label_set_text(clean_label, buf);
            confirm_clean = 1;
        }
        break;
    default:
        break;
    }
}

// Logo choices changed from the phone page show up here too.
static void page_dvr_tools_on_update(uint32_t delta_ms) {
    static uint32_t seen;
    (void)delta_ms;
    if (seen == g_web_settings_gen)
        return;
    seen = g_web_settings_gen;
    btn_group_set_sel(&btn_corner, g_setting.record.logo_corner);
    btn_group_set_sel(&btn_size, g_setting.record.logo_size);
    show_logo_choice();
}

page_pack_t pp_dvr_tools = {
    .p_arr = {
        .cur = 0,
        .max = ROW_BACK + 1,
    },
    .name = "DVR Tools",
    .create = page_dvr_tools_create,
    .enter = page_dvr_tools_enter,
    .exit = page_dvr_tools_exit,
    .on_created = NULL,
    .on_update = page_dvr_tools_on_update,
    .on_roller = page_dvr_tools_on_roller,
    .on_click = page_dvr_tools_on_click,
    .on_right_button = NULL,
};
