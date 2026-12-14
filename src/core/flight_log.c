#include "core/flight_log.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static void clean_field_sp(char *out, size_t size, const char *in, bool space) {
    // The log is comma separated: keep fields to safe characters.
    size_t n = 0;
    for (; in && *in && n + 1 < size; in++) {
        char const c = *in;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '.' || c == '_' || c == '-' || c == '/' || (space && c == ' ' && n > 0 && out[n - 1] != ' '))
            out[n++] = c;
    }
    while (n > 0 && out[n - 1] == ' ')
        n--;
    out[n] = '\0';
}

static void clean_field(char *out, size_t size, const char *in) {
    clean_field_sp(out, size, in, false);
}

int flight_log_format(char *buf, size_t size, time_t start, long seconds,
                      const char *channel, const char *clip, const char *quad) {
    struct tm tm;
    localtime_r(&start, &tm);
    char ch[16], cl[96], qd[24];
    clean_field(ch, sizeof(ch), channel);
    const char *slash = clip ? strrchr(clip, '/') : NULL;
    clean_field(cl, sizeof(cl), slash ? slash + 1 : clip);
    clean_field_sp(qd, sizeof(qd), quad, true); // quad names keep their spaces
    return snprintf(buf, size, "%04d-%02d-%02d %02d:%02d:%02d,%ld,%s,%s%s%s\n",
                    tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                    tm.tm_hour, tm.tm_min, tm.tm_sec, seconds, ch, cl, qd[0] ? "," : "", qd);
}

int clip_log_format(char *buf, size_t size, const char *clip, long seconds) {
    char cl[96];
    const char *slash = clip ? strrchr(clip, '/') : NULL;
    clean_field(cl, sizeof(cl), slash ? slash + 1 : clip);
    return snprintf(buf, size, "%s,%ld\n", cl, seconds);
}

int signal_score(int raw) {
    if (raw <= 0x10)
        return 100;
    if (raw >= 0xA0)
        return 0;
    return 100 - (raw - 0x10) * 100 / (0xA0 - 0x10);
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
        // fields after the seconds: channel, clip, quad
        char who[24] = "";
        char *f3 = strchr(end + 1, ','); // end of the channel
        char *f4 = f3 ? strchr(f3 + 1, ',') : NULL;
        const char *src = end + 1;
        size_t len = f3 ? (size_t)(f3 - src) : strcspn(src, "\r\n");
        if (f4 && f4[1] && f4[1] != '\n' && f4[1] != '\r') {
            src = f4 + 1;
            len = strcspn(src, ",\r\n");
        }
        snprintf(who, sizeof(who), "%.*s", (int)(len < sizeof(who) ? len : sizeof(who) - 1), src);
        char d[24];
        if (s >= 3600)
            snprintf(d, sizeof(d), "%ldh %02ldm", s / 3600, s / 60 % 60);
        else
            snprintf(d, sizeof(d), "%ld:%02ld", s / 60, s % 60);
        // shift down, newest at the top
        int const keep = out->last_count < FLIGHT_LAST_MAX ? out->last_count : FLIGHT_LAST_MAX - 1;
        memmove(out->last[1], out->last[0], (size_t)keep * sizeof(out->last[0]));
        snprintf(out->last[0], sizeof(out->last[0]), "%.5s  %s  %s", line + 11, d, who);
        if (out->last_count < FLIGHT_LAST_MAX)
            out->last_count++;
    }
}

#ifndef FLIGHT_LOG_NO_PATHS
#include "core/quad_profile.h"
#include <sys/stat.h>

#include "core/common.hh"
#include "core/dvr.h"
#include "core/msp_displayport.h"
#include "core/osd.h"
#include "core/settings.h"
#include "driver/dm5680.h"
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

// One signal sample, called once a second while recording.
static void signal_sample(FILE **sig, const char *clip, long secs) {
    if (!*sig) {
        if (!clip[0])
            return; // not named yet
        char path[192], base[96];
        snprintf(path, sizeof(path), "%s/lumen/" SIGNAL_DIR, path_extsd());
        mkdir(path, 0755);
        const char *slash = strrchr(clip, '/');
        snprintf(base, sizeof(base), "%s", slash ? slash + 1 : clip);
        char *dot = strrchr(base, '.');
        if (dot)
            *dot = '\0';
        snprintf(path, sizeof(path), "%s/lumen/" SIGNAL_DIR "/%s.csv", path_extsd(), base);
        *sig = fopen(path, "w");
        if (!*sig)
            return;
    }
    if (g_source_info.source == SOURCE_HDZERO) {
        int raw = 0xFF;
        for (int r = 0; r < 2; r++)
            for (int a = 0; a < 2; a++)
                if (rx_status[r].rx_rssi[a] < raw)
                    raw = rx_status[r].rx_rssi[a];
        int const video = rx_status[0].rx_valid || rx_status[1].rx_valid;
        fprintf(*sig, "%ld,%d,%d,%d\n", secs, link_quality > 8 ? 8 : link_quality, signal_score(raw), video);
    } else {
        int video = 0;
        if (g_source_info.source == SOURCE_AV_MODULE)
            video = g_source_info.av_bay_status;
        fprintf(*sig, "%ld,,,%d\n", secs, video);
    }
    fflush(*sig);
}

void flight_log_tick(void) {
    static bool was = false;
    static time_t start;
    static char channel[16], clip[96], quad[QUAD_NAME_LEN];
    static FILE *sig = NULL;
    static int ticks = 0;

    bool const now = dvr_is_recording;
    if (now && !was) {
        start = time(NULL);
        current_channel(channel, sizeof(channel));
        quad_active(quad, sizeof(quad));
        clip[0] = '\0';
        ticks = 0;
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
    // called every 250 ms: a sample a second
    if (now && ticks++ % 4 == 0)
        signal_sample(&sig, clip, (long)(time(NULL) - start));
    if (!now && sig) {
        fclose(sig);
        sig = NULL;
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
                flight_log_format(line, sizeof(line), start, seconds, channel, clip, quad);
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
