#include "core/gh_update.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "core/settings.h"
#include "core/version_cmp.h"
#include "platform/paths.h"

#if defined HDZGOGGLE
#define FW_PREFIX "HDZERO_GOGGLE"
#elif defined HDZBOXPRO
#define FW_PREFIX "HDZERO_BOXPRO"
#elif defined HDZGOGGLE2
#define FW_PREFIX "HDZERO_GOGGLE2"
#endif

#define STATUS_FILE "/tmp/lumen_update/status"
// The background check keeps its own status, so the Updates row only shows
// what the user asked for.
#define AUTO_DIR    "/tmp/lumen_update_auto"
#define AUTO_FIRST_S 60        // after Wi-Fi comes up
#define AUTO_EVERY_S (6 * 3600)

static atomic_bool busy = false;

typedef struct {
    char state[16], msg[96], tag[48], name[96];
    long size;
    int have;
} gh_status_t;

static void read_status_file(gh_status_t *s, const char *file) {
    memset(s, 0, sizeof(*s));
    FILE *f = fopen(file, "r");
    if (!f)
        return;
    char line[160];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        char *v = strchr(line, '=');
        if (!v)
            continue;
        *v++ = '\0';
        if (!strcmp(line, "state"))
            snprintf(s->state, sizeof(s->state), "%s", v);
        else if (!strcmp(line, "msg"))
            snprintf(s->msg, sizeof(s->msg), "%s", v);
        else if (!strcmp(line, "tag"))
            snprintf(s->tag, sizeof(s->tag), "%s", v);
        else if (!strcmp(line, "name"))
            snprintf(s->name, sizeof(s->name), "%s", v);
        else if (!strcmp(line, "size"))
            s->size = atol(v);
        else if (!strcmp(line, "have"))
            s->have = atoi(v);
    }
    fclose(f);
}

static void read_status(gh_status_t *s) {
    read_status_file(s, STATUS_FILE);
}

static void *run_script(void *arg) {
    system((char *)arg); // reports through STATUS_FILE
    free(arg);
    busy = false;
    return NULL;
}

static void start(const char *what) {
    if (busy)
        return;
    char *cmd = malloc(256);
    if (!cmd)
        return;
    snprintf(cmd, 256, "sh %s/script/gh_update.sh %s %s", path_app(), what, FW_PREFIX);
    busy = true;
    pthread_t t;
    if (pthread_create(&t, NULL, run_script, cmd) != 0) {
        free(cmd);
        busy = false;
        return;
    }
    pthread_detach(t);
}

void gh_update_press(void) {
    gh_status_t s;
    read_status(&s);
    if (!strcmp(s.state, "ready") && !s.have)
        start("download");
    else if (strcmp(s.state, "checking") && strcmp(s.state, "downloading"))
        start("check"); // first press, after an error, or to look again
}

static char installed[48];

static const char *installed_version(void) {
    if (!installed[0]) {
        char path[96];
        snprintf(path, sizeof(path), "%s/version", path_app());
        FILE *f = fopen(path, "r");
        if (f) {
            if (fgets(installed, sizeof(installed), f))
                installed[strcspn(installed, "\r\n")] = '\0';
            fclose(f);
        }
    }
    return installed;
}

bool gh_update_available(char *tag, size_t size) {
    gh_status_t s;
    read_status_file(&s, AUTO_DIR "/status");
    if (strcmp(s.state, "ready") || !version_is_newer(s.tag, installed_version()))
        return false;
    if (tag)
        snprintf(tag, size, "%s", s.tag);
    return true;
}

void gh_update_auto_tick(void) {
    static struct timespec next;
    static bool online = false;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    // Station mode only: an access point has no internet behind it.
    bool const up = g_setting.wifi.enable && g_setting.wifi.mode == WIFI_MODE_STA;
    if (!up) {
        online = false;
        return;
    }
    if (!online) {
        online = true;
        next.tv_sec = now.tv_sec + AUTO_FIRST_S;
        return;
    }
    if (now.tv_sec < next.tv_sec)
        return;
    next.tv_sec = now.tv_sec + AUTO_EVERY_S;
    char cmd[200];
    snprintf(cmd, sizeof(cmd), "LUMEN_UPDATE_DIR=" AUTO_DIR " sh %s/script/gh_update.sh check %s >/dev/null 2>&1",
             path_app(), FW_PREFIX);
    system(cmd); // on the caller's thread: a few seconds at most, every 6 h
}

bool gh_update_label(char *buf, size_t size) {
    static bool announced_done = false;
    gh_status_t s;
    read_status(&s);

    if (!strcmp(s.state, "checking")) {
        snprintf(buf, size, "Get from GitHub  #FFD60A checking...#");
    } else if (!strcmp(s.state, "ready") && s.have) {
        snprintf(buf, size, "Get from GitHub  #30D158 %s is on the SD card#", s.tag);
    } else if (!strcmp(s.state, "ready")) {
        snprintf(buf, size, "Download %s  #98989D %.1f MB, press to save to SD#", s.tag, s.size / 1048576.0);
    } else if (!strcmp(s.state, "downloading")) {
        char part[200];
        struct stat st;
        snprintf(part, sizeof(part), "%s/%s.part", path_extsd(), s.name);
        long const got = stat(part, &st) == 0 ? (long)st.st_size : 0;
        snprintf(buf, size, "Downloading  #FFD60A %d%%#", s.size > 0 ? (int)(got * 100 / s.size) : 0);
    } else if (!strcmp(s.state, "done")) {
        snprintf(buf, size, "#30D158 Saved to SD card#  - now choose Update Goggle");
        if (!announced_done) {
            announced_done = true;
            return true;
        }
        return false;
    } else if (!strcmp(s.state, "error")) {
        snprintf(buf, size, "Get from GitHub  #FF453A %s#", s.msg);
    } else {
        char tag[48];
        if (gh_update_available(tag, sizeof(tag)))
            snprintf(buf, size, "Get from GitHub  #30D158 %s is out, press to check#", tag);
        else
            snprintf(buf, size, "Get from GitHub");
    }
    announced_done = false;
    return false;
}
