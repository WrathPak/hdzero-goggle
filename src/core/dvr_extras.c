/* Lumen DVR extras: pilot logo, SD card time left, clip clean-up and the
 * phone download web server. */
#include "dvr_extras.h"

#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#if !defined(_WIN32)
#include <arpa/inet.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/statvfs.h>
#endif

#include <log/log.h>
#include <lvgl/lvgl.h>
#include <lvgl/src/extra/libs/png/lodepng.h>

#include "core/dvr.h"
#include "core/mdns.h"
#include "core/settings.h"
#include "platform/paths.h"
#include "record/logo_file.h"
#include "record/record_definitions.h"
#include "util/sdcard.h"
#include "util/system.h"

#define LOGO_CHECK_MS   2000
#define LOGO_SRC_MAX_PX (4096 * 4096)

/* ---------------------------------------------------------------- logo */

static char logo_state[256]; // what the current LOGO_FILE was built from

static int name_cmp(const void *a, const void *b) {
    return strcasecmp((const char *)a, (const char *)b);
}

static bool has_ext(const char *name, const char *ext) {
    size_t const n = strlen(name), e = strlen(ext);
    return n > e && strcasecmp(name + n - e, ext) == 0;
}

int dvr_logo_list(char names[][DVR_LOGO_NAME_MAX], int max) {
    char dir[256];
    snprintf(dir, sizeof(dir), "%s/%s", path_extsd(), DVR_LOGO_DIR);
    DIR *dp = opendir(dir);
    if (dp == NULL)
        return 0;
    int count = 0;
    struct dirent *e;
    while ((e = readdir(dp)) != NULL && count < max) {
        if (e->d_name[0] == '.' || !has_ext(e->d_name, ".png") ||
            strlen(e->d_name) >= DVR_LOGO_NAME_MAX)
            continue;
        snprintf(names[count++], DVR_LOGO_NAME_MAX, "%s", e->d_name);
    }
    closedir(dp);
    qsort(names, count, DVR_LOGO_NAME_MAX, name_cmp);
    return count;
}

static bool logo_build(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return false;
    fseek(fp, 0, SEEK_END);
    long const size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (size <= 0 || size > 16 * 1024 * 1024) {
        fclose(fp);
        return false;
    }
    unsigned char *png = malloc(size);
    bool const read_ok = png && fread(png, 1, size, fp) == (size_t)size;
    fclose(fp);
    if (!read_ok) {
        free(png);
        return false;
    }

    unsigned char *rgba = NULL;
    unsigned w = 0, h = 0;
    unsigned const err = lodepng_decode32(&rgba, &w, &h, png, size);
    free(png);
    if (err || rgba == NULL || (uint64_t)w * h > LOGO_SRC_MAX_PX) {
        LOGE("logo: cannot decode %s (%u)", path, err);
        if (rgba)
            lv_mem_free(rgba);
        return false;
    }

    uint32_t max_w, max_h, out_w, out_h;
    logo_size_box(g_setting.record.logo_size, &max_w, &max_h);
    logo_fit(w, h, max_w, max_h, &out_w, &out_h);
    uint32_t const canvas_w = logo_align_up(out_w);
    uint32_t const canvas_h = logo_align_up(out_h);

    bool ok = false;
    uint32_t *argb = malloc((size_t)canvas_w * canvas_h * sizeof(uint32_t));
    if (argb) {
        logo_scale(rgba, w, h, argb, out_w, out_h, canvas_w, canvas_h);
        ok = logo_file_write(LOGO_FILE, argb, canvas_w, canvas_h, g_setting.record.logo_corner) == 0;
        free(argb);
    }
    lv_mem_free(rgba);
    LOGI("logo: %s %ux%u -> %ux%u %s", path, w, h, canvas_w, canvas_h, ok ? "ok" : "failed");
    return ok;
}

// Rebuilds LOGO_FILE when the setting, the card or the picture changed.
static void logo_check(bool force) {
    char path[256] = "";
    char state[256] = "none";
    struct stat st;

    if (g_setting.record.logo[0] && strchr(g_setting.record.logo, '/') == NULL) {
        snprintf(path, sizeof(path), "%s/%s/%s", path_extsd(), DVR_LOGO_DIR, g_setting.record.logo);
        if (stat(path, &st) == 0 && S_ISREG(st.st_mode)) {
            snprintf(state, sizeof(state), "%s|%u|%u|%lld|%lld", path,
                     g_setting.record.logo_corner, g_setting.record.logo_size,
                     (long long)st.st_size, (long long)st.st_mtime);
        } else {
            path[0] = '\0';
        }
    }

    if (!force && strcmp(state, logo_state) == 0)
        return;
    snprintf(logo_state, sizeof(logo_state), "%s", state);

    if (path[0] == '\0' || !logo_build(path))
        remove(LOGO_FILE);
}

static void logo_timer_cb(lv_timer_t *t) {
    (void)t;
    logo_check(false);
}

void dvr_logo_refresh(void) {
    logo_check(true);
}

void dvr_extras_init(void) {
    remove(LOGO_FILE);
    logo_check(true);
    lv_timer_create(logo_timer_cb, LOGO_CHECK_MS, NULL);
}

/* ------------------------------------------------------------- SD card */

static int record_kbps(void) {
    // Matches dvr_update_record_conf for the common HDZero 720p60 case (H.265 at
    // 24 Mbps; 1080p and 540p90 use H.264 at 34 Mbps), plus audio.
    int kbps = 24000;
    switch (g_setting.record.bitrate_scale) {
    case SETTING_RECORD_BITRATE_SCALE_HALF: kbps /= 2; break;
    case SETTING_RECORD_BITRATE_SCALE_QUARTER: kbps /= 4; break;
    case SETTING_RECORD_BITRATE_SCALE_HIGH: kbps = kbps * 3 / 2; break;
    case SETTING_RECORD_BITRATE_SCALE_MAX: kbps *= 2; break;
    default: break;
    }
    return kbps + (g_setting.record.audio ? 64 : 0);
}

bool dvr_sd_summary(char *buf, size_t size) {
#if defined(_WIN32)
    snprintf(buf, size, "SD card details are not available here.");
    return false;
#else
    struct statvfs vfs;
    if (!sdcard_mounted() || statvfs(path_extsd(), &vfs) != 0) {
        snprintf(buf, size, "No SD card.");
        return false;
    }
    uint64_t const free_b = (uint64_t)vfs.f_bavail * vfs.f_frsize;
    uint64_t const total_b = (uint64_t)vfs.f_blocks * vfs.f_frsize;
    uint64_t const minutes = free_b * 8 / 1000 / record_kbps() / 60;
    char left[48];
    if (minutes >= 60)
        snprintf(left, sizeof(left), "%llu h %llu min", (unsigned long long)(minutes / 60),
                 (unsigned long long)(minutes % 60));
    else
        snprintf(left, sizeof(left), "%llu min", (unsigned long long)minutes);
    snprintf(buf, size, "SD card: %.1f of %.1f GB free, about %s of video%s.",
             free_b / 1e9, total_b / 1e9, left,
             g_setting.record.rc_mode == SETTING_RECORD_RC_VBR ? " or more (VBR)" : "");
    return true;
#endif
}

static bool clip_is_marked(const char *dir, const char *name) {
    char path[512];
    if (strncmp(name, REC_hotPREFIX, strlen(REC_hotPREFIX)) == 0)
        return true;
    snprintf(path, sizeof(path), "%s%s%s", dir, name, REC_starSUFFIX);
    return access(path, F_OK) == 0;
}

int dvr_delete_unmarked(void) {
    if (dvr_is_recording || !sdcard_mounted())
        return -1;
    char dir[256];
    snprintf(dir, sizeof(dir), "%s%s", path_extsd(), REC_packPATH);
    DIR *dp = opendir(dir);
    if (dp == NULL)
        return 0;

    int deleted = 0;
    struct dirent *e;
    char path[512];
    while ((e = readdir(dp)) != NULL) {
        const char *name = e->d_name;
        if (name[0] == '.' || !(has_ext(name, DOT REC_packMP4) || has_ext(name, DOT REC_packTS)))
            continue;
        if (clip_is_marked(dir, name))
            continue;
        snprintf(path, sizeof(path), "%s%s", dir, name);
        if (unlink(path) != 0)
            continue;
        deleted++;
        // The thumbnail shares the clip's name.
        const char *dot = strrchr(name, '.');
        snprintf(path, sizeof(path), "%s%.*s" DOT REC_packSnapTYPE, dir, (int)(dot - name), name);
        unlink(path);
    }
    closedir(dp);
    sync();
    LOGI("deleted %d unmarked clips", deleted);
    return deleted;
}

/* ------------------------------------------------------------ web server */

const char *dvr_web_address(void) {
#if defined(_WIN32)
    return NULL;
#else
    if (!g_setting.wifi.enable || !g_setting.record.web)
        return NULL;
    static char addr[32];
    const char *found = NULL;
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (fd >= 0) {
        struct ifreq ifr;
        memset(&ifr, 0, sizeof(ifr));
        strcpy(ifr.ifr_name, "wlan0");
        if (ioctl(fd, SIOCGIFADDR, &ifr) == 0) {
            snprintf(addr, sizeof(addr), "%s", inet_ntoa(((struct sockaddr_in *)&ifr.ifr_addr)->sin_addr));
            found = addr;
        }
        close(fd);
    }
    return found;
#endif
}

void dvr_web_apply(void) {
    char cmd[300];
    bool const on = g_setting.wifi.enable && g_setting.record.web;
    snprintf(cmd, sizeof(cmd), "sh %s/script/web_dvr.sh %s", path_app(), on ? "start" : "stop");
    system_exec(cmd);
    if (on)
        mdns_start("wlan0", MDNS_HOST, 5353);
    else
        mdns_stop();
}
