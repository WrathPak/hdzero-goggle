#include <string.h>
#include <unistd.h>
#include "core/osd.h"
#include "platform/paths.h"
#include "ui/ui_main_menu.h"

#include <stdio.h>
#include <stdlib.h>

#include <log/log.h>

#include "../conf/ui.h"

#include "common.hh"
#include "core/app_state.h"
#include "driver/hardware.h"
#include "driver/mcp3021.h"
#include "driver/screen.h"
#include "lang/language.h"
#include "ui/page_analog_rssi.h"
#include "ui/page_audio.h"
#include "ui/page_autoscan.h"
#include "ui/page_clock.h"
#include "ui/page_common.h"
#include "ui/page_elrs.h"
#include "ui/page_fans.h"
#include "ui/page_focus_chart.h"
#include "ui/page_headtracker.h"
#include "ui/page_imagesettings.h"
#include "ui/page_input.h"
#include "ui/page_osd.h"
#include "ui/page_playback.h"
#include "ui/page_power.h"
#include "ui/page_record.h"
#include "ui/page_scannow.h"
#include "ui/page_sleep.h"
#include "ui/page_source.h"
#include "ui/page_storage.h"
#include "ui/page_dvr_tools.h"
#include "ui/page_spectrum.h"
#include "ui/page_gh_update.h"
#include "ui/page_version.h"
#include "ui/page_wifi.h"
#include "ui/ui_image_setting.h"
#include "ui/ui_keyboard.h"
#include "ui/ui_porting.h"
#include "ui/ui_style.h"
#include "ui/ui_theme.h"

LV_IMG_DECLARE(img_arrow);

progress_bar_t progress_bar;

static lv_obj_t *menu;
static lv_obj_t *root_page;
static lv_obj_t *sidebar_section; // section headers and one entry per page
static lv_obj_t *key_hint;        // dial hints under the panel
static lv_obj_t *key_hint_press;  // what a press does here
static lv_obj_t *key_hint_hold;   // what a long press does here
static void key_hint_create(void);

/**
 * To contain all menu pages.
 */

#define PAGE_PACK_MAX_NUM 24

static page_pack_t *page_packs[PAGE_PACK_MAX_NUM];
static lv_obj_t *sidebar_entries[PAGE_PACK_MAX_NUM]; // entry per page_packs index
static lv_obj_t *sidebar_scroll_target[PAGE_PACK_MAX_NUM]; // header for a group's first entry
static size_t page_packs_count = 0;
static page_pack_t *post_bootup_actions[PAGE_PACK_MAX_NUM];
static size_t post_bootup_actions_count = 0;
static bool bootup_actions_fired = false;

static page_pack_t *find_pp(lv_obj_t *page) {
    for (uint32_t i = 0; i < page_packs_count; i++) {
        if (page_packs[i]->page == page) {
            return page_packs[i];
        }
    }
    return NULL;
}

static void select_menu_tab(page_pack_t *pp) {
    lv_obj_clear_flag(pp->icon, LV_OBJ_FLAG_HIDDEN);
#ifdef HDZBOXPRO
    lv_obj_set_style_bg_opa(((lv_menu_t *)menu)->selected_tab, LV_OPA_20, LV_STATE_CHECKED);
#else
    lv_obj_set_style_bg_opa(((lv_menu_t *)menu)->selected_tab, LV_OPA_50, LV_STATE_CHECKED);
#endif
}

static void deselect_menu_tab(page_pack_t *pp) {
    // LV_OPA_20 is the default for pressed menu
    // see lv_theme_default.c styles->menu_pressed
    lv_obj_set_style_bg_opa(((lv_menu_t *)menu)->selected_tab, LV_OPA_20, LV_STATE_CHECKED);
    lv_obj_add_flag(pp->icon, LV_OBJ_FLAG_HIDDEN);
}

void submenu_enter(void) {
    page_pack_t *pp = find_pp(lv_menu_get_cur_main_page(menu));
    if (!pp) {
        return;
    }

    select_menu_tab(pp);

    if (pp->p_arr.max) {
        // if we have selectable entries, select the first selectable one
        for (pp->p_arr.cur = 0; !lv_obj_has_flag(pp->p_arr.panel[pp->p_arr.cur], FLAG_SELECTABLE); ++pp->p_arr.cur)
            ;
        set_select_item(&pp->p_arr, pp->p_arr.cur);
    }

    if (pp->enter) {
        // if your page as a enter event handler, call it
        pp->enter();
    }
}

void submenu_right_button(bool is_short) {
    page_pack_t *pp = find_pp(lv_menu_get_cur_main_page(menu));
    if (!pp) {
        return;
    }

    if (pp->on_right_button) {
        // if your page has a right_button event handler, call it
        pp->on_right_button(is_short);
    }
}

void submenu_roller(uint8_t key) {
    page_pack_t *pp = find_pp(lv_menu_get_cur_main_page(menu));
    if (!pp) {
        return;
    }

    if (pp->p_arr.max) {
        // if we have selectable entries, move selection
        if (key == DIAL_KEY_UP) {
            do {
                if (pp->p_arr.cur < pp->p_arr.max - 1)
                    pp->p_arr.cur++;
                else
                    pp->p_arr.cur = 0;
            } while (!lv_obj_has_flag(pp->p_arr.panel[pp->p_arr.cur], FLAG_SELECTABLE));
        } else if (key == DIAL_KEY_DOWN) {
            do {
                if (pp->p_arr.cur > 0)
                    pp->p_arr.cur--;
                else
                    pp->p_arr.cur = pp->p_arr.max - 1;
            } while (!lv_obj_has_flag(pp->p_arr.panel[pp->p_arr.cur], FLAG_SELECTABLE));
        }
        LOGI("submenu_roller %d, %d", pp->p_arr.cur, pp->p_arr.max - 1);
        set_select_item(&pp->p_arr, pp->p_arr.cur);
    }

    // Allow roller to have latest item selected
    if (pp->on_roller) {
        // if your page as a roller event handler, call it
        pp->on_roller(key);
    }
}

// the submenu pages called on_roller event handler has to update
// the selection by setting pp->p_arr.cur if a selection change is needed
void submenu_roller_no_selection_change(uint8_t key) {
    page_pack_t *pp = find_pp(lv_menu_get_cur_main_page(menu));
    if (!pp) {
        return;
    }

    if (pp->on_roller) {
        // if your page as a roller event handler, call it
        pp->on_roller(key);
    }

    set_select_item(&pp->p_arr, pp->p_arr.cur);
}

bool submenu_back() {
    page_pack_t *pp = find_pp(lv_menu_get_cur_main_page(menu));
    if (pp && pp->on_back && pp->on_back()) {
        // Page absorbed the back gesture; stay on the page.
        return true;
    }
    submenu_exit();
    return false;
}

void submenu_exit() {
    LOGI("submenu_exit");
    app_state_push(APP_STATE_MAINMENU);

    page_pack_t *pp = find_pp(lv_menu_get_cur_main_page(menu));
    if (!pp) {
        return;
    }

    deselect_menu_tab(pp);

    if (pp->exit) {
        // if your page as a exit event handler, call it
        pp->exit();
    }

    if (pp->p_arr.max) {
        // if we have selectable icons, reset the selector
        pp->p_arr.cur = 0;
        set_select_item(&pp->p_arr, -1);
    }
}

void submenu_click(void) {
    page_pack_t *pp = find_pp(lv_menu_get_cur_main_page(menu));
    if (!pp) {
        return;
    }

    if (pp->on_click) {
        // if your page as a click event handler, call it
        pp->on_click(DIAL_KEY_CLICK, pp->p_arr.cur);
    }

    if (pp->p_arr.max && g_app_state != APP_STATE_WIFI) {
        // if we have selectable icons, check if we hit the back button
        if (pp->p_arr.cur == pp->p_arr.max - 1) {
            submenu_exit();
        }
    }
}

void menu_nav(uint8_t key) {
    static int8_t selected = 0;
    LOGI("menu_nav: key = %d,sel = %d", key, selected);
    if (key == DIAL_KEY_DOWN) {
        selected--;
        if (selected < 0)
            selected += page_packs_count;
    } else if (key == DIAL_KEY_UP) {
        selected++;
        if (selected >= page_packs_count)
            selected -= page_packs_count;
    }
    lv_obj_t *entry = sidebar_entries[selected];
    lv_event_send(entry, LV_EVENT_CLICKED, NULL);
    // The newly shown page fades in rather than cutting over.
    lv_obj_t *page = lv_menu_get_cur_main_page(menu);
    if (page)
        lv_obj_fade_in(page, THEME_MOTION_PAGE, 0);
    // The sidebar holds more entries than fit the screen; keep the selected
    // entry visible (the sidebar is scrollable but nothing else scrolls it).
    // The first entry of a group brings its section header into view too.
    lv_obj_scroll_to_view(entry, LV_ANIM_ON);
    if (sidebar_scroll_target[selected])
        lv_obj_scroll_to_view(sidebar_scroll_target[selected], LV_ANIM_ON);
}

static void menu_reinit(void) {
    LOGI("menu_reinit");

    page_pack_t *pp = find_pp(lv_menu_get_cur_main_page(menu));
    if (!pp) {
        return;
    }

    if (pp == &pp_scannow) {
        scan_reinit();
    }

    deselect_menu_tab(pp);

    if (pp->p_arr.max) {
        // if we have selectable icons, reset the selector
        pp->p_arr.cur = 0;
        set_select_item(&pp->p_arr, -1);
    }
}

// The wallpaper behind the menu, and its blurred copy seen through the panel.
// Both are NULL when there is no wallpaper file.
static lv_obj_t *wallpaper;
static lv_obj_t *glass;

// Builds "A:<sd card>/lumen/<name>" for LVGL and returns true when the file
// exists. Extras are optional and live only on the SD card.
static bool sd_extra_path(char *lv_path, size_t size, const char *name) {
    char fs_path[128];
    snprintf(fs_path, sizeof(fs_path), "%s/%s/%s", path_extsd(), SD_EXTRAS_DIR, name);
    if (access(fs_path, F_OK) != 0)
        return false;
    snprintf(lv_path, size, "A:%s", fs_path);
    return true;
}

// Decodes a picture file once into memory. LVGL's image cache is off, so a
// file source would be re-read and re-decoded on every redraw (for JPEGs, slice
// by slice) - that more than doubled the menu's CPU time with a wallpaper.
// With tint_opa > 0 the tint colour is mixed in here, once, instead of by an
// img_recolor style on every draw. Returns false when the file cannot be read.
static bool img_load(const char *src, lv_img_dsc_t *out, lv_color_t tint, lv_opa_t tint_opa) {
    lv_img_decoder_dsc_t dec;
    if (lv_img_decoder_open(&dec, src, lv_color_white(), 0) != LV_RES_OK)
        return false;

    bool ok = false;
    lv_coord_t const w = dec.header.w, h = dec.header.h;
    size_t const size = (size_t)w * h * sizeof(lv_color_t);
    lv_color_t *px = NULL;
    // The JPEG decoder reports "raw" but delivers true-colour lines.
    bool const jpeg_lines = dec.header.cf == LV_IMG_CF_RAW && dec.img_data == NULL;
    if ((dec.header.cf == LV_IMG_CF_TRUE_COLOR || jpeg_lines) && w > 0 && h > 0)
        px = lv_mem_alloc(size);
    if (px) {
        ok = true;
        if (dec.img_data) {
            memcpy(px, dec.img_data, size);
        } else {
            for (lv_coord_t y = 0; y < h && ok; y++)
                ok = lv_img_decoder_read_line(&dec, 0, y, w, (uint8_t *)(px + (size_t)y * w)) == LV_RES_OK;
        }
        if (ok && tint_opa > 0) {
            for (size_t i = 0; i < (size_t)w * h; i++)
                px[i] = lv_color_mix(tint, px[i], tint_opa);
        }
    }
    lv_img_decoder_close(&dec);

    if (!ok) {
        lv_mem_free(px);
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->header.always_zero = 0;
    out->header.w = w;
    out->header.h = h;
    out->header.cf = LV_IMG_CF_TRUE_COLOR;
    out->data_size = size;
    out->data = (const uint8_t *)px;
    return true;
}

static void img_free(lv_img_dsc_t *img) {
    lv_mem_free((void *)img->data);
    img->data = NULL;
}

// A full-screen picture behind the panel, and a rounded "glass" layer the
// size of the panel showing the pre-blurred copy. Real blur is too costly on
// the goggles, so the frosted look is baked into the second picture.
static void wallpaper_create(void) {
    static lv_img_dsc_t sharp_img, frost_img;
    char sharp_src[140], blur_src[140];
    if (!sd_extra_path(sharp_src, sizeof(sharp_src), WALLPAPER_IMG) ||
        !sd_extra_path(blur_src, sizeof(blur_src), WALLPAPER_BLUR_IMG))
        return;
    if (!img_load(sharp_src, &sharp_img, THEME_PANEL, 0))
        return;
    if (!img_load(blur_src, &frost_img, THEME_PANEL, THEME_GLASS_TINT_OPA)) {
        img_free(&sharp_img);
        return;
    }

    wallpaper = lv_img_create(lv_scr_act());
    lv_img_set_src(wallpaper, &sharp_img);
    lv_obj_set_pos(wallpaper, 0, 0);
    lv_obj_clear_flag(wallpaper, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    const lv_coord_t panel_x = (LV_HOR_RES - THEME_PANEL_W) / 2;
    glass = lv_obj_create(lv_scr_act());
    lv_obj_remove_style_all(glass);
    lv_obj_set_size(glass, THEME_PANEL_W, THEME_PANEL_H);
    lv_obj_set_pos(glass, panel_x, THEME_PANEL_Y);
    lv_obj_set_style_radius(glass, THEME_PANEL_RADIUS, 0);
    lv_obj_set_style_clip_corner(glass, true, 0);
    lv_obj_clear_flag(glass, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *frost = lv_img_create(glass);
    lv_img_set_src(frost, &frost_img); // tint already mixed in by img_load
    lv_obj_set_pos(frost, -panel_x, -THEME_PANEL_Y);
}

static void wallpaper_show(bool show) {
    if (!wallpaper)
        return;
    if (show) {
        lv_obj_clear_flag(wallpaper, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(glass, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(wallpaper, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(glass, LV_OBJ_FLAG_HIDDEN);
    }
}

static lv_img_dsc_t startup_img;

static void startup_logo_delete(lv_anim_t *a) {
    lv_obj_del((lv_obj_t *)a->var);
    img_free(&startup_img);
}

static void startup_logo_set_opa(void *obj, int32_t v) {
    lv_obj_set_style_opa((lv_obj_t *)obj, v, 0);
}

// A full-screen logo over everything while the goggles start, read from the
// SD card. It holds, then fades out and deletes itself. No file, no logo.
void main_menu_startup_logo(void) {
    char src[140];
    if (!sd_extra_path(src, sizeof(src), STARTUP_IMG) ||
        !img_load(src, &startup_img, lv_color_black(), 0))
        return;

    lv_obj_t *cover = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(cover);
    lv_obj_set_size(cover, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(cover, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(cover, LV_OPA_COVER, 0);
    lv_obj_clear_flag(cover, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *logo = lv_img_create(cover);
    lv_img_set_src(logo, &startup_img);
    lv_obj_center(logo);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, cover);
    lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_exec_cb(&a, startup_logo_set_opa);
    lv_anim_set_delay(&a, THEME_STARTUP_HOLD_MS);
    lv_anim_set_time(&a, THEME_STARTUP_FADE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
    lv_anim_set_ready_cb(&a, startup_logo_delete);
    lv_anim_start(&a);
}

bool main_menu_is_shown(void) {
    return !lv_obj_has_flag(menu, LV_OBJ_FLAG_HIDDEN);
}

void main_menu_show(bool is_show) {
    if (is_show) {
        menu_reinit();
        lv_obj_clear_flag(menu, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(menu, LV_OBJ_FLAG_HIDDEN);
    }
    wallpaper_show(is_show);
}

// Sidebar groups, in display order. Each page shows under one heading with a
// tile in its group's color.
typedef struct {
    const char *name;
    uint32_t color;
} menu_group_t;

enum { GROUP_VIDEO, GROUP_DISPLAY, GROUP_RECORDING, GROUP_NETWORK, GROUP_POWER, GROUP_GENERAL };

static const menu_group_t menu_groups[] = {
    [GROUP_VIDEO] = {"Video link", 0x0A84FF},
    [GROUP_DISPLAY] = {"Display", 0x5E5CE6},
    [GROUP_RECORDING] = {"Recording", 0xFF375F},
    [GROUP_NETWORK] = {"Network", 0x30D158},
    [GROUP_POWER] = {"Power", 0xFF9F0A},
    [GROUP_GENERAL] = {"General", 0x8E8E93},
};

static int page_group[PAGE_PACK_MAX_NUM];
static const char *page_symbol[PAGE_PACK_MAX_NUM];

static void main_menu_add_page(page_pack_t *pp, int group, const char *symbol) {
    page_group[page_packs_count] = group;
    page_symbol[page_packs_count] = symbol;
    page_packs[page_packs_count++] = pp;
}

static void main_menu_create_header(lv_obj_t *section, const char *name) {
    lv_obj_t *label = lv_label_create(section);
    char buf[32];
    snprintf(buf, sizeof(buf), "%s", _lang(name));
    for (char *c = buf; *c; c++)
        if (*c >= 'a' && *c <= 'z')
            *c -= 'a' - 'A';
    lv_label_set_text(label, buf);
    lv_obj_set_style_text_font(label, THEME_FONT_SECTION, 0);
    lv_obj_set_style_text_color(label, THEME_WHITE, 0);
    lv_obj_set_style_text_opa(label, THEME_TEXT_TERTIARY, 0);
    lv_obj_set_style_text_letter_space(label, 1, 0);
    lv_obj_set_style_pad_left(label, 12, 0);
    lv_obj_set_style_pad_top(label, THEME_TITLE_GAP, 0);
    lv_obj_set_style_pad_bottom(label, 4, 0);
}

static lv_obj_t *main_menu_create_entry(lv_obj_t *menu, lv_obj_t *section, page_pack_t *pp,
                                        uint32_t tile_color, const char *symbol) {
    // The selected entry's highlight eases in and out.
    static const lv_style_prop_t highlight_props[] = {LV_STYLE_BG_OPA, 0};
    static lv_style_transition_dsc_t highlight_trans;
    static lv_style_t highlight_style;
    static bool highlight_ready = false;
    if (!highlight_ready) {
        lv_style_transition_dsc_init(&highlight_trans, highlight_props, lv_anim_path_ease_out,
                                     THEME_MOTION_FAST, 0, NULL);
        lv_style_init(&highlight_style);
        lv_style_set_transition(&highlight_style, &highlight_trans);
        highlight_ready = true;
    }

    LOGD("creating main menu entry %s", pp->name);

    pp->page = pp->create(menu, &pp->p_arr);

    // One sidebar entry: a rounded row that lights up when its page is shown.
    lv_obj_t *cont = lv_menu_cont_create(section);
    lv_obj_set_size(cont, LV_PCT(100), THEME_SIDEBAR_ROW_H);
    lv_obj_set_style_pad_hor(cont, 12, 0);
    lv_obj_set_style_pad_ver(cont, 0, 0);
    lv_obj_set_style_radius(cont, THEME_SIDEBAR_RADIUS, 0);
    lv_obj_set_style_bg_opa(cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(cont, THEME_WHITE, LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(cont, THEME_HIGHLIGHT_OPA, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(cont, THEME_WHITE, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(cont, THEME_HIGHLIGHT_OPA, LV_STATE_PRESSED);
    lv_obj_add_style(cont, &highlight_style, 0);
    lv_obj_add_style(cont, &highlight_style, LV_STATE_CHECKED);
    lv_obj_set_style_pad_column(cont, 10, 0);

    // Colored icon tile.
    lv_obj_t *tile = lv_obj_create(cont);
    lv_obj_remove_style_all(tile);
    lv_obj_set_size(tile, THEME_TILE, THEME_TILE);
    lv_obj_set_style_radius(tile, THEME_TILE_RADIUS, 0);
    lv_obj_set_style_bg_color(tile, lv_color_hex(tile_color), 0);
    lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
    lv_obj_clear_flag(tile, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *glyph = lv_label_create(tile);
    lv_label_set_text(glyph, symbol);
    lv_obj_set_style_text_font(glyph, THEME_TILE > 30 ? &lv_font_montserrat_20 : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(glyph, THEME_WHITE, 0);
    lv_obj_center(glyph);

    pp->label = lv_label_create(cont);
    lv_label_set_text(pp->label, _lang(pp->name));
    lv_obj_set_style_text_font(pp->label, THEME_FONT_BODY_EMPH, 0);
    lv_obj_set_style_text_color(pp->label, THEME_WHITE, 0);
    lv_obj_set_flex_grow(pp->label, 1);
    lv_label_set_long_mode(pp->label, LV_LABEL_LONG_DOT);

    // Chevron shown while the page has focus (replaces the red arrow).
    pp->icon = lv_label_create(cont);
    lv_label_set_text(pp->icon, LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_font(pp->icon, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(pp->icon, THEME_ACCENT, 0);
    lv_obj_add_flag(pp->icon, LV_OBJ_FLAG_HIDDEN);

    lv_menu_set_load_page_event(menu, cont, pp->page);

    if (pp->on_created) {
        pp->on_created();
    }
    LOGD("Done");
    return cont;
}

static int post_bootup_actions_cmp(const void *lhs, const void *rhs) {
    page_pack_t *lpp = *(page_pack_t **)lhs;
    page_pack_t *rpp = *(page_pack_t **)rhs;
    const int32_t lpri = lpp->post_bootup_run_priority;
    const int32_t rpri = rpp->post_bootup_run_priority;

    if (lpri < rpri) {
        return -1;
    } else if (lpri > rpri) {
        return 1;
    }

    return 0;
}

void main_menu_init(void) {
    // Initialize All Pages
    main_menu_add_page(&pp_scannow, GROUP_VIDEO, LV_SYMBOL_REFRESH);
    main_menu_add_page(&pp_source, GROUP_VIDEO, LV_SYMBOL_SHUFFLE);
    main_menu_add_page(&pp_autoscan, GROUP_VIDEO, LV_SYMBOL_NEXT);
#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
    main_menu_add_page(&pp_analog_rssi, GROUP_VIDEO, LV_SYMBOL_BARS);
    main_menu_add_page(&pp_spectrum, GROUP_VIDEO, LV_SYMBOL_BARS);
#endif
    main_menu_add_page(&pp_imagesettings, GROUP_DISPLAY, LV_SYMBOL_TINT);
    main_menu_add_page(&pp_osd, GROUP_DISPLAY, LV_SYMBOL_EYE_OPEN);
    main_menu_add_page(&pp_focus_chart, GROUP_DISPLAY, LV_SYMBOL_IMAGE);
    main_menu_add_page(&pp_headtracker, GROUP_DISPLAY, LV_SYMBOL_GPS);
    main_menu_add_page(&pp_record, GROUP_RECORDING, LV_SYMBOL_VIDEO);
    main_menu_add_page(&pp_playback, GROUP_RECORDING, LV_SYMBOL_PLAY);
    main_menu_add_page(&pp_storage, GROUP_RECORDING, LV_SYMBOL_SD_CARD);
    main_menu_add_page(&pp_dvr_tools, GROUP_RECORDING, LV_SYMBOL_IMAGE);
    main_menu_add_page(&pp_audio, GROUP_RECORDING, LV_SYMBOL_VOLUME_MAX);
    if (g_setting.has_all_features) {
        main_menu_add_page(&pp_elrs, GROUP_NETWORK, LV_SYMBOL_BLUETOOTH);
        main_menu_add_page(&pp_wifi, GROUP_NETWORK, LV_SYMBOL_WIFI);
    }
    main_menu_add_page(&pp_power, GROUP_POWER, LV_SYMBOL_CHARGE);
    main_menu_add_page(&pp_fans, GROUP_POWER, LV_SYMBOL_LOOP);
    main_menu_add_page(&pp_sleep, GROUP_POWER, LV_SYMBOL_EYE_CLOSE);
    main_menu_add_page(&pp_input, GROUP_GENERAL, LV_SYMBOL_KEYBOARD);
    main_menu_add_page(&pp_clock, GROUP_GENERAL, LV_SYMBOL_BELL);
    main_menu_add_page(&pp_version, GROUP_GENERAL, LV_SYMBOL_DOWNLOAD);
    main_menu_add_page(&pp_gh_update, GROUP_GENERAL, LV_SYMBOL_DOWNLOAD);

    lv_obj_set_style_bg_color(lv_scr_act(), THEME_BACKDROP, 0);
    wallpaper_create();

    // A rounded panel floating over the wallpaper (or a dark backdrop without one).
    menu = lv_menu_create(lv_scr_act());
    lv_obj_clear_flag(menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(menu, THEME_PANEL, 0);
    lv_obj_set_style_bg_opa(menu, wallpaper ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
    lv_obj_set_style_radius(menu, THEME_PANEL_RADIUS, 0);
    lv_obj_set_style_clip_corner(menu, true, 0);
    lv_obj_set_style_border_width(menu, 1, 0);
    lv_obj_set_style_border_color(menu, THEME_WHITE, 0);
    lv_obj_set_style_border_opa(menu, THEME_BORDER_OPA, 0);
    lv_obj_set_size(menu, THEME_PANEL_W, THEME_PANEL_H);
    lv_obj_align(menu, LV_ALIGN_TOP_MID, 0, THEME_PANEL_Y);

    root_page = lv_menu_page_create(menu, "aaa");

    // Sidebar title above the entries.
    lv_obj_t *title = lv_label_create(root_page);
    lv_label_set_text(title, _lang("Settings"));
    lv_obj_set_style_text_font(title, THEME_FONT_TITLE, 0);
    lv_obj_set_style_text_color(title, THEME_WHITE, 0);
    lv_obj_set_width(title, LV_PCT(100));
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_pad_left(title, 12, 0);
    lv_obj_set_style_pad_bottom(title, THEME_TITLE_GAP, 0);

    lv_obj_t *section = lv_menu_section_create(root_page);
    sidebar_section = section;

    int last_group = -1;
    for (uint32_t i = 0; i < page_packs_count; i++) {
        const int group = page_group[i];
        lv_obj_t *header = NULL;
        if (group != last_group) {
            main_menu_create_header(section, menu_groups[group].name);
            header = lv_obj_get_child(section, -1);
            last_group = group;
        }
        sidebar_entries[i] = main_menu_create_entry(menu, section, page_packs[i],
                                                    menu_groups[group].color, page_symbol[i]);
        // Scan Now sits right under the title; leave the list at its top there.
        sidebar_scroll_target[i] = (i == 0) ? NULL : header;
        if (page_packs[i]->post_bootup_run_priority > 0 && page_packs[i]->post_bootup_run_function != NULL) {
            post_bootup_actions[post_bootup_actions_count++] = page_packs[i];
        }
    }

    // Resort based on priority
    qsort(post_bootup_actions, post_bootup_actions_count, sizeof(post_bootup_actions[0]), post_bootup_actions_cmp);

    // The entry list scrolls under the fixed title.
    lv_obj_set_style_bg_opa(section, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(section, 0, 0);
    lv_obj_set_style_radius(section, 0, 0);
    lv_obj_set_style_pad_all(section, 0, 0);
    lv_obj_set_style_pad_row(section, THEME_SIDEBAR_GAP, 0);
    lv_obj_set_flex_flow(section, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_width(section, LV_PCT(100));
    lv_obj_set_flex_grow(section, 1);
    lv_obj_set_scrollbar_mode(section, LV_SCROLLBAR_MODE_OFF);

    lv_obj_set_size(root_page, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(root_page, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_hor(root_page, THEME_SIDEBAR_PAD_X, 0);
    lv_obj_set_style_pad_ver(root_page, THEME_SIDEBAR_PAD_Y, 0);
    lv_obj_set_style_pad_row(root_page, 0, 0);
    lv_obj_set_style_border_width(root_page, 1, 0);
    lv_obj_set_style_border_side(root_page, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_set_style_border_color(root_page, THEME_WHITE, 0);
    lv_obj_set_style_border_opa(root_page, THEME_HAIRLINE_OPA, 0);
    lv_obj_set_style_radius(root_page, 0, 0);
    lv_obj_set_flex_flow(root_page, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(root_page, LV_OBJ_FLAG_SCROLLABLE);

    lv_menu_set_sidebar_page(menu, root_page);
    lv_obj_add_flag(lv_menu_get_sidebar_header(menu), LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_opa(lv_menu_get_cur_sidebar_page(menu), LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(lv_menu_get_main_header(menu), LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(((lv_menu_t *)menu)->main, LV_OPA_TRANSP, 0);
    lv_obj_t *sidebar = ((lv_menu_t *)menu)->sidebar;
    lv_obj_set_style_bg_opa(sidebar, LV_OPA_TRANSP, 0);
    lv_obj_set_width(sidebar, THEME_SIDEBAR_W);
    lv_obj_set_style_pad_all(sidebar, 0, 0);
    lv_obj_set_scrollbar_mode(sidebar, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scrollbar_mode(lv_menu_get_cur_sidebar_page(menu), LV_SCROLLBAR_MODE_OFF);
    lv_event_send(sidebar_entries[0], LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(section, LV_OBJ_FLAG_SCROLLABLE);

    key_hint_create();

    progress_bar.bar = lv_bar_create(lv_scr_act());
    lv_obj_set_size(progress_bar.bar, UI_MENU_PROG_BAR_SIZE);
    lv_obj_align(progress_bar.bar, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(progress_bar.bar, LV_OBJ_FLAG_HIDDEN);
    progress_bar.start = 0;
    progress_bar.val = 0;


    // Create Keyboard Object
    keyboard_init();
}

static void bootup_action_completed() {
    bootup_actions_fired = false;
}

static void handle_bootup_action() {
    static page_pack_t **next_bootup_action = &post_bootup_actions[0];
    if (next_bootup_action - &post_bootup_actions[0] >= post_bootup_actions_count) {
        return;
    }

    (*next_bootup_action++)->post_bootup_run_function(bootup_action_completed);
}

// One hint: a key chip ("Press") followed by what it does ("Select").
static lv_obj_t *key_hint_add(const char *key, const char *action) {
    lv_obj_t *item = lv_obj_create(key_hint);
    lv_obj_remove_style_all(item);
    lv_obj_set_size(item, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(item, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(item, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(item, 8, 0);

    lv_obj_t *chip = lv_label_create(item);
    lv_label_set_text(chip, _lang(key));
    lv_obj_set_style_text_font(chip, THEME_FONT_CAPTION_EM, 0);
    lv_obj_set_style_text_color(chip, THEME_WHITE, 0);
    lv_obj_set_style_bg_color(chip, THEME_WHITE, 0);
    lv_obj_set_style_bg_opa(chip, THEME_FILL_OPA - 6, 0);
    lv_obj_set_style_radius(chip, 6, 0);
    lv_obj_set_style_pad_hor(chip, 8, 0);
    lv_obj_set_style_pad_ver(chip, 2, 0);

    lv_obj_t *label = lv_label_create(item);
    lv_label_set_text(label, _lang(action));
    lv_obj_set_style_text_font(label, THEME_FONT_CAPTION, 0);
    lv_obj_set_style_text_color(label, THEME_WHITE, 0);
    lv_obj_set_style_text_opa(label, (lv_opa_t)200, 0);
    return label;
}

static void key_hint_create(void) {
    key_hint = lv_obj_create(lv_scr_act());
    lv_obj_remove_style_all(key_hint);
    lv_obj_set_size(key_hint, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(key_hint, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(key_hint, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(key_hint, THEME_STATUS_GAP + 8, 0);
    lv_obj_clear_flag(key_hint, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(key_hint, LV_ALIGN_TOP_MID, 0, THEME_HINT_Y);

    key_hint_add("Scroll", "Move");
    key_hint_press = key_hint_add("Press", "Open");
    key_hint_hold = key_hint_add("Hold", "Video");
}

// Show the hints with the menu, worded for where the dial is: in the sidebar a
// long press leaves for video, inside a page it goes back to the sidebar.
static void key_hint_sync(void) {
    if (!key_hint)
        return;
    if (lv_obj_has_flag(menu, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(key_hint, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(key_hint, LV_OBJ_FLAG_HIDDEN);

    static int last = -1;
    const int in_sidebar = (g_app_state == APP_STATE_MAINMENU);
    if (in_sidebar != last) {
        last = in_sidebar;
        lv_label_set_text(key_hint_press, _lang(in_sidebar ? "Open" : "Select"));
        lv_label_set_text(key_hint_hold, _lang(in_sidebar ? "Video" : "Back"));
        lv_obj_align(key_hint, LV_ALIGN_TOP_MID, 0, THEME_HINT_Y);
    }
}

void main_menu_update() {
    static uint32_t delta_ms = 0;
    uint32_t now_ms = time_ms();

    delta_ms = now_ms - delta_ms;

    for (uint32_t i = 0; i < page_packs_count; i++) {
        if (page_packs[i]->on_update) {
            page_packs[i]->on_update(delta_ms);
        }
    }

    if (!bootup_actions_fired) {
        bootup_actions_fired = true;
        handle_bootup_action();
    }
    key_hint_sync();
    delta_ms = now_ms;
}

void progress_bar_update() {
    static uint8_t state = 0; // 0=idle, 1= in process
    static int frac = 0;      // tenths-of-a-percent carry for the fill rate

    switch (state) {
    case 0:
        if (progress_bar.start) { // to start the progress bar
            state = 1;
            lv_obj_add_flag(menu, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(progress_bar.bar, LV_OBJ_FLAG_HIDDEN);
            progress_bar.val = 0;
            frac = 0;
            // LOGI("Progress bar start");
        }
        break;

    case 1:
        if (progress_bar.start == 0) { // to end end progress bar
            state = 0;
            lv_obj_clear_flag(menu, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(progress_bar.bar, LV_OBJ_FLAG_HIDDEN);
            progress_bar.val = 0;
            progress_bar.step = 0; // back to default fill rate for the next use
            frac = 0;
            // LOGI("Progress bar end");
        }
        break;
    }

    if (state == 1) {
        // Fill rate is per-use: the caller may slow it (progress_bar.step) to
        // track a longer operation. Units are tenths of a percent per ~100ms
        // tick (so sub-percent rates are possible); 0 = the normal rate (40).
        int step = progress_bar.step ? progress_bar.step : 40;
        frac += step;
        if (progress_bar.val < 100)
            progress_bar.val += frac / 10;
        frac %= 10;
        if (progress_bar.val > 100)
            progress_bar.val = 100;
        lv_bar_set_value(progress_bar.bar, progress_bar.val, LV_ANIM_OFF);
        lv_timer_handler();
    }
}
