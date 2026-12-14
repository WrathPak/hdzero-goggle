#include "core/quad_profile.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void quad_clean_name(char *out, size_t size, const char *in) {
    size_t n = 0;
    if (size == 0)
        return;
    if (in)
        while (*in == ' ')
            in++;
    for (; in && *in && n + 1 < size && n < QUAD_NAME_LEN - 1; in++) {
        unsigned char c = (unsigned char)*in;
        if (c == '_')
            c = ' '; // how the phone sends a space
        if (c < 0x20 || c == 0x7F || c == ',' || c == '"' || c == '\\')
            continue;
        if (c == ' ' && (n == 0 || out[n - 1] == ' '))
            continue;
        out[n++] = (char)c;
    }
    while (n > 0 && out[n - 1] == ' ')
        n--;
    out[n] = '\0';
}

bool quad_parse(const char *line, quad_profile_t *out) {
    char buf[160];
    if (!line)
        return false;
    snprintf(buf, sizeof(buf), "%s", line);
    buf[strcspn(buf, "\r\n")] = '\0';
    char *field[5] = {0};
    int n = 0;
    char *p = buf;
    while (n < 5) {
        field[n++] = p;
        char *comma = n < 5 ? strchr(p, ',') : NULL; // the logo keeps the rest
        if (!comma)
            break;
        *comma = '\0';
        p = comma + 1;
    }
    if (n < 4)
        return false;
    memset(out, 0, sizeof(*out));
    quad_clean_name(out->name, sizeof(out->name), field[0]);
    if (!out->name[0] || !recent_parse(field[1], &out->ch))
        return false;
    if (strcmp(field[2], "0") && strcmp(field[2], "1"))
        return false;
    if (strcmp(field[3], "0") && strcmp(field[3], "1"))
        return false;
    out->osd = field[2][0] == '1';
    out->audio = field[3][0] == '1';
    if (n == 5)
        snprintf(out->logo, sizeof(out->logo), "%s", field[4]);
    return true;
}

void quad_format(const quad_profile_t *q, char *buf, size_t size) {
    char code[8];
    recent_code(&q->ch, code, sizeof(code));
    snprintf(buf, size, "%s,%s,%d,%d,%s", q->name, code, q->osd, q->audio, q->logo);
}

#ifndef RECENT_NO_DEVICE
#include <pthread.h>
#include <strings.h>

#include <minIni.h>

#include "core/dvr_extras.h"
#include "core/settings.h"
#include "ui/page_common.h"

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static char active[QUAD_NAME_LEN];
static bool active_loaded;

static void load_active(void) {
    if (!active_loaded) {
        ini_gets("lumen", "quad", "", active, sizeof(active), SETTING_INI);
        active_loaded = true;
    }
}

static void set_active(const char *name) {
    snprintf(active, sizeof(active), "%s", name);
    active_loaded = true;
    ini_puts("lumen", "quad", active, SETTING_INI);
}

static quad_profile_t cache[QUAD_MAX];
static int cache_n = -1;

// with the lock held
static int list_locked(quad_profile_t out[QUAD_MAX]) {
    if (cache_n < 0) {
        cache_n = 0;
        for (int i = 0; i < QUAD_MAX; i++) {
            char key[8], line[160];
            snprintf(key, sizeof(key), "q%d", i);
            ini_gets("quads", key, "", line, sizeof(line), SETTING_INI);
            if (line[0] && quad_parse(line, &cache[cache_n]))
                cache_n++;
        }
    }
    memcpy(out, cache, (size_t)cache_n * sizeof(cache[0]));
    return cache_n;
}

int quad_list(quad_profile_t out[QUAD_MAX]) {
    pthread_mutex_lock(&lock);
    int const n = list_locked(out);
    pthread_mutex_unlock(&lock);
    return n;
}

static void write_all(const quad_profile_t *q, int n) {
    memcpy(cache, q, (size_t)n * sizeof(cache[0]));
    cache_n = n;
    for (int i = 0; i < QUAD_MAX; i++) {
        char key[8], line[160] = "";
        snprintf(key, sizeof(key), "q%d", i);
        if (i < n) {
            quad_format(&q[i], line, sizeof(line));
            ini_puts("quads", key, line, SETTING_INI);
        } else {
            ini_puts("quads", key, NULL, SETTING_INI); // remove
        }
    }
}

static int find(const quad_profile_t *q, int n, const char *name) {
    for (int i = 0; i < n; i++)
        if (!strcasecmp(q[i].name, name))
            return i;
    return -1;
}

bool quad_save(const char *name, const char **msg) {
    quad_profile_t q[QUAD_MAX], p;
    memset(&p, 0, sizeof(p));
    quad_clean_name(p.name, sizeof(p.name), name);
    if (!p.name[0]) {
        *msg = "give the quad a name";
        return false;
    }
    if (!recent_current(&p.ch)) {
        *msg = "tune to the quad's channel first";
        return false;
    }
    p.osd = g_setting.record.osd;
    p.audio = g_setting.record.audio;
    snprintf(p.logo, sizeof(p.logo), "%s", g_setting.record.logo);
    pthread_mutex_lock(&lock);
    int n = list_locked(q);
    int at = find(q, n, p.name);
    if (at < 0) {
        if (n >= QUAD_MAX) {
            pthread_mutex_unlock(&lock);
            *msg = "8 quads saved already: delete one first";
            return false;
        }
        at = n++;
    }
    q[at] = p;
    write_all(q, n);
    set_active(p.name);
    pthread_mutex_unlock(&lock);
    return true;
}

bool quad_use(const char *raw, recent_channel_t *tune, const char **msg) {
    quad_profile_t q[QUAD_MAX];
    char name[QUAD_NAME_LEN];
    quad_clean_name(name, sizeof(name), raw);
    pthread_mutex_lock(&lock);
    int const n = list_locked(q);
    int const at = find(q, n, name);
    if (at < 0) {
        pthread_mutex_unlock(&lock);
        *msg = "no such quad";
        return false;
    }
    g_setting.record.osd = q[at].osd;
    settings_put_bool("record", "osd", q[at].osd);
    g_setting.record.audio = q[at].audio;
    settings_put_bool("record", "audio", q[at].audio);
    // a logo since removed from the card is left off
    bool logo_ok = !q[at].logo[0];
    char names[DVR_LOGO_LIST_MAX][DVR_LOGO_NAME_MAX];
    int const nl = logo_ok ? 0 : dvr_logo_list(names, DVR_LOGO_LIST_MAX);
    for (int i = 0; i < nl; i++)
        logo_ok |= !strcmp(names[i], q[at].logo);
    if (logo_ok) {
        snprintf(g_setting.record.logo, sizeof(g_setting.record.logo), "%s", q[at].logo);
        ini_puts("record", "logo", g_setting.record.logo, SETTING_INI);
        dvr_logo_refresh();
    }
    set_active(q[at].name);
    *tune = q[at].ch;
    pthread_mutex_unlock(&lock);
    return true;
}

bool quad_delete(const char *raw) {
    quad_profile_t q[QUAD_MAX];
    char name[QUAD_NAME_LEN];
    quad_clean_name(name, sizeof(name), raw);
    pthread_mutex_lock(&lock);
    int n = list_locked(q);
    int const at = find(q, n, name);
    if (at >= 0) {
        memmove(&q[at], &q[at + 1], (size_t)(n - at - 1) * sizeof(q[0]));
        write_all(q, --n);
        load_active();
        if (!strcasecmp(active, name))
            set_active("");
    }
    pthread_mutex_unlock(&lock);
    return at >= 0;
}

void quad_active(char *buf, size_t size) {
    quad_profile_t q[QUAD_MAX];
    recent_channel_t now;
    buf[0] = '\0';
    pthread_mutex_lock(&lock);
    load_active();
    if (active[0] && recent_current(&now)) {
        int const n = list_locked(q);
        int const at = find(q, n, active);
        if (at >= 0 && q[at].ch.analog == now.analog && q[at].ch.band == now.band && q[at].ch.ch == now.ch)
            snprintf(buf, size, "%s", q[at].name);
    }
    pthread_mutex_unlock(&lock);
}
#endif
