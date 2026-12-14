#pragma once

// Goggle battery time left: the cell voltage is sampled every
// BATTERY_ETA_PERIOD_S, a straight line is fitted to the last
// BATTERY_ETA_SAMPLES readings, and the minutes until it reaches the battery
// warning voltage are read off it. Unknown (-1) until a few minutes of
// steady drain are seen, and again after a fresh pack goes in.

#ifdef __cplusplus
extern "C" {
#endif

#define BATTERY_ETA_PERIOD_S    15
#define BATTERY_ETA_SAMPLES     40  // 10 minutes
#define BATTERY_ETA_MIN_SPAN_S  180 // need 3 minutes of trend
#define BATTERY_ETA_MIN_DRAIN   0.5 // mV per minute per cell, below this: unknown
#define BATTERY_ETA_NEW_PACK_MV 100 // a jump up this big is a new pack

typedef struct {
    long t[BATTERY_ETA_SAMPLES]; // seconds
    int mv[BATTERY_ETA_SAMPLES]; // per cell
    int head, count;
} battery_eta_t;

void battery_eta_reset(battery_eta_t *e);
void battery_eta_add(battery_eta_t *e, long t, int mv);
// Minutes until warn_mv (per cell), 0 at or below it, -1 unknown.
int battery_eta_minutes(const battery_eta_t *e, int warn_mv);

#ifndef BATTERY_ETA_NO_DEVICE
// Samples the goggle battery when due; call often (any thread).
void battery_eta_tick(void);
// The latest estimate in minutes, -1 unknown.
int battery_eta_get(void);
#endif

#ifdef __cplusplus
}
#endif
