/* Spectrum for the phone: while the phone page asks for it, sweeps 5300-5950
 * MHz with the analog receiver (as the Spectrum page does) and publishes the
 * levels as JSON for cgi-bin/goggle?spectrum to pass on. The phone touches
 * WEB_CTL_DIR/spectrum_want on every poll; the sweep stops a few seconds after
 * it goes quiet. HDZero video is untouched: only the analog receiver moves.
 *
 * While the receiver shows analog video it can't sweep without leaving the
 * pilot's channel, so instead it reports that channel's signal live, and
 * sweeps the band once when the phone asks (WEB_CTL_DIR/spectrum_sweep),
 * which drops the analog picture for about 3 s. Never while recording. */
#include "core/spectrum_web.h"

#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "core/app_state.h"
#include "core/common.hh"
#include "core/dvr.h"
#include "core/scan_core.h"
#include "core/settings.h"
#include "core/web_ctl.h"
#include "driver/rtc6715.h"
#include "ui/spectrum_calc.h"

#define TICK_MS     50 // one frequency per tick, as the Spectrum page
#define PEAK_DECAY  2  // percent per sweep
#define WANT_FOR_S  4  // keep sweeping this long after the phone's last poll
#define PUBLISH_PTS 8  // publish every few points, so the bars fill in live

static uint8_t level[SPECTRUM_POINTS], peak[SPECTRUM_POINTS];
static int live = -1;      // the analog channel's signal, while it shows video
static time_t swept_at;    // when the last one-off analog sweep finished
static volatile bool goggle_page_open;

void spectrum_web_goggle_page(bool open) {
    goggle_page_open = open;
}

static bool phone_wants(void) {
    char path[64];
    struct stat st;
    snprintf(path, sizeof(path), "%s/spectrum_want", WEB_CTL_DIR);
    return stat(path, &st) == 0 && time(NULL) - st.st_mtime < WANT_FOR_S;
}

// Why the sweep can't run now, or NULL when it can.
static const char *blocked_reason(void) {
    if (g_source_info.source == SOURCE_AV_MODULE)
        return "analog";       // the receiver is showing analog video
    if (goggle_page_open)
        return "goggle_page";  // the goggles' own Spectrum page is sweeping
    if (g_app_state != APP_STATE_VIDEO)
        return "menu";         // menu pages (Scan, Analog RSSI) use the receiver
    return NULL;
}

static bool sweep_asked(void) {
    char path[64];
    snprintf(path, sizeof(path), "%s/spectrum_sweep", WEB_CTL_DIR);
    return unlink(path) == 0;
}

static void publish(const char *state, int sweeps, int point) {
    char tmp[64], path[64];
    snprintf(tmp, sizeof(tmp), "%s/spectrum.tmp", WEB_CTL_DIR);
    snprintf(path, sizeof(path), "%s/spectrum.json", WEB_CTL_DIR);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return;
    long const ago = swept_at ? (long)(time(NULL) - swept_at) : -1;
    fprintf(f, "{\"state\":\"%s\",\"sweeps\":%d,\"point\":%d,\"min\":%d,\"step\":%d,\"live\":%d,\"swept\":%ld,\"level\":[",
            state, sweeps, point, SPECTRUM_MIN_MHZ, SPECTRUM_STEP_MHZ, live, ago);
    for (int i = 0; i < SPECTRUM_POINTS; i++)
        fprintf(f, "%s%d", i ? "," : "", level[i]);
    fputs("],\"peak\":[", f);
    for (int i = 0; i < SPECTRUM_POINTS; i++)
        fprintf(f, "%s%d", i ? "," : "", peak[i]);
    fputs("]}\n", f);
    if (fclose(f) == 0)
        rename(tmp, path);
}

static uint8_t strength_now(void) {
    return spectrum_strength(rtc6715_get_rssi(), g_setting.analog_rssi.calib_min, g_setting.analog_rssi.calib_max);
}

// One pass of the band on the receiver that shows analog video, then back to
// the pilot's channel. Stops early if the source changes.
static void analog_sweep_once(void) {
    memset(level, 0, sizeof(level));
    memset(peak, 0, sizeof(peak));
    for (int i = 0; i < SPECTRUM_POINTS && g_source_info.source == SOURCE_AV_MODULE; i++) {
        rtc6715_set_freq(spectrum_point_mhz(i));
        usleep(TICK_MS * 1000);
        level[i] = peak[i] = strength_now();
        if (i % PUBLISH_PTS == 0)
            publish("analog_sweep", 0, i);
    }
    if (g_source_info.source == SOURCE_AV_MODULE)
        rtc6715.set_ch(g_setting.source.analog_channel - 1);
    swept_at = time(NULL);
}

static void *spectrum_thread(void *arg) {
    (void)arg;
    bool on = false;
    int point = -1, sweeps = 0, idle_ticks = 0;
    for (;;) {
        usleep(TICK_MS * 1000);
        bool const wanted = phone_wants();
        const char *const blocked = wanted ? blocked_reason() : NULL;

        if (wanted && blocked && !strcmp(blocked, "analog")) {
            if (on) // a sweep was running when analog took the receiver
                on = false;
            if (sweep_asked()) {
                if (dvr_is_recording)
                    publish("analog_recording", 0, -1);
                else
                    analog_sweep_once();
                idle_ticks = 0;
            }
            if (idle_ticks++ % 5 == 0) { // four times a second
                live = strength_now();
                publish("analog", 0, -1);
            }
            continue;
        }
        live = -1;
        if (!wanted || blocked) {
            if (on) {
                // Leave the receiver to an analog source that just took it;
                // otherwise power it down as the Spectrum page does.
                if (g_source_info.source != SOURCE_AV_MODULE && !goggle_page_open) {
                    rtc6715.init(0, 0);
                    scan_core_notify_analog_powered_off();
                }
                on = false;
            }
            if (wanted && ++idle_ticks % 20 == 1)
                publish(blocked, sweeps, -1); // once a second while refused
            continue;
        }
        idle_ticks = 0;

        if (!on) {
            memset(level, 0, sizeof(level));
            memset(peak, 0, sizeof(peak));
            point = -1;
            sweeps = 0;
            rtc6715.init(1, 0);
            scan_core_notify_analog_powered_on();
            on = true;
        }

        // Read the point tuned last tick (a full tick to settle), then move on.
        if (point >= 0) {
            uint8_t const v = spectrum_strength(rtc6715_get_rssi(), g_setting.analog_rssi.calib_min,
                                                g_setting.analog_rssi.calib_max);
            level[point] = sweeps ? (uint8_t)((level[point] + v * 3) / 4) : v;
            if (level[point] > peak[point])
                peak[point] = level[point];
        }
        point++;
        if (point >= SPECTRUM_POINTS) {
            point = 0;
            sweeps++;
            for (int i = 0; i < SPECTRUM_POINTS; i++)
                peak[i] = peak[i] > PEAK_DECAY ? peak[i] - PEAK_DECAY : 0;
        }
        if (point % PUBLISH_PTS == 0)
            publish("scanning", sweeps, point);
        if (g_source_info.source != SOURCE_AV_MODULE) // re-check right before tuning
            rtc6715_set_freq(spectrum_point_mhz(point));
    }
    return NULL;
}

void spectrum_web_start(void) {
    pthread_t t;
    if (pthread_create(&t, NULL, spectrum_thread, NULL) == 0)
        pthread_detach(t);
}

#else

void spectrum_web_start(void) {}
void spectrum_web_goggle_page(bool open) { (void)open; }

#endif
