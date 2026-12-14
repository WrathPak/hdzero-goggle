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

// Signal report: while recording, one line a second goes to
// lumen/signal/<first clip without extension>.csv:
//   12,8,74,1
// (seconds into the flight, link quality 0-8, signal 0-100 from the
// strongest antenna, video present 0/1). Link quality and signal are empty
// for analog. The phone draws the flight's signal from it.
#define SIGNAL_DIR "signal"

// Raw DM5680 RSSI (lower is stronger; 0x10 and below is full bars, 0xA0 and
// above none) to a 0-100 signal figure.
int signal_score(int raw);

#define FLIGHT_LAST_MAX 5

typedef struct {
    int flights;
    long seconds;
    long longest;
    // The newest flights first: "15:02  3:03  5in Freestyle" (the quad, or
    // the channel when the flight had none).
    char last[FLIGHT_LAST_MAX][56];
    int last_count;
} flight_stats_t;

// Formats one log line (with newline) into buf. channel, clip and quad may be "".
// quad, when not "", is added as a fifth field.
int flight_log_format(char *buf, size_t size, time_t start, long seconds,
                      const char *channel, const char *clip, const char *quad);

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
