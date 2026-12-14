#include "ui/ui_statusbar.h"

#include <stdio.h>

#include "../conf/ui.h"

#include "core/battery.h"
#include "core/common.hh"
#include "core/osd.h"
#include "core/scan_core.h"
#include "driver/beep.h"
#include "lang/language.h"
#include "ui/page_common.h"
#include "ui/page_playback.h"
#include "ui/page_storage.h"
#include "ui/page_wifi.h"
#include "ui/ui_porting.h"
#include "ui/ui_style.h"
#include "ui/ui_theme.h"
#include "util/sdcard.h"

///////////////////////////////////////////////////////////////////////////////
// local
enum STATUS_GOGGLE {
    STS_GOGGLE_SDCARD,
    STS_GOGGLE_SOURCE,
    STS_GOGGLE_ELRS,
    STS_GOGGLE_WIFI,
    STS_GOGGLE_BATT,
    STS_GOGGLE_TOTAL
};

enum STATUS_BOXLITE {
    STS_BOXLITE_SDCARD,
    STS_BOXLITE_SOURCE,
    STS_BOXLITE_BATT,
    STS_BOXLITE_TOTAL
};

#define STS_SDCARD (g_setting.has_all_features ? STS_GOGGLE_SDCARD : STS_BOXLITE_SDCARD)
#define STS_SOURCE (g_setting.has_all_features ? STS_GOGGLE_SOURCE : STS_BOXLITE_SOURCE)
#define STS_ELRS   (STS_GOGGLE_ELRS)
#define STS_WIFI   (STS_GOGGLE_WIFI)
#define STS_BATT   (g_setting.has_all_features ? STS_GOGGLE_BATT : STS_BOXLITE_BATT)
#define STS_TOTAL  (g_setting.has_all_features ? STS_GOGGLE_TOTAL : STS_BOXLITE_TOTAL)

static lv_obj_t *label[STS_GOGGLE_TOTAL];
static lv_obj_t *img_sdc;
static lv_obj_t *img_battery; // a label showing a battery symbol

// The battery icon: a symbol glyph, red when the battery is low.
static void battery_icon_set(bool low) {
    lv_label_set_text(img_battery, low ? LV_SYMBOL_BATTERY_1 : LV_SYMBOL_BATTERY_FULL);
    lv_obj_set_style_text_color(img_battery, low ? THEME_NEGATIVE : THEME_WHITE, 0);
}
static bool source_detecting = false;

// Formats the "RF: ..." source text for the current source/channel. Shared by
// statusbar_init, statubar_update, and statusbar_source_detecting(false).
static void statusbar_format_source(char *buf, size_t len) {
    if (g_source_info.source == SOURCE_HDZERO) {
#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
        if (g_setting.source.auto_protocol_detect) {
            snprintf(buf, len, "%s: %s", _lang("RF"),
                     channel2str_tagged(PROTOCOL_HDZ,
                                        g_setting.scan.channel & 0x7F));
        } else
#endif
        {
            snprintf(buf, len, "%s: HDZero %s", _lang("RF"),
                     channel2str(1, g_setting.source.hdzero_band,
                                 g_setting.scan.channel & 0x7F));
        }
    } else if (g_source_info.source == SOURCE_HDMI_IN) {
        snprintf(buf, len, "HDMI %s", _lang("In"));
    } else if (g_source_info.source == SOURCE_AV_IN) {
        snprintf(buf, len, "AV %s", _lang("In"));
    } else if (g_source_info.source == SOURCE_AV_MODULE) {
#if defined(HDZGOGGLE)
        snprintf(buf, len, "%s: %s", _lang("RF"), _lang("Analog"));
#else // BoxPro + G2: built-in analog, with channel and auto-detect tagging
        if (g_setting.source.auto_protocol_detect) {
            snprintf(buf, len, "%s: %s", _lang("RF"),
                     channel2str_tagged(PROTOCOL_ANALOG,
                                        g_setting.source.analog_channel));
        } else {
            snprintf(buf, len, "%s: %s %s", _lang("RF"), _lang("Analog"),
                     channel2str(0, 0, g_setting.source.analog_channel));
        }
#endif
    } else {
        snprintf(buf, len, " ");
    }
}

// Swap the status bar's RF source tag for "RF: Detecting..." while the
// blocking Auto Detect source entry probes (5-10s); restore it afterwards.
void statusbar_source_detecting(bool on) {
    char buf[128];

    source_detecting = on;
    if (on)
        snprintf(buf, sizeof(buf), "%s: %s...", _lang("RF"), _lang("Detecting"));
    else
        statusbar_format_source(buf, sizeof(buf));
    lv_label_set_text(label[STS_SOURCE], buf);
}

LV_IMG_DECLARE(img_sdcard);
LV_IMG_DECLARE(img_noSdcard);

// A thin vertical divider between status items.
static void statusbar_divider(lv_obj_t *parent) {
    lv_obj_t *d = lv_obj_create(parent);
    lv_obj_remove_style_all(d);
    lv_obj_set_size(d, 1, THEME_STATUS_H / 2 - 6);
    lv_obj_set_style_bg_color(d, THEME_WHITE, 0);
    lv_obj_set_style_bg_opa(d, (lv_opa_t)41, 0);
}

int statusbar_init(void) {
    char buf[128];

    // A pill centered at the top of the screen, sized to its contents:
    // source | ELRS  Wi-Fi  SD | battery
    lv_obj_t *cont = lv_obj_create(lv_scr_act());
    lv_obj_set_size(cont, LV_SIZE_CONTENT, THEME_STATUS_H);
    lv_obj_align(cont, LV_ALIGN_TOP_MID, 0, THEME_STATUS_Y);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(cont, THEME_STATUS_PAD_X, 0);
    lv_obj_set_style_pad_ver(cont, 0, 0);
    lv_obj_set_style_pad_column(cont, THEME_STATUS_GAP, 0);
    lv_obj_set_style_radius(cont, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(cont, THEME_PANEL, 0);
    lv_obj_set_style_bg_opa(cont, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(cont, 1, 0);
    lv_obj_set_style_border_color(cont, THEME_WHITE, 0);
    lv_obj_set_style_border_opa(cont, THEME_BORDER_OPA, 0);

    // The SD card icon is kept for statubar_update but not shown.
    img_sdc = lv_img_create(cont);
    lv_img_set_src(img_sdc, &img_sdcard);
    lv_obj_add_flag(img_sdc, LV_OBJ_FLAG_HIDDEN);

    for (int i = 0; i < STS_TOTAL; ++i) {
        label[i] = lv_label_create(cont);
        lv_obj_set_style_text_color(label[i], THEME_WHITE, 0);
        lv_obj_set_style_text_font(label[i], THEME_FONT_STATUS, 0);
        lv_label_set_long_mode(label[i], LV_LABEL_LONG_CLIP);
    }

    // Order inside the pill: source | ELRS  Wi-Fi  SD | battery. Each
    // move_foreground puts the item last, so this builds the order left to right.
    lv_obj_move_foreground(label[STS_SOURCE]);
    statusbar_divider(cont);
    if (g_setting.has_all_features) {
        lv_obj_move_foreground(label[STS_ELRS]);
        lv_obj_move_foreground(label[STS_WIFI]);
    }
    lv_obj_move_foreground(label[STS_SDCARD]);
    statusbar_divider(cont);

    // Battery: icon then voltage, kept together so the warning blink reads as one.
    lv_obj_t *batt = lv_obj_create(cont);
    lv_obj_remove_style_all(batt);
    lv_obj_set_size(batt, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(batt, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(batt, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(batt, 8, 0);
    img_battery = lv_label_create(batt);
    lv_obj_set_style_text_font(img_battery, THEME_STATUS_H > 40 ? &lv_font_montserrat_22 : &lv_font_montserrat_16, 0);
    battery_icon_set(false);
    lv_obj_set_parent(label[STS_BATT], batt);

    snprintf(buf, sizeof(buf), "%s", _lang("Detecting"));

    lv_label_set_text(label[STS_SDCARD], buf);
    lv_label_set_recolor(label[STS_SDCARD], true);

    statusbar_format_source(buf, sizeof(buf));
    lv_label_set_text(label[STS_SOURCE], buf);

    if (g_setting.has_all_features) {
        snprintf(buf, sizeof(buf), "ELRS: %s", _lang("Off"));
        lv_label_set_text(label[STS_ELRS], buf);

        snprintf(buf, sizeof(buf), "WiFi: %s", _lang("Off"));
        lv_label_set_text(label[STS_WIFI], buf);
    }

    lv_label_set_text(label[STS_BATT], "       ");
    return 0;
}

void statubar_update(void) {
    char buf[128];
    memset(buf, 0, sizeof(buf));

    // display battery voltage
    battery_get_voltage_str(buf);
    lv_label_set_text(label[STS_BATT], buf);

    {
#define BEEP_INTERVAL 20
#define BEEP_INTERVAL_RAPID 10
#define GRADUAL_SLOW_BEEP_MS 20000
#define GRADUAL_SLOW_CONFIRM_MS 3000
#define GRADUAL_RAPID_BEEP_MS 1000
#define GRADUAL_BLINK_MS 400
        static uint8_t beep_gap = 0;

        const bool low = battery_is_low();
        battery_icon_set(low);
        // default both the icon and the voltage text to visible; the gradual
        // rapid/critical stages hide them on alternate phases to blink them
        lv_obj_clear_flag(img_battery, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(label[STS_BATT], LV_OBJ_FLAG_HIDDEN);

        switch (g_setting.power.warning_type) {
        case SETTING_POWER_WARNING_TYPE_BEEP:
            if (low) {
                if (beep_gap++ == BEEP_INTERVAL) {
                    beep();
                    beep_gap = 0;
                }
                lv_obj_set_style_text_color(label[STS_BATT], lv_color_hex(TEXT_COLOR_DEFAULT), 0);
            }
            break;

        case SETTING_POWER_WARNING_TYPE_VISUAL:
            if (low)
                lv_obj_set_style_text_color(label[STS_BATT], THEME_NEGATIVE, 0);
            else
                lv_obj_set_style_text_color(label[STS_BATT], lv_color_hex(TEXT_COLOR_DEFAULT), 0);
            break;

        case SETTING_POWER_WARNING_TYPE_BOTH:
            if (low) {
                if (beep_gap++ == BEEP_INTERVAL) {
                    beep();
                    beep_gap = 0;
                }
                lv_obj_set_style_text_color(label[STS_BATT], THEME_NEGATIVE, 0);
            } else
                lv_obj_set_style_text_color(label[STS_BATT], lv_color_hex(TEXT_COLOR_DEFAULT), 0);
            break;
        case SETTING_POWER_WARNING_TYPE_GRADUAL: {
            const battery_warn_level_t lvl = battery_warn_level();
            const bool blink_off = (lv_tick_get() / GRADUAL_BLINK_MS) % 2;

            // icon: low-battery from the slow stage onward, normal otherwise
            battery_icon_set(lvl >= BATTERY_WARN_SLOW);

            // blink the icon at the rapid and critical stages (it was made
            // visible before the switch; hide it on alternate phases)
            if (lvl >= BATTERY_WARN_RAPID && blink_off)
                lv_obj_add_flag(img_battery, LV_OBJ_FLAG_HIDDEN);

            // text color: amber (subtle) -> orange (slow) -> red (rapid) ->
            // dark red (critical, below the warning voltage)
            if (lvl == BATTERY_WARN_SUBTLE)
                lv_obj_set_style_text_color(label[STS_BATT], lv_color_make(255, 191, 0), 0); // amber
            else if (lvl == BATTERY_WARN_SLOW)
                lv_obj_set_style_text_color(label[STS_BATT], lv_color_make(255, 128, 0), 0); // orange
            else if (lvl == BATTERY_WARN_RAPID)
                lv_obj_set_style_text_color(label[STS_BATT], THEME_NEGATIVE, 0); // red
            else if (lvl == BATTERY_WARN_CRITICAL)
                lv_obj_set_style_text_color(label[STS_BATT], lv_color_make(220, 0, 0), 0); // dark red
            else
                lv_obj_set_style_text_color(label[STS_BATT], lv_color_hex(TEXT_COLOR_DEFAULT), 0);

            // critical also blinks the voltage text, in sync with the icon
            if (lvl == BATTERY_WARN_CRITICAL && blink_off)
                lv_obj_add_flag(label[STS_BATT], LV_OBJ_FLAG_HIDDEN);

            // beep cadence per stage:
            //   slow     - one short beep every 20 s
            //   rapid    - one beep every 1 s
            //   critical - fast tick cadence (below the warning voltage)
            // The voltage is sampled ~2 Hz unsmoothed, so it jitters across the
            // subtle/slow boundary; require the level to hold at slow+ for
            // GRADUAL_SLOW_CONFIRM_MS before the slow beep so brief dips don't
            // beep while effectively in the subtle stage. Wall-clock timing
            // (lv_tick_get) keeps the slow/rapid cadences independent of loop rate.
            static uint32_t warn_since = 0;     // tick the level first reached slow+
            static uint32_t last_slow_beep = 0;
            static uint32_t last_rapid_beep = 0;
            uint32_t now = lv_tick_get();
            if (lvl >= BATTERY_WARN_SLOW) {
                if (warn_since == 0)
                    warn_since = now;
            } else {
                warn_since = 0;
            }

            if (lvl == BATTERY_WARN_SLOW) {
                if (warn_since && (now - warn_since) >= GRADUAL_SLOW_CONFIRM_MS &&
                    (now - last_slow_beep) >= GRADUAL_SLOW_BEEP_MS) {
                    beep();
                    last_slow_beep = now;
                }
            } else if (lvl == BATTERY_WARN_RAPID) {
                if (now - last_rapid_beep >= GRADUAL_RAPID_BEEP_MS) {
                    beep();
                    last_rapid_beep = now;
                }
            } else if (lvl == BATTERY_WARN_CRITICAL) {
                if (beep_gap++ >= BEEP_INTERVAL_RAPID) {
                    beep();
                    beep_gap = 0;
                }
            }
            break;
        }
        default:
            break;
        }
    }

    static int hdzero_channel_last = 0;
    static int analog_channel_last = 0;
    static source_t source_last = SOURCE_HDZERO;
    static setting_sources_hdzero_band_t hdzero_band_last = SETTING_SOURCES_HDZERO_BAND_RACEBAND;
    static bool auto_protocol_detect_last = false;
    uint8_t channel_changed = (hdzero_channel_last != g_setting.scan.channel) || (analog_channel_last != g_setting.source.analog_channel);
    if (!source_detecting &&
        (channel_changed || (source_last != g_source_info.source) ||
         (hdzero_band_last != g_setting.source.hdzero_band) ||
         (auto_protocol_detect_last != g_setting.source.auto_protocol_detect))) {
        memset(buf, 0, sizeof(buf));
        statusbar_format_source(buf, sizeof(buf));
        lv_label_set_text(label[STS_SOURCE], buf);
    }

    hdzero_channel_last = g_setting.scan.channel;
    analog_channel_last = g_setting.source.analog_channel;
    source_last = g_source_info.source;
    hdzero_band_last = g_setting.source.hdzero_band;
    auto_protocol_detect_last = g_setting.source.auto_protocol_detect;

    if (page_storage_is_sd_repair_active()) {
        lv_img_set_src(img_sdc, &img_sdcard);
        lv_label_set_text(label[STS_SDCARD], _lang("Integrity check"));
    } else if (-1 == g_bootup_sdcard_state) {
        if (g_sdcard_enable) {
            int cnt = get_videofile_cnt();
            float gb = sdcard_free_size() / 1024.0;
            lv_img_set_src(img_sdc, &img_sdcard);
            if (cnt != 0) {
                if (sdcard_is_full())
                    snprintf(buf, sizeof(buf), "%d %s, %s %s", cnt, _lang("clip(s)"), _lang("SD Card"), _lang("full"));
                else
                    snprintf(buf, sizeof(buf), "%d %s, %.2fGB %s", cnt, _lang("clip(s)"), gb, _lang("available"));
            } else {
                if (sdcard_is_full())
                    snprintf(buf, sizeof(buf), "#FF375F %s %s#", _lang("SD Card"), _lang("full"));
                else
                    snprintf(buf, sizeof(buf), "%.2fGB %s", gb, _lang("available"));
            }
        } else {
            lv_img_set_src(img_sdc, &img_noSdcard);

            if (sdcard_inserted()) {
                strcpy(buf, _lang("Unsupported"));
            } else {
                strcpy(buf, _lang("No SD Card"));
            }
        }

        lv_label_set_text(label[STS_SDCARD], buf);
    }

    if (g_setting.has_all_features) {
        if (g_setting.elrs.enable) {
            snprintf(buf, sizeof(buf), "ELRS: %s ", _lang("On"));
            lv_label_set_text(label[STS_ELRS], buf);
        } else {
            snprintf(buf, sizeof(buf), "ELRS: %s ", _lang("Off"));
            lv_label_set_text(label[STS_ELRS], buf);
        }

        page_wifi_get_statusbar_text(buf, sizeof(buf));
        lv_label_set_text(label[STS_WIFI], buf);
    }
}
