#include "core/gh_update.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "platform/paths.h"

#if defined HDZGOGGLE
#define FW_PREFIX "HDZERO_GOGGLE"
#elif defined HDZBOXPRO
#define FW_PREFIX "HDZERO_BOXPRO"
#elif defined HDZGOGGLE2
#define FW_PREFIX "HDZERO_GOGGLE2"
#endif

#define STATUS_FILE "/tmp/lumen_update/status"

static atomic_bool busy = false;

typedef struct {
    char state[16], msg[96], tag[48], name[96];
    long size;
    int have;
} gh_status_t;

static void read_status(gh_status_t *s) {
    memset(s, 0, sizeof(*s));
    FILE *f = fopen(STATUS_FILE, "r");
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
        snprintf(buf, size, "Get from GitHub");
    }
    announced_done = false;
    return false;
}
