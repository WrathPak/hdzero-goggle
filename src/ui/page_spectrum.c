/* Spectrum: sweeps 5300-5950 MHz with the analog receiver and draws how busy
 * each frequency is, so you can pick a clear channel at a meetup or race.
 * The analog receiver's signal-strength output responds to any transmitter's
 * carrier - HDZero, analog, Walksnail or DJI - so this shows them all. */
#include "page_spectrum.h"

#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../conf/ui.h"

#include "core/common.hh"
#include "core/scan_core.h"
#include "core/settings.h"
#include "core/spectrum_web.h"
#include "driver/rtc6715.h"
#include "lang/language.h"
#include "ui/page_common.h"
#include "ui/spectrum_calc.h"
#include "ui/ui_style.h"

enum {
    ROW_PEAK = 0,
    ROW_BACK,
    ROW_GRAPH,

    ROW_COUNT
};

#define SWEEP_PERIOD_MS 50 // one frequency per tick; >= the receiver's 50 ms PLL lock
#define PEAK_DECAY      2  // percent per sweep

static lv_coord_t col_dsc[] = {UI_ANALOG_RSSI_COLS};
static lv_coord_t row_dsc[] = {UI_ANALOG_RSSI_ROWS};

static btn_group_t btn_peak;
static lv_obj_t *graph;
static lv_obj_t *bars[SPECTRUM_POINTS];
static lv_obj_t *peaks[SPECTRUM_POINTS];
static lv_obj_t *summary;
static lv_timer_t *sweep_timer;

static uint8_t level[SPECTRUM_POINTS]; // smoothed 0..100
static uint8_t peak[SPECTRUM_POINTS];
static int point = -1; // the point the receiver is tuned to, -1 before the first
static int sweeps;
static bool peak_hold = true;

static lv_coord_t graph_w, graph_h, bar_w;

// HDZero channels marked under the graph (Race band and Low band).
static const struct {
    const char *name;
    uint16_t mhz;
} marks[] = {
    {"L1", 5362}, {"L2", 5399}, {"L3", 5436}, {"L4", 5473},
    {"L5", 5510}, {"L6", 5547}, {"L7", 5584}, {"L8", 5621},
    {"R1", 5658}, {"R2", 5695}, {"R3", 5732}, {"R4", 5769},
    {"R5", 5806}, {"R6", 5843}, {"R7", 5880}, {"R8", 5917},
};
#define MARK_COUNT ((int)(sizeof(marks) / sizeof(marks[0])))

static lv_color_t level_color(uint8_t v) {
    if (v >= 50)
        return lv_color_hex(0xFF453A); // busy
    if (v >= 20)
        return lv_color_hex(0xFF9F0A); // something there
    return lv_color_hex(0x30D158);     // clear
}

static lv_coord_t x_for_mhz(uint16_t mhz) {
    return (lv_coord_t)((int32_t)(mhz - SPECTRUM_MIN_MHZ) * (graph_w - bar_w) /
                        (SPECTRUM_MAX_MHZ - SPECTRUM_MIN_MHZ));
}

static void draw_point(int i) {
    lv_coord_t const h = (lv_coord_t)(level[i] * (graph_h - 4) / 100) + 2;
    lv_obj_set_height(bars[i], h);
    lv_obj_set_y(bars[i], graph_h - h);
    lv_obj_set_style_bg_color(bars[i], level_color(level[i]), 0);

    if (peak_hold && peak[i] > level[i]) {
        lv_obj_clear_flag(peaks[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_y(peaks[i], graph_h - 2 - (lv_coord_t)(peak[i] * (graph_h - 4) / 100));
    } else {
        lv_obj_add_flag(peaks[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static void update_summary(void) {
    static char buf[400];
    if (sweeps == 0) {
        snprintf(buf, sizeof(buf), "%s...", _lang("Scanning"));
        lv_label_set_text(summary, buf);
        return;
    }

    // HDZero race channels ranked by how busy they are (+-15 MHz: a wide
    // HDZero signal is about 30 MHz across).
    int order[8];
    uint8_t lv[8];
    for (int i = 0; i < 8; i++) {
        order[i] = i;
        lv[i] = spectrum_channel_level(peak_hold ? peak : level, marks[8 + i].mhz, 15);
    }
    for (int i = 1; i < 8; i++) // insertion sort, clearest first
        for (int j = i; j > 0 && lv[order[j]] < lv[order[j - 1]]; j--) {
            int t = order[j];
            order[j] = order[j - 1];
            order[j - 1] = t;
        }

    char clear[64] = "", busy[96] = "";
    for (int k = 0, n = 0; k < 8 && n < 3; k++) {
        int const c = order[k];
        if (lv[c] >= 20)
            break;
        snprintf(clear + strlen(clear), sizeof(clear) - strlen(clear), "%s%s", n ? ", " : "", marks[8 + c].name);
        n++;
    }
    for (int k = 7, n = 0; k >= 0; k--) {
        int const c = order[k];
        if (lv[c] < 20)
            break;
        snprintf(busy + strlen(busy), sizeof(busy) - strlen(busy), "%s%s %d%%", n++ ? ", " : "", marks[8 + c].name, lv[c]);
    }

    snprintf(buf, sizeof(buf),
             "Clearest race channels:  %s\nIn use:  %s\n"
             "Any video transmitter shows here, HDZero or analog. A full sweep takes about 3 s.",
             clear[0] ? clear : "none - every race channel has a signal",
             busy[0] ? busy : "nothing on the race band");
    lv_label_set_text(summary, buf);
}

#ifdef EMULATOR_BUILD
// No receiver in the emulator: a fake band with a few transmitters on it.
static int fake_rssi_mv(uint16_t mhz) {
    static const struct { uint16_t mhz; int mv; } tx[] = {{5658, 2060}, {5769, 1930}, {5760, 1820}, {5880, 1740}};
    int mv = 1590 + rand() % 40;
    for (unsigned i = 0; i < sizeof(tx) / sizeof(tx[0]); i++) {
        int const d = abs((int)mhz - (int)tx[i].mhz);
        if (d < 25)
            mv += (tx[i].mv - 1600) * (25 - d) / 25;
    }
    return mv;
}
#endif

static void sweep_cb(lv_timer_t *t) {
    (void)t;
    // Read the point tuned on the last tick (a full tick of settle time), then
    // move on: nothing here sleeps for the PLL.
    if (point >= 0) {
#ifdef EMULATOR_BUILD
        int const mv = fake_rssi_mv(spectrum_point_mhz(point));
#else
        int const mv = rtc6715_get_rssi();
#endif
        uint8_t const v = spectrum_strength(mv, g_setting.analog_rssi.calib_min, g_setting.analog_rssi.calib_max);
        level[point] = sweeps ? (uint8_t)((level[point] + v * 3) / 4) : v;
        if (level[point] > peak[point])
            peak[point] = level[point];
        draw_point(point);
    }

    point++;
    if (point >= SPECTRUM_POINTS) {
        point = 0;
        sweeps++;
        for (int i = 0; i < SPECTRUM_POINTS; i++)
            peak[i] = peak[i] > PEAK_DECAY ? peak[i] - PEAK_DECAY : 0;
        update_summary();
    }
    rtc6715_set_freq(spectrum_point_mhz(point));
}

static void create_graph(lv_obj_t *cont) {
    lv_obj_t *box = lv_obj_create(cont);
    lv_obj_remove_style_all(box);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_grid_cell(box, LV_GRID_ALIGN_STRETCH, 1, 5, LV_GRID_ALIGN_STRETCH, ROW_GRAPH, 5);
    lv_obj_update_layout(cont);

    lv_coord_t const label_h = lv_font_get_line_height(UI_PAGE_LABEL_FONT) + 4;
    graph_w = lv_obj_get_width(box);
    graph_h = lv_obj_get_height(box) - label_h;
    bar_w = graph_w / SPECTRUM_POINTS;
    graph_w = bar_w * SPECTRUM_POINTS;

    graph = lv_obj_create(box);
    lv_obj_remove_style_all(graph);
    lv_obj_clear_flag(graph, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(graph, graph_w, graph_h);
    lv_obj_set_style_bg_color(graph, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(graph, LV_OPA_30, 0);
    lv_obj_set_style_radius(graph, 6, 0);
    lv_obj_set_style_clip_corner(graph, true, 0);

    for (int g = 1; g < 4; g++) { // 25/50/75% guide lines
        lv_obj_t *line = lv_obj_create(graph);
        lv_obj_remove_style_all(line);
        lv_obj_set_size(line, graph_w, 1);
        lv_obj_set_pos(line, 0, graph_h - g * graph_h / 4);
        lv_obj_set_style_bg_color(line, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_bg_opa(line, LV_OPA_10, 0);
    }

    for (int i = 0; i < SPECTRUM_POINTS; i++) {
        bars[i] = lv_obj_create(graph);
        lv_obj_remove_style_all(bars[i]);
        lv_obj_set_style_bg_opa(bars[i], LV_OPA_COVER, 0);
        lv_obj_set_style_radius(bars[i], 2, 0);
        lv_obj_set_pos(bars[i], i * bar_w + 1, graph_h - 2);
        lv_obj_set_size(bars[i], bar_w - 2, 2);
        lv_obj_set_style_bg_color(bars[i], level_color(0), 0);

        peaks[i] = lv_obj_create(graph);
        lv_obj_remove_style_all(peaks[i]);
        lv_obj_set_style_bg_opa(peaks[i], LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(peaks[i], lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_pos(peaks[i], i * bar_w + 1, 0);
        lv_obj_set_size(peaks[i], bar_w - 2, 2);
        lv_obj_add_flag(peaks[i], LV_OBJ_FLAG_HIDDEN);
    }

    // Channel labels: Race band above Low band's row would collide, so both sit
    // on one line - they never overlap in frequency.
    for (int m = 0; m < MARK_COUNT; m++) {
        lv_coord_t const x = x_for_mhz(marks[m].mhz) + bar_w / 2;
        lv_obj_t *tick = lv_obj_create(graph);
        lv_obj_remove_style_all(tick);
        lv_obj_set_size(tick, 1, graph_h);
        lv_obj_set_pos(tick, x, 0);
        lv_obj_set_style_bg_color(tick, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_bg_opa(tick, LV_OPA_20, 0);

        lv_obj_t *l = lv_label_create(box);
        lv_label_set_text(l, marks[m].name);
        lv_obj_set_style_text_font(l, UI_PAGE_LABEL_FONT, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(m < 8 ? 0x98989D : TEXT_COLOR_DEFAULT), 0);
        lv_obj_update_layout(l);
        lv_obj_set_pos(l, x - lv_obj_get_width(l) / 2, graph_h + 4);
    }
}

static lv_obj_t *page_spectrum_create(lv_obj_t *parent, panel_arr_t *arr) {
    char buf[128];
    lv_obj_t *page = lv_menu_page_create(parent, NULL);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(page, UI_PAGE_VIEW_SIZE);
    lv_obj_add_style(page, &style_subpage, LV_PART_MAIN);

    lv_obj_t *section = lv_menu_section_create(page);
    lv_obj_add_style(section, &style_submenu, LV_PART_MAIN);
    lv_obj_set_size(section, UI_PAGE_VIEW_SIZE);

    snprintf(buf, sizeof(buf), "%s:", _lang("Spectrum"));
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

    create_btn_group_item(&btn_peak, cont, 2, _lang("Peak Hold"), _lang("On"), _lang("Off"), "", "", ROW_PEAK);
    btn_group_set_sel(&btn_peak, 0);
    snprintf(buf, sizeof(buf), "< %s", _lang("Back"));
    create_label_item(cont, buf, 1, ROW_BACK, 1);

    create_graph(cont);
    for (int r = ROW_GRAPH; r < ROW_GRAPH + 7 && r < MAX_PANELS; r++)
        lv_obj_clear_flag(arr->panel[r], FLAG_SELECTABLE);

    summary = lv_label_create(cont);
    lv_obj_set_style_text_font(summary, UI_PAGE_LABEL_FONT, 0);
    lv_obj_set_style_text_color(summary, lv_color_hex(TEXT_COLOR_DEFAULT), 0);
    lv_obj_set_style_pad_top(summary, UI_PAGE_TEXT_PAD, 0);
    lv_label_set_long_mode(summary, LV_LABEL_LONG_WRAP);
    lv_obj_set_grid_cell(summary, LV_GRID_ALIGN_STRETCH, 1, 5, LV_GRID_ALIGN_START, ROW_GRAPH + 5, 2);
    lv_label_set_text(summary, "");

    return page;
}

static void page_spectrum_enter(void) {
    memset(level, 0, sizeof(level));
    memset(peak, 0, sizeof(peak));
    for (int i = 0; i < SPECTRUM_POINTS; i++)
        draw_point(i);
    point = -1;
    sweeps = 0;
    update_summary();

    spectrum_web_goggle_page(true); // the phone's sweep stands aside
    rtc6715.init(1, 0);
    scan_core_notify_analog_powered_on();
    if (sweep_timer == NULL)
        sweep_timer = lv_timer_create(sweep_cb, SWEEP_PERIOD_MS, NULL);
}

static void page_spectrum_exit(void) {
    if (sweep_timer) {
        lv_timer_del(sweep_timer);
        sweep_timer = NULL;
    }
    // Leave the analog receiver off, as the Analog RSSI page does; switching
    // to an analog source powers and tunes it again.
    rtc6715.init(0, 0);
    scan_core_notify_analog_powered_off();
    spectrum_web_goggle_page(false);
}

static void page_spectrum_on_click(uint8_t key, int sel) {
    (void)key;
    if (sel == ROW_PEAK) {
        btn_group_toggle_sel(&btn_peak);
        peak_hold = btn_group_get_sel(&btn_peak) == 0;
        for (int i = 0; i < SPECTRUM_POINTS; i++) {
            peak[i] = level[i];
            draw_point(i);
        }
        update_summary();
    }
}

page_pack_t pp_spectrum = {
    .p_arr = {
        .cur = 0,
        .max = ROW_BACK + 1,
    },
    .name = "Spectrum",
    .create = page_spectrum_create,
    .enter = page_spectrum_enter,
    .exit = page_spectrum_exit,
    .on_created = NULL,
    .on_update = NULL,
    .on_roller = NULL,
    .on_click = page_spectrum_on_click,
    .on_right_button = NULL,
};

#endif
