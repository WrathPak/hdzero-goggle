#pragma once

// Quad profiles: a name with the quad's channel and recording setup (OSD
// burned in, audio, logo), so switching quads is one tap on the phone.
// Kept in setting.ini, [quads] q0..q7 = "name,channel,osd,audio,logo" with
// the channel as a recent_channels code ("h0.3", "a12").
//
// The active quad is the last one chosen while the goggles stay on its
// channel; tune elsewhere and no quad is active. Flights log its name.

#include <stdbool.h>
#include <stddef.h>

#include "core/recent_channels.h"

#ifdef __cplusplus
extern "C" {
#endif

#define QUAD_MAX      8
#define QUAD_NAME_LEN 21 // 20 characters

typedef struct {
    char name[QUAD_NAME_LEN];
    recent_channel_t ch;
    bool osd, audio;
    char logo[64];
} quad_profile_t;

// Trims, turns _ into a space (the phone sends spaces that way), drops
// commas, quotes and control characters, cuts to 20.
void quad_clean_name(char *out, size_t size, const char *in);
bool quad_parse(const char *line, quad_profile_t *out);
void quad_format(const quad_profile_t *q, char *buf, size_t size);

#ifndef RECENT_NO_DEVICE
// Reads the saved profiles; returns how many.
int quad_list(quad_profile_t out[QUAD_MAX]);
// Saves the current channel and recording setup under name (replacing one of
// that name) and makes it active. False when full or not on a channel.
bool quad_save(const char *name, const char **msg);
// Applies a profile's recording setup (call with the LVGL lock held), then
// fill *tune with its channel for the caller to tune to after unlocking.
bool quad_use(const char *name, recent_channel_t *tune, const char **msg);
bool quad_delete(const char *name);
// The active quad's name, or "" when none.
void quad_active(char *buf, size_t size);
#endif

#ifdef __cplusplus
}
#endif
