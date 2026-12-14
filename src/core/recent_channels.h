#pragma once

// Recent channels: the last few channels the goggles showed video on for 5 s
// or more, newest first, kept in [lumen] recent_channels as codes like
// "h0.3" (HDZero band 0 race / 1 low, channel) and "a12" (analog 1-48).
// A goggle button can cycle through them and the phone lists them.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RECENT_MAX 5

typedef struct {
    bool analog;
    uint8_t band; // HDZero: 0 race, 1 low
    uint8_t ch;   // HDZero 1-12 (race) or 1-8 (low); analog 1-48
} recent_channel_t;

typedef struct {
    recent_channel_t item[RECENT_MAX];
    int count;
} recent_list_t;

bool recent_parse(const char *code, recent_channel_t *out);
void recent_code(const recent_channel_t *c, char *buf, size_t size);
int recent_find(const recent_list_t *l, const recent_channel_t *c);
// Moves c to the front (adding it, dropping the oldest when full). False when
// it already was the front.
bool recent_push(recent_list_t *l, const recent_channel_t *c);
void recent_load(recent_list_t *l, const char *csv);
void recent_save(const recent_list_t *l, char *buf, size_t size);
// The entry after current (wrapping), the newest when current isn't listed,
// NULL when there is nothing else to go to.
const recent_channel_t *recent_next(const recent_list_t *l, const recent_channel_t *current);

#ifndef RECENT_NO_DEVICE
// The channel the goggles are on now; false when on neither HDZero nor analog.
bool recent_current(recent_channel_t *c);
// Tunes there (without the LVGL lock held).
void recent_tune(const recent_channel_t *c);
// Notes the channel once video has held on it for 5 s; call every 250 ms.
void recent_channels_tick(void);
// Tunes to the next recent channel (the goggle button action).
void recent_channels_cycle(void);
int recent_channels_get(recent_list_t *out);
// "R3", "F4", "L1", or the analog name.
void recent_label(const recent_channel_t *c, char *buf, size_t size);
#endif

#ifdef __cplusplus
}
#endif
