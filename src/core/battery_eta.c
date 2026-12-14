#include "core/battery_eta.h"

#include <string.h>

void battery_eta_reset(battery_eta_t *e) {
    memset(e, 0, sizeof(*e));
}

void battery_eta_add(battery_eta_t *e, long t, int mv) {
    if (mv <= 0)
        return;
    // A fresh pack (a jump up) starts the trend again.
    if (e->count) {
        int const last = e->mv[(e->head + BATTERY_ETA_SAMPLES - 1) % BATTERY_ETA_SAMPLES];
        if (mv > last + BATTERY_ETA_NEW_PACK_MV)
            battery_eta_reset(e);
    }
    e->t[e->head] = t;
    e->mv[e->head] = mv;
    e->head = (e->head + 1) % BATTERY_ETA_SAMPLES;
    if (e->count < BATTERY_ETA_SAMPLES)
        e->count++;
}

int battery_eta_minutes(const battery_eta_t *e, int warn_mv) {
    if (e->count < 4)
        return -1;
    int const oldest = (e->head + BATTERY_ETA_SAMPLES - e->count) % BATTERY_ETA_SAMPLES;
    int const newest = (e->head + BATTERY_ETA_SAMPLES - 1) % BATTERY_ETA_SAMPLES;
    long const span = e->t[newest] - e->t[oldest];
    if (span < BATTERY_ETA_MIN_SPAN_S)
        return -1;

    // least-squares slope of mV against minutes
    double st = 0, sv = 0, stt = 0, stv = 0;
    for (int k = 0; k < e->count; k++) {
        int const i = (oldest + k) % BATTERY_ETA_SAMPLES;
        double const x = (e->t[i] - e->t[oldest]) / 60.0, y = e->mv[i];
        st += x;
        sv += y;
        stt += x * x;
        stv += x * y;
    }
    double const n = e->count, den = n * stt - st * st;
    if (den <= 0)
        return -1;
    double const slope = (n * stv - st * sv) / den; // mV per minute
    if (slope > -BATTERY_ETA_MIN_DRAIN)
        return -1; // flat or rising: on a charger, or too early to tell

    // from the fitted value now, rather than one noisy reading
    double const now_x = (e->t[newest] - e->t[oldest]) / 60.0;
    double const now_mv = (sv - slope * st) / n + slope * now_x;
    if (now_mv <= warn_mv)
        return 0;
    double const minutes = (now_mv - warn_mv) / -slope;
    return minutes > 999 ? 999 : (int)(minutes + 0.5);
}

#ifndef BATTERY_ETA_NO_DEVICE
#include <time.h>

#include "core/battery.h"
#include "core/settings.h"

static battery_eta_t eta;
static volatile int eta_minutes = -1;

void battery_eta_tick(void) {
    static long last = 0;
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    if (last && ts.tv_sec - last < BATTERY_ETA_PERIOD_S)
        return;
    last = ts.tv_sec;
    battery_eta_add(&eta, ts.tv_sec, battery_get_millivolts(true));
    eta_minutes = battery_eta_minutes(&eta, g_setting.power.voltage);
}

int battery_eta_get(void) {
    return eta_minutes;
}
#endif
