#include "core/recent_channels.h"

#include <stdio.h>
#include <string.h>

bool recent_parse(const char *code, recent_channel_t *out) {
    int a, b;
    char extra;
    if (!code)
        return false;
    if (sscanf(code, "h%d.%d%c", &a, &b, &extra) == 2 && a >= 0 && a <= 1 && b >= 1 && b <= (a ? 8 : 12)) {
        out->analog = false;
        out->band = (uint8_t)a;
        out->ch = (uint8_t)b;
        return true;
    }
    if (sscanf(code, "a%d%c", &a, &extra) == 1 && a >= 1 && a <= 48) {
        out->analog = true;
        out->band = 0;
        out->ch = (uint8_t)a;
        return true;
    }
    return false;
}

void recent_code(const recent_channel_t *c, char *buf, size_t size) {
    if (c->analog)
        snprintf(buf, size, "a%d", c->ch);
    else
        snprintf(buf, size, "h%d.%d", c->band, c->ch);
}

static bool same(const recent_channel_t *a, const recent_channel_t *b) {
    return a->analog == b->analog && a->band == b->band && a->ch == b->ch;
}

int recent_find(const recent_list_t *l, const recent_channel_t *c) {
    for (int i = 0; i < l->count; i++)
        if (same(&l->item[i], c))
            return i;
    return -1;
}

bool recent_push(recent_list_t *l, const recent_channel_t *c) {
    int const at = recent_find(l, c);
    if (at == 0)
        return false; // already the latest
    int const last = at > 0 ? at : (l->count < RECENT_MAX ? l->count : RECENT_MAX - 1);
    memmove(&l->item[1], &l->item[0], (size_t)last * sizeof(l->item[0]));
    l->item[0] = *c;
    if (at < 0 && l->count < RECENT_MAX)
        l->count++;
    return true;
}

void recent_load(recent_list_t *l, const char *csv) {
    memset(l, 0, sizeof(*l));
    char buf[RECENT_MAX * 8 + 8];
    snprintf(buf, sizeof(buf), "%s", csv ? csv : "");
    char *save = NULL;
    for (char *t = strtok_r(buf, ",", &save); t && l->count < RECENT_MAX; t = strtok_r(NULL, ",", &save)) {
        recent_channel_t c;
        if (recent_parse(t, &c) && recent_find(l, &c) < 0)
            l->item[l->count++] = c;
    }
}

void recent_save(const recent_list_t *l, char *buf, size_t size) {
    buf[0] = '\0';
    for (int i = 0; i < l->count; i++) {
        char code[8];
        recent_code(&l->item[i], code, sizeof(code));
        size_t const used = strlen(buf);
        snprintf(buf + used, size - used, "%s%s", i ? "," : "", code);
    }
}

const recent_channel_t *recent_next(const recent_list_t *l, const recent_channel_t *current) {
    if (!l->count)
        return NULL;
    int const at = current ? recent_find(l, current) : -1;
    if (at < 0)
        return &l->item[0];
    if (l->count == 1)
        return NULL; // nowhere else to go
    return &l->item[(at + 1) % l->count];
}

#ifndef RECENT_NO_DEVICE
#include <pthread.h>

#include <minIni.h>

#include "core/common.hh"
#include "core/elrs.h"
#include "core/osd.h"
#include "core/settings.h"
#include "driver/dm5680.h"
#include "ui/page_common.h"

#define SETTLE_TICKS 20 // 5 s of video on a channel (ticks are 250 ms)

static recent_list_t list;
static bool loaded;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static void ensure_loaded(void) {
    if (loaded)
        return;
    char csv[RECENT_MAX * 8 + 8];
    ini_gets("lumen", "recent_channels", "", csv, sizeof(csv), SETTING_INI);
    recent_load(&list, csv);
    loaded = true;
}

// The channel the goggles show now, if any.
static bool current(recent_channel_t *c) {
    if (g_source_info.source == SOURCE_HDZERO) {
        c->analog = false;
        c->band = g_setting.source.hdzero_band == SETTING_SOURCES_HDZERO_BAND_LOWBAND ? 1 : 0;
        c->ch = g_setting.scan.channel & 0x7F;
        return c->ch >= 1;
    }
#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
    if (g_source_info.source == SOURCE_AV_MODULE) {
        c->analog = true;
        c->band = 0;
        c->ch = g_setting.source.analog_channel;
        return c->ch >= 1;
    }
#endif
    return false;
}

static bool video_ok(void) {
    if (g_source_info.source == SOURCE_HDZERO)
        return rx_status[0].rx_valid || rx_status[1].rx_valid;
    if (g_source_info.source == SOURCE_AV_MODULE)
        return g_source_info.av_bay_status;
    return false;
}

void recent_channels_tick(void) {
    static recent_channel_t watching;
    static int ticks = 0;
    recent_channel_t c;
    if (!current(&c) || !video_ok()) {
        ticks = 0;
        return;
    }
    if (ticks == 0 || !same(&c, &watching)) {
        watching = c;
        ticks = 1;
        return;
    }
    if (++ticks != SETTLE_TICKS)
        return;
    pthread_mutex_lock(&lock);
    ensure_loaded();
    if (recent_push(&list, &c)) {
        char csv[RECENT_MAX * 8 + 8];
        recent_save(&list, csv, sizeof(csv));
        ini_puts("lumen", "recent_channels", csv, SETTING_INI);
    }
    pthread_mutex_unlock(&lock);
}

static void tune(const recent_channel_t *c) {
    if (c->analog) {
#if defined(HDZBOXPRO) || defined(HDZGOGGLE2)
        elrs_tune_analog(c->ch);
#endif
    } else {
        elrs_tune_hdzero(c->band, c->ch);
    }
}

void recent_channels_cycle(void) {
    pthread_mutex_lock(&lock);
    ensure_loaded();
    recent_channel_t now;
    const recent_channel_t *next = recent_next(&list, current(&now) ? &now : NULL);
    recent_channel_t pick;
    bool const go = next != NULL;
    if (go)
        pick = *next;
    pthread_mutex_unlock(&lock);
    if (go)
        tune(&pick);
}

int recent_channels_get(recent_list_t *out) {
    pthread_mutex_lock(&lock);
    ensure_loaded();
    *out = list;
    pthread_mutex_unlock(&lock);
    return out->count;
}

void recent_label(const recent_channel_t *c, char *buf, size_t size) {
    snprintf(buf, size, "%s", channel2str(!c->analog, c->band, c->ch));
}
#endif
