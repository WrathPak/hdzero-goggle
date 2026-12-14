#include "core/flight_log.h"

#include <stdlib.h>
#include <string.h>

static void clean_field(char *out, size_t size, const char *in) {
    // The log is comma separated: keep fields to safe characters.
    size_t n = 0;
    for (; in && *in && n + 1 < size; in++) {
        char const c = *in;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '.' || c == '_' || c == '-' || c == '/')
            out[n++] = c;
    }
    out[n] = '\0';
}

int flight_log_format(char *buf, size_t size, time_t start, long seconds,
                      const char *channel, const char *clip) {
    struct tm tm;
    localtime_r(&start, &tm);
    char ch[16], cl[96];
    clean_field(ch, sizeof(ch), channel);
    const char *slash = clip ? strrchr(clip, '/') : NULL;
    clean_field(cl, sizeof(cl), slash ? slash + 1 : clip);
    return snprintf(buf, size, "%04d-%02d-%02d %02d:%02d:%02d,%ld,%s,%s\n",
                    tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                    tm.tm_hour, tm.tm_min, tm.tm_sec, seconds, ch, cl);
}

int clip_log_format(char *buf, size_t size, const char *clip, long seconds) {
    char cl[96];
    const char *slash = clip ? strrchr(clip, '/') : NULL;
    clean_field(cl, sizeof(cl), slash ? slash + 1 : clip);
    return snprintf(buf, size, "%s,%ld\n", cl, seconds);
}

void flight_log_sum(FILE *f, const char *day, flight_stats_t *out) {
    memset(out, 0, sizeof(*out));
    char line[200];
    while (f && fgets(line, sizeof(line), f)) {
        if (day && strncmp(line, day, strlen(day)) != 0)
            continue;
        char *comma = strchr(line, ',');
        if (!comma || comma - line != 19)
            continue;
        char *end;
        long const s = strtol(comma + 1, &end, 10);
        if (end == comma + 1 || *end != ',' || s < 0)
            continue;
        out->flights++;
        out->seconds += s;
        if (s > out->longest)
            out->longest = s;
    }
}

#ifndef FLIGHT_LOG_NO_PATHS
#include <sys/stat.h>

#include "core/common.hh"
#include "core/dvr.h"
#include "core/osd.h"
#include "core/settings.h"
#include "platform/paths.h"
#include "record/record_definitions.h"
#include "ui/page_common.h"

static void log_path(char *buf, size_t size) {
    snprintf(buf, size, "%s/lumen/" FLIGHT_LOG_NAME, path_extsd());
}

static void current_channel(char *buf, size_t size) {
    buf[0] = '\0';
    if (g_source_info.source == SOURCE_HDZERO)
        snprintf(buf, size, "%s", channel2str(1, g_setting.source.hdzero_band == SETTING_SOURCES_HDZERO_BAND_LOWBAND,
                                              (uint8_t)(g_setting.scan.channel & 0x7F)));
    else if (g_source_info.source == SOURCE_AV_MODULE)
        snprintf(buf, size, "%s", channel2str(0, 0, g_setting.source.analog_channel));
}

void flight_log_tick(void) {
    static bool was = false;
    static time_t start;
    static char channel[16], clip[96];

    bool const now = dvr_is_recording;
    if (now && !was) {
        start = time(NULL);
        current_channel(channel, sizeof(channel));
        clip[0] = '\0';
    }
    if (now && clip[0] == '\0') {
        // The recorder names the file a moment after it starts.
        FILE *f = fopen(NOW_RECORDING_FILE, "r");
        if (f) {
            if (!fgets(clip, sizeof(clip), f))
                clip[0] = '\0';
            clip[strcspn(clip, "\r\n")] = '\0';
            fclose(f);
        }
    }
    if (!now && was) {
        long const seconds = (long)(time(NULL) - start);
        char path[160], line[200];
        snprintf(path, sizeof(path), "%s/lumen", path_extsd());
        mkdir(path, 0755);
        if (seconds >= FLIGHT_MIN_SECONDS) {
            log_path(path, sizeof(path));
            FILE *f = fopen(path, "a");
            if (f) {
                flight_log_format(line, sizeof(line), start, seconds, channel, clip);
                fputs(line, f);
                fclose(f);
            }
        }
        // Every recording's length, short ones too, so the phone can show
        // durations and offer to clear out crash clips.
        if (clip[0]) {
            snprintf(path, sizeof(path), "%s/lumen/" CLIP_LOG_NAME, path_extsd());
            FILE *f = fopen(path, "a");
            if (f) {
                clip_log_format(line, sizeof(line), clip, seconds);
                fputs(line, f);
                fclose(f);
            }
        }
    }
    was = now;
}

void flight_log_today(flight_stats_t *out) {
    char path[160], day[16];
    time_t const t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(day, sizeof(day), "%Y-%m-%d", &tm);
    log_path(path, sizeof(path));
    FILE *f = fopen(path, "r");
    flight_log_sum(f, day, out);
    if (f)
        fclose(f);
}
#endif
