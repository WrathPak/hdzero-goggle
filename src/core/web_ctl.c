#include "core/web_ctl.h"

#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include <log/log.h>
#include <minIni.h>

#include "core/app_state.h"
#include "core/common.hh"
#include "core/dvr.h"
#include "ui/page_wifi.h"
#include "core/dvr_extras.h"
#include "core/elrs.h"
#include "core/battery.h"
#include "driver/nct75.h"
#include "core/battery_eta.h"
#include "core/flight_log.h"
#include "core/gh_update.h"
#include "core/image_presets.h"
#include "core/quad_profile.h"
#include "core/recent_channels.h"
#include "core/osd.h"
#include "ui/ui_osd_element_pos.h"
#include "core/scan_core.h"
#include "core/settings.h"
#include "driver/dm6302.h"
#include "driver/fans.h"
#include "driver/rtc.h"
#include "ui/page_fans.h"
#include "ui/page_scannow.h"
#include "ui/ui_image_setting.h"

volatile uint32_t g_web_settings_gen = 0;

#define POWER_VOLTAGE_MIN 2800
#define POWER_VOLTAGE_MAX 4200

static bool parse_int(const char *s, int lo, int hi, int *out) {
    char *end;
    if (!s || !*s)
        return false;
    long const v = strtol(s, &end, 10);
    if (*end || v < lo || v > hi)
        return false;
    *out = (int)v;
    return true;
}

static bool parse_bool(const char *s, bool *out) {
    int v;
    if (!parse_int(s, 0, 1, &v))
        return false;
    *out = v;
    return true;
}

static setting_image_source_t image_kind(void) {
    return g_source_info.source == SOURCE_HDZERO ? SETTING_IMAGE_SOURCE_HDZERO : SETTING_IMAGE_SOURCE_ANALOG;
}

static bool logo_exists(const char *name) {
    char names[DVR_LOGO_LIST_MAX][DVR_LOGO_NAME_MAX];
    int const n = dvr_logo_list(names, DVR_LOGO_LIST_MAX);
    for (int i = 0; i < n; i++)
        if (!strcmp(names[i], name))
            return true;
    return false;
}

// Settings that only need storing (and maybe a refresh); lvgl_mutex held.
static int apply_locked(const char *key, const char *value, const char **msg) {
    int v;
    bool b;
    *msg = "bad value";

    if (!strcmp(key, "record.format")) {
        if (strcmp(value, "mp4") && strcmp(value, "ts"))
            return -1;
        g_setting.record.format_ts = !strcmp(value, "ts");
        settings_put_bool("record", "format_ts", g_setting.record.format_ts);
    } else if (!strcmp(key, "record.audio")) {
        if (!parse_bool(value, &b))
            return -1;
        g_setting.record.audio = b;
        settings_put_bool("record", "audio", b);
    } else if (!strcmp(key, "record.osd")) {
        if (!parse_bool(value, &b))
            return -1;
        g_setting.record.osd = b;
        settings_put_bool("record", "osd", b);
    } else if (!strcmp(key, "record.rolling")) {
        if (!parse_bool(value, &b))
            return -1;
        g_setting.record.rolling = b;
        settings_put_bool("record", "rolling", b);
    } else if (!strcmp(key, "record.naming")) {
        if (!parse_int(value, SETTING_NAMING_CONTIGUOUS, SETTING_NAMING_ELRS, &v))
            return -1;
        g_setting.record.naming = (setting_record_naming_t)v;
        ini_putl("record", "naming", v, SETTING_INI);
    } else if (!strcmp(key, "wifi.off_flying")) {
        if (!parse_bool(value, &b))
            return -1;
        g_setting.wifi.off_flying = b;
        settings_put_bool("wifi", "off_flying", b);
    } else if (!strcmp(key, "snapshot")) {
        if (!dvr_is_recording)
            return -1;
        dvr_still();
    } else if (!strcmp(key, "record.manual")) {
        if (!parse_bool(value, &b))
            return -1;
        g_setting.record.mode_manual = b;
        settings_put_bool("record", "mode_manual", b);
    } else if (!strcmp(key, "record.lost_stop")) {
        if (!parse_int(value, 0, LOST_STOP_MAX, &v))
            return -1;
        g_setting.record.lost_stop_seconds = (uint8_t)v;
        ini_putl("record", "lost_stop_seconds", v, SETTING_INI);
    } else if (!strcmp(key, "record.logo")) {
        if (value[0] && !logo_exists(value)) {
            *msg = "no such logo on the SD card";
            return -1;
        }
        snprintf(g_setting.record.logo, sizeof(g_setting.record.logo), "%s", value);
        ini_puts("record", "logo", g_setting.record.logo, SETTING_INI);
        dvr_logo_refresh();
    } else if (!strcmp(key, "record.logo_corner")) {
        if (!parse_int(value, 0, 3, &v))
            return -1;
        g_setting.record.logo_corner = (uint8_t)v;
        ini_putl("record", "logo_corner", v, SETTING_INI);
        dvr_logo_refresh();
    } else if (!strcmp(key, "record.logo_size")) {
        if (!parse_int(value, 0, 2, &v))
            return -1;
        g_setting.record.logo_size = (uint8_t)v;
        ini_putl("record", "logo_size", v, SETTING_INI);
        dvr_logo_refresh();
    } else if (!strcmp(key, "image.oled")) {
        if (!parse_int(value, 0, 12, &v))
            return -1;
        g_setting.image.oled = (uint8_t)v;
        ini_putl("image", "oled", v, SETTING_INI);
        image_settings_apply(image_kind());
    } else if (!strcmp(key, "image.brightness") || !strcmp(key, "image.saturation") ||
               !strcmp(key, "image.contrast")) {
        const char *field = key + 6;
        int const hi = !strcmp(field, "brightness") ? 78 : 47;
        if (!parse_int(value, 0, hi, &v))
            return -1;
        setting_image_source_t const kind = image_kind();
        setting_image_video_t *video = settings_image_video(kind);
        if (!strcmp(field, "brightness"))
            video->brightness = (uint8_t)v;
        else if (!strcmp(field, "saturation"))
            video->saturation = (uint8_t)v;
        else
            video->contrast = (uint8_t)v;
        char ini_key[32];
        snprintf(ini_key, sizeof(ini_key), "%s%s", kind == SETTING_IMAGE_SOURCE_HDZERO ? "hdzero_" : "analog_", field);
        ini_putl("image", ini_key, v, SETTING_INI);
        image_settings_apply(kind);
    } else if (!strcmp(key, "image.preset")) {
        // Normal, Sunny, Overcast, Dusk for the picture now showing
        if (!parse_int(value, 0, IMAGE_PRESET_COUNT - 1, &v))
            return -1;
        setting_image_source_t const kind = image_kind();
        setting_image_video_t *video = settings_image_video(kind);
        const setting_image_video_t *def =
            kind == SETTING_IMAGE_SOURCE_HDZERO ? &g_setting_defaults.image.hdzero : &g_setting_defaults.image.analog;
        image_preset_values(v, def->brightness, def->saturation, def->contrast,
                            &video->brightness, &video->saturation, &video->contrast);
        const char *const pre = kind == SETTING_IMAGE_SOURCE_HDZERO ? "hdzero_" : "analog_";
        char ini_key[32];
        snprintf(ini_key, sizeof(ini_key), "%sbrightness", pre);
        ini_putl("image", ini_key, video->brightness, SETTING_INI);
        snprintf(ini_key, sizeof(ini_key), "%ssaturation", pre);
        ini_putl("image", ini_key, video->saturation, SETTING_INI);
        snprintf(ini_key, sizeof(ini_key), "%scontrast", pre);
        ini_putl("image", ini_key, video->contrast, SETTING_INI);
        image_settings_apply(kind);
    } else if (!strcmp(key, "osd.el")) {
        // "<element>:<x>:<y>:<shown>" in the 1280x720 frame, for the OSD
        // mode in use now (4:3 and 16:9 keep separate positions)
        int id, x, y, show;
        char extra;
        if (sscanf(value, "%d:%d:%d:%d%c", &id, &x, &y, &show, &extra) != 4 || !osd_element_ini_name(id) ||
            x < 0 || x > 1280 || y < 0 || y > 720 || show < 0 || show > 1)
            return -1;
        setting_osd_goggle_element_t *e = &g_setting.osd.element[id];
        setting_osd_goggle_element_position_t *p =
            g_setting.osd.embedded_mode == EMBEDDED_16x9 ? &e->position.mode_16_9 : &e->position.mode_4_3;
        p->x = x;
        p->y = y;
        e->show = show;
        settings_put_osd_element(e, (char *)osd_element_ini_name(id));
        osd_update_element_positions();
    } else if (!strcmp(key, "image.auto_off")) {
        if (!parse_int(value, 0, 4, &v))
            return -1;
        g_setting.image.auto_off = (uint8_t)v;
        ini_putl("image", "auto_off", v, SETTING_INI);
    } else if (!strcmp(key, "fans.auto")) {
        if (!parse_bool(value, &b))
            return -1;
        g_setting.fans.auto_mode = b;
        settings_put_bool("fans", "auto", b);
        if (!b)
            fans_top_setspeed(g_setting.fans.top_speed);
    } else if (!strcmp(key, "fans.top")) {
        if (!parse_int(value, MIN_FAN_TOP, MAX_FAN_TOP, &v))
            return -1;
        // A manual speed turns automatic control off, as in the Fans menu.
        g_setting.fans.auto_mode = false;
        settings_put_bool("fans", "auto", false);
        g_setting.fans.top_speed = (uint8_t)v;
        ini_putl("fans", "top_speed", v, SETTING_INI);
        fans_top_setspeed((uint8_t)v);
#if defined(HDZGOGGLE) || defined(HDZGOGGLE2)
    } else if (!strcmp(key, "fans.side")) {
        if (!parse_int(value, MIN_FAN_SIDE, MAX_FAN_SIDE, &v))
            return -1;
        g_setting.fans.auto_mode = false;
        settings_put_bool("fans", "auto", false);
        g_setting.fans.left_speed = g_setting.fans.right_speed = (uint8_t)v;
        ini_putl("fans", "left_speed", v, SETTING_INI);
        ini_putl("fans", "right_speed", v, SETTING_INI);
        fans_left_setspeed((uint8_t)v);
        fans_right_setspeed((uint8_t)v);
#endif
    } else if (!strcmp(key, "power.voltage")) {
        if (!parse_int(value, POWER_VOLTAGE_MIN, POWER_VOLTAGE_MAX, &v))
            return -1;
        g_setting.power.voltage = v - v % 10;
        ini_putl("power", "voltage_mv", g_setting.power.voltage, SETTING_INI);
    } else if (!strcmp(key, "power.warning_type")) {
        if (!parse_int(value, 0, 3, &v))
            return -1;
        g_setting.power.warning_type = (setting_power_warning_type_t)v;
        ini_putl("power", "warning_type", v, SETTING_INI);
    } else if (!strcmp(key, "clock")) {
        struct rtc_date d;
        if (sscanf(value, "%d-%d-%d_%d:%d:%d", &d.year, &d.month, &d.day, &d.hour, &d.min, &d.sec) != 6 ||
            d.year < 2024 || d.year > 2099 || d.month < 1 || d.month > 12 || d.day < 1 ||
            d.day > rtc_days_per_month(d.year, d.month - 1) || d.hour < 0 || d.hour > 23 ||
            d.min < 0 || d.min > 59 || d.sec < 0 || d.sec > 59)
            return -1;
        g_setting.clock.year = d.year;
        g_setting.clock.month = d.month;
        g_setting.clock.day = d.day;
        g_setting.clock.hour = d.hour;
        g_setting.clock.min = d.min;
        g_setting.clock.sec = d.sec;
        ini_putl("clock", "year", d.year, SETTING_INI);
        ini_putl("clock", "month", d.month, SETTING_INI);
        ini_putl("clock", "day", d.day, SETTING_INI);
        ini_putl("clock", "hour", d.hour, SETTING_INI);
        ini_putl("clock", "min", d.min, SETTING_INI);
        ini_putl("clock", "sec", d.sec, SETTING_INI);
        rtc_set_clock(&d);
        struct timeval tv;
        rtc_rd2tv(&d, &tv);
        settimeofday(&tv, NULL);
    } else {
        *msg = "unknown setting";
        return -1;
    }
    *msg = "ok";
    return 0;
}

int web_ctl_apply(const char *key, const char *value, const char **msg) {
    int v;
    if (!strcmp(key, "freq")) {
        // MHz, as the radio's backpack sends it; same code path.
        if (!parse_int(value, 5000, 6100, &v)) {
            *msg = "bad frequency";
            return -1;
        }
        elrs_tune_freq((uint16_t)v);
        *msg = "ok";
        return 0;
    }
    if (!strcmp(key, "hdz")) {
        // "<band>.<channel>": band 0 race (R1-R8, E1, F1, F2, F4), 1 low (L1-L8)
        int band, ch;
        char extra;
        if (sscanf(value, "%d.%d%c", &band, &ch, &extra) != 2 || band < 0 || band > 1 || ch < 1 ||
            ch > (band ? 8 : BASE_CH_NUM)) {
            *msg = "bad channel";
            return -1;
        }
        elrs_tune_hdzero((uint8_t)band, (uint8_t)ch);
        *msg = "ok";
        return 0;
    }
#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
    if (!strcmp(key, "analog")) {
        if (!parse_int(value, 1, ANALOG_CHANNEL_NUM, &v)) {
            *msg = "bad channel";
            return -1;
        }
        elrs_tune_analog((uint8_t)v);
        *msg = "ok";
        return 0;
    }
#endif
    if (!strcmp(key, "quad.save")) {
        if (!quad_save(value, msg))
            return -1;
        *msg = "ok";
        return 0;
    }
    if (!strcmp(key, "quad.delete")) {
        if (!quad_delete(value)) {
            *msg = "no such quad";
            return -1;
        }
        *msg = "ok";
        return 0;
    }
    if (!strcmp(key, "quad.use")) {
        recent_channel_t ch;
        pthread_mutex_lock(&lvgl_mutex);
        bool const ok = quad_use(value, &ch, msg);
        pthread_mutex_unlock(&lvgl_mutex);
        if (!ok)
            return -1;
        recent_tune(&ch);
        *msg = "ok";
        return 0;
    }
    if (!strcmp(key, "rec")) {
        if (!strcmp(value, "stop")) {
            dvr_cmd(DVR_STOP);
        } else if (!strcmp(value, "start")) {
            if (g_app_state != APP_STATE_VIDEO) {
                *msg = "recording starts only while the goggles show video";
                return -1;
            }
            dvr_cmd(DVR_START);
        } else {
            *msg = "bad value";
            return -1;
        }
        *msg = "ok";
        return 0;
    }
    pthread_mutex_lock(&lvgl_mutex);
    int const r = apply_locked(key, value, msg);
    pthread_mutex_unlock(&lvgl_mutex);
    if (r == 0)
        g_web_settings_gen++;
    return r;
}

/* ------------------------------------------------------------ state file */

static void json_str(FILE *f, const char *s) {
    fputc('"', f);
    for (; *s; s++) {
        if (*s == '"' || *s == '\\')
            fputc('\\', f);
        if ((unsigned char)*s >= 0x20)
            fputc(*s, f);
    }
    fputc('"', f);
}

static void write_state(void) {
    char tmp[64], path[64];
    snprintf(tmp, sizeof(tmp), "%s/state.tmp", WEB_CTL_DIR);
    snprintf(path, sizeof(path), "%s/state.json", WEB_CTL_DIR);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return;

    char names[DVR_LOGO_LIST_MAX][DVR_LOGO_NAME_MAX];
    int const nlogos = dvr_logo_list(names, DVR_LOGO_LIST_MAX);
    flight_stats_t today;
    flight_log_today(&today);

    pthread_mutex_lock(&lvgl_mutex);
    const char *source = "other";
    int freq = 0;
    char chan[16] = "";
    if (g_source_info.source == SOURCE_HDZERO) {
        source = "hdzero";
        snprintf(chan, sizeof(chan), "%s", channel2str(1, g_setting.source.hdzero_band == SETTING_SOURCES_HDZERO_BAND_LOWBAND, (uint8_t)(g_setting.scan.channel & 0x7F)));
        for (size_t i = 0; i < scan_freq_table_len; i++)
            if (scan_freq_table[i].hdz_band == (int8_t)g_setting.source.hdzero_band &&
                scan_freq_table[i].hdz_channel == (int8_t)((g_setting.scan.channel & 0x7F) - 1))
                freq = scan_freq_table[i].freq_mhz;
    } else if (g_source_info.source == SOURCE_AV_MODULE) {
        source = "analog";
        snprintf(chan, sizeof(chan), "%s", channel2str(0, 0, g_setting.source.analog_channel));
        if (g_setting.source.analog_channel >= 1 && g_setting.source.analog_channel <= 48)
            freq = scan_analog_idx_to_mhz[g_setting.source.analog_channel - 1];
    }
    const setting_image_video_t *video = settings_image_video(image_kind());
    time_t const now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    char clock[24];
    strftime(clock, sizeof(clock), "%Y-%m-%d %H:%M:%S", &tm);

    fprintf(f, "{\"source\":\"%s\",\"channel\":", source);
    json_str(f, chan);
#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
    int const has_analog = 1;
#else
    int const has_analog = 0;
#endif
    fprintf(f, ",\"freq\":%d,\"video\":%d,\"recording\":%d,\"auto_detect\":%d,\"clock\":\"%s\"",
            freq, g_app_state == APP_STATE_VIDEO, (int)dvr_is_recording,
            (int)g_setting.source.auto_protocol_detect, clock);
    fprintf(f, ",\"hdz_band\":%d,\"hdz_ch\":%d,\"analog_ch\":%d,\"has_analog\":%d",
            (int)g_setting.source.hdzero_band, g_setting.scan.channel & 0x7F,
            (int)g_setting.source.analog_channel, has_analog);
    fprintf(f, ",\"record\":{\"format\":\"%s\",\"audio\":%d,\"osd\":%d,\"rolling\":%d,\"naming\":%d,\"manual\":%d,\"lost_stop\":%d,\"wifi_off\":%d,\"logo\":",
            g_setting.record.format_ts ? "ts" : "mp4", g_setting.record.audio, g_setting.record.osd, g_setting.record.rolling,
            (int)g_setting.record.naming, (int)g_setting.record.mode_manual, (int)g_setting.record.lost_stop_seconds,
            (int)g_setting.wifi.off_flying);
    json_str(f, g_setting.record.logo);
    fprintf(f, ",\"logo_corner\":%d,\"logo_size\":%d,\"logos\":[", g_setting.record.logo_corner, g_setting.record.logo_size);
    for (int i = 0; i < nlogos; i++) {
        if (i)
            fputc(',', f);
        json_str(f, names[i]);
    }
    fprintf(f, "]},\"image\":{\"kind\":\"%s\",\"oled\":%d,\"brightness\":%d,\"saturation\":%d,\"contrast\":%d,\"auto_off\":%d}",
            image_kind() == SETTING_IMAGE_SOURCE_HDZERO ? "hdzero" : "analog", g_setting.image.oled,
            video->brightness, video->saturation, video->contrast, g_setting.image.auto_off);
#if defined(HDZGOGGLE) || defined(HDZGOGGLE2)
    int const has_side = 1;
#else
    int const has_side = 0;
#endif
    fprintf(f, ",\"fans\":{\"auto\":%d,\"top\":%d,\"side\":%d,\"has_side\":%d,\"top_min\":%d,\"top_max\":%d}",
            g_setting.fans.auto_mode, g_setting.fans.top_speed, g_setting.fans.left_speed, has_side, MIN_FAN_TOP, MAX_FAN_TOP);
    fprintf(f, ",\"power\":{\"voltage\":%d,\"warning_type\":%d}", g_setting.power.voltage, g_setting.power.warning_type);
    // goggle battery (whole pack and per cell, mV), minutes to the warning
    // voltage (-1 unknown) and the top temperature sensor in tenths of a degree
    fprintf(f, ",\"vitals\":{\"mv\":%d,\"cells\":%d,\"cell_mv\":%d,\"eta\":%d,\"temp\":%d}",
            battery_get_millivolts(false), g_battery.type, battery_get_millivolts(true), battery_eta_get(),
            g_temperature.top);
    pthread_mutex_unlock(&lvgl_mutex);

    char update_tag[48] = "";
    gh_update_available(update_tag, sizeof(update_tag));
    // recent channels, newest first, as the phone's tune keys
    recent_list_t recent;
    recent_channels_get(&recent);
    fprintf(f, ",\"recent\":[");
    for (int i = 0; i < recent.count; i++) {
        char label[16];
        recent_label(&recent.item[i], label, sizeof(label));
        fprintf(f, "%s{\"l\":", i ? "," : "");
        json_str(f, label);
        if (recent.item[i].analog)
            fprintf(f, ",\"k\":\"analog\",\"v\":\"%d\"}", recent.item[i].ch);
        else
            fprintf(f, ",\"k\":\"hdz\",\"v\":\"%d.%d\"}", recent.item[i].band, recent.item[i].ch);
    }
    fprintf(f, "]");
    // OSD element positions for the mode in use, to place from the phone
    {
        int ids[OSD_GOGGLE_NUM];
        int const n = osd_element_menu_list(ids);
        bool const wide = g_setting.osd.embedded_mode == EMBEDDED_16x9;
        fprintf(f, ",\"osd\":{\"wide\":%d,\"el\":[", wide);
        for (int i = 0; i < n; i++) {
            const setting_osd_goggle_element_t *e = &g_setting.osd.element[ids[i]];
            const setting_osd_goggle_element_position_t *p = wide ? &e->position.mode_16_9 : &e->position.mode_4_3;
            fprintf(f, "%s[%d,%d,%d,%d]", i ? "," : "", ids[i], p->x, p->y, (int)e->show);
        }
        fprintf(f, "]}");
    }
    // quad profiles and the one flying now
    quad_profile_t quads[QUAD_MAX];
    int const nq = quad_list(quads);
    fprintf(f, ",\"quads\":[");
    for (int i = 0; i < nq; i++) {
        char label[16];
        recent_label(&quads[i].ch, label, sizeof(label));
        fprintf(f, "%s{\"n\":", i ? "," : "");
        json_str(f, quads[i].name);
        fprintf(f, ",\"ch\":");
        json_str(f, label);
        fprintf(f, "}");
    }
    char quad_now[QUAD_NAME_LEN];
    quad_active(quad_now, sizeof(quad_now));
    fprintf(f, "],\"quad\":");
    json_str(f, quad_now);
    fprintf(f, ",\"update\":");
    json_str(f, update_tag); // "" when up to date or not known
    fprintf(f, ",\"today\":{\"flights\":%d,\"seconds\":%ld,\"longest\":%ld}}\n", today.flights, today.seconds, today.longest);
    fclose(f);
    rename(tmp, path);
}

/* ---------------------------------------------------------------- thread */

// Requests are files "req.<id>" holding "key=value"; the answer goes to
// "res.<id>". <id> is digits only (the CGI's pid and time).
static void handle_requests(void) {
    DIR *d = opendir(WEB_CTL_DIR);
    if (!d)
        return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strncmp(e->d_name, "req.", 4) || strspn(e->d_name + 4, "0123456789") != strlen(e->d_name + 4) ||
            !e->d_name[4])
            continue;
        char req[96], res[96], tmp[96], line[160];
        snprintf(req, sizeof(req), "%s/%s", WEB_CTL_DIR, e->d_name);
        snprintf(res, sizeof(res), "%s/res.%s", WEB_CTL_DIR, e->d_name + 4);
        snprintf(tmp, sizeof(tmp), "%s/res.tmp", WEB_CTL_DIR);
        line[0] = '\0';
        FILE *f = fopen(req, "r");
        if (f) {
            if (!fgets(line, sizeof(line), f))
                line[0] = '\0';
            fclose(f);
        }
        unlink(req);
        line[strcspn(line, "\r\n")] = '\0';

        const char *msg = "bad request";
        int r = -1;
        char *eq = strchr(line, '=');
        if (eq) {
            *eq = '\0';
            r = web_ctl_apply(line, eq + 1, &msg);
            LOGI("web: %s=%s -> %s", line, eq + 1, msg);
        }
        f = fopen(tmp, "w");
        if (f) {
            fprintf(f, "%s\n", r == 0 ? "ok" : msg);
            fclose(f);
            rename(tmp, res);
        }
        write_state();
    }
    closedir(d);
}

// The CGI touches "want" whenever the phone page asks for the state; the
// snapshot is only kept fresh while someone is looking.
static bool phone_watching(void) {
    char path[64];
    struct stat st;
    snprintf(path, sizeof(path), "%s/want", WEB_CTL_DIR);
    return stat(path, &st) == 0 && time(NULL) - st.st_mtime < 10;
}

static void *web_ctl_thread(void *arg) {
    (void)arg;
    // 50 ms ticks: a tap on the phone is picked up almost at once.
    int ticks = 0;
    for (;;) {
        if (ticks % 5 == 0) {
            flight_log_tick();
            page_wifi_flying_tick();
            battery_eta_tick();
            gh_update_auto_tick();
            recent_channels_tick();
        }
        if (g_setting.record.web) {
            handle_requests();
            if (ticks == 0 && phone_watching()) // state once a second
                write_state();
        }
        ticks = (ticks + 1) % 20;
        usleep(50 * 1000);
    }
    return NULL;
}

void web_ctl_start(void) {
    mkdir(WEB_CTL_DIR, 0777);
    chmod(WEB_CTL_DIR, 01777); // the web server may run as another user
    pthread_t t;
    if (pthread_create(&t, NULL, web_ctl_thread, NULL) == 0)
        pthread_detach(t);
}
