#pragma once

#include <stdbool.h>
#include <stdio.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

// Session stats: every recording of at least FLIGHT_MIN_SECONDS is one flight,
// logged as a line of lumen/flights.csv on the SD card:
//   2026-12-14 15:02:11,183,R1,hdz_012.mp4
// (start time, seconds, channel, first clip). The phone page and DVR Tools
// read it back.
#define FLIGHT_MIN_SECONDS 5
#define FLIGHT_LOG_NAME    "flights.csv"
// Every recording's length, short ones included: lumen/clips.csv
//   20261214-162000-R3.mp4,183
// (first clip, seconds). Used for clip durations and crash clip cleanup.
#define CLIP_LOG_NAME      "clips.csv"

// Formats one clips.csv line (with newline).
int clip_log_format(char *buf, size_t size, const char *clip, long seconds);

typedef struct {
    int flights;
    long seconds;
    long longest;
} flight_stats_t;

// Formats one log line (with newline) into buf. channel and clip may be "".
int flight_log_format(char *buf, size_t size, time_t start, long seconds,
                      const char *channel, const char *clip);

// Adds up the lines whose start date begins with day ("2026-12-14"), or every
// line when day is NULL. Ignores malformed lines.
void flight_log_sum(FILE *f, const char *day, flight_stats_t *out);

#ifndef FLIGHT_LOG_NO_PATHS
// Watches the recorder; call a few times a second from any thread.
void flight_log_tick(void);
// Today's totals from the card.
void flight_log_today(flight_stats_t *out);
#endif

#ifdef __cplusplus
}
#endif
