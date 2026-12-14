/* GitHub Update: finds the newest firmware in the GitHub releases and saves it to
 * the SD card, where Firmware > Update Goggle installs it. Nothing is flashed
 * from here. The work is done by script/gh_update.sh on its own thread; this
 * page polls the status file the script writes. */
#include "page_gh_update.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../conf/ui.h"

#include "core/common.hh"
#include "lang/language.h"
#include "platform/paths.h"
#include "ui/page_common.h"
#include "ui/ui_style.h"

#if defined HDZGOGGLE
#define FW_PREFIX "HDZERO_GOGGLE"
#elif defined HDZBOXPRO
#define FW_PREFIX "HDZERO_BOXPRO"
#elif defined HDZGOGGLE2
#define FW_PREFIX "HDZERO_GOGGLE2"
#endif

#define STATUS_FILE "/tmp/lumen_update/status"

enum {
    ROW_CHECK = 0,
    ROW_DOWNLOAD,
    ROW_BACK,
    ROW_NOTE,

    ROW_COUNT
};

static lv_coord_t col_dsc[] = {UI_ANALOG_RSSI_COLS};
static lv_coord_t row_dsc[] = {UI_ANALOG_RSSI_ROWS};

static lv_obj_t *check_label;
static lv_obj_t *download_label;
static lv_obj_t *note;
static lv_timer_t *poll_timer;
static atomic_bool busy = false;

// The status file as key=value lines.
typedef struct {
    char state[16], msg[96], repo[64], tag[48], name[96];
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
        else if (!strcmp(line, "repo"))
            snprintf(s->repo, sizeof(s->repo), "%s", v);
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

static void current_version(char *out, size_t size) {
    snprintf(out, size, "unknown");
    FILE *f = fopen("/mnt/app/version", "r");
    if (f) {
        if (fgets(out, (int)size, f))
            out[strcspn(out, "\r\n")] = '\0';
        fclose(f);
    }
}

static void *run_script(void *arg) {
    char *cmd = arg;
    system(cmd); // the script reports through STATUS_FILE
    free(cmd);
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

static void refresh(void) {
    static char buf[600];
    char ver[40];
    gh_status_t s;
    read_status(&s);
    current_version(ver, sizeof(ver));

    char line[200] = "";
    if (!strcmp(s.state, "checking")) {
        snprintf(line, sizeof(line), "#FFD60A Checking %s...#", s.repo);
    } else if (!strcmp(s.state, "ready")) {
        snprintf(line, sizeof(line), "Latest release: #30D158 %s#\nFile: %s (%.1f MB)%s",
                 s.tag, s.name, s.size / 1048576.0, s.have ? "\nAlready on the SD card." : "");
    } else if (!strcmp(s.state, "downloading")) {
        char part[160];
        struct stat st;
        snprintf(part, sizeof(part), "%s/%s.part", path_extsd(), s.name);
        long const got = stat(part, &st) == 0 ? (long)st.st_size : 0;
        int const pct = s.size > 0 ? (int)(got * 100 / s.size) : 0;
        snprintf(line, sizeof(line), "#FFD60A Downloading %s: %d%%#", s.name, pct);
    } else if (!strcmp(s.state, "done")) {
        snprintf(line, sizeof(line),
                 "#30D158 Saved %s to the SD card.#\nTo install it, open Updates and choose Update Goggle.", s.name);
    } else if (!strcmp(s.state, "error")) {
        snprintf(line, sizeof(line), "#FF453A %s#", s.msg);
    }

    char have[64] = "";
    if (strcmp(ver, "unknown"))
        snprintf(have, sizeof(have), "This goggle runs %s.\n", ver);
    snprintf(buf, sizeof(buf),
             "%s%s%s"
             "Needs Wi-Fi with internet access, such as a phone hotspot. "
             "Releases come from WrathPak/hdzero-goggle; put another owner/name in lumen/update.txt on the SD card to use a different one.",
             have, line, line[0] ? "\n\n" : "");
    lv_label_set_text(note, buf);
}

static void poll_cb(lv_timer_t *t) {
    (void)t;
    refresh();
}

static lv_obj_t *page_gh_update_create(lv_obj_t *parent, panel_arr_t *arr) {
    char buf[64];
    lv_obj_t *page = lv_menu_page_create(parent, NULL);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(page, UI_PAGE_VIEW_SIZE);
    lv_obj_add_style(page, &style_subpage, LV_PART_MAIN);

    lv_obj_t *section = lv_menu_section_create(page);
    lv_obj_add_style(section, &style_submenu, LV_PART_MAIN);
    lv_obj_set_size(section, UI_PAGE_VIEW_SIZE);

    snprintf(buf, sizeof(buf), "%s:", _lang("GitHub Update"));
    create_text(NULL, section, false, buf, LV_MENU_ITEM_BUILDER_VARIANT_2);

    lv_obj_t *cont = lv_obj_create(section);
    lv_obj_set_size(cont, UI_PAGE_VIEW_SIZE);
    lv_obj_set_pos(cont, 0, 0);
    lv_obj_set_layout(cont, LV_LAYOUT_GRID);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_style(cont, &style_context, LV_PART_MAIN);
    lv_obj_set_style_grid_column_dsc_array(cont, col_dsc, 0);
    lv_obj_set_style_grid_row_dsc_array(cont, row_dsc, 0);

    create_select_item(arr, cont);

    check_label = create_label_item(cont, _lang("Check GitHub for Updates"), 1, ROW_CHECK, 3);
    download_label = create_label_item(cont, _lang("Download to SD Card"), 1, ROW_DOWNLOAD, 3);
    snprintf(buf, sizeof(buf), "< %s", _lang("Back"));
    create_label_item(cont, buf, 1, ROW_BACK, 1);

    note = lv_label_create(cont);
    lv_obj_set_style_text_font(note, UI_PAGE_LABEL_FONT, 0);
    lv_obj_set_style_text_color(note, lv_color_hex(TEXT_COLOR_DEFAULT), 0);
    lv_obj_set_style_pad_top(note, UI_PAGE_TEXT_PAD, 0);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    lv_label_set_recolor(note, true);
    lv_obj_set_grid_cell(note, LV_GRID_ALIGN_STRETCH, 1, 5, LV_GRID_ALIGN_START, ROW_NOTE, 5);
    lv_obj_clear_flag(arr->panel[ROW_NOTE], FLAG_SELECTABLE);
    return page;
}

static void page_gh_update_enter(void) {
    refresh();
    if (poll_timer == NULL)
        poll_timer = lv_timer_create(poll_cb, 500, NULL);
}

static void page_gh_update_exit(void) {
    // A download keeps going in the background; the page shows it on return.
    if (poll_timer) {
        lv_timer_del(poll_timer);
        poll_timer = NULL;
    }
}

static void page_gh_update_on_click(uint8_t key, int sel) {
    (void)key;
    if (sel == ROW_CHECK) {
        start("check");
    } else if (sel == ROW_DOWNLOAD) {
        gh_status_t s;
        read_status(&s);
        if (!strcmp(s.state, "ready"))
            start("download");
        else if (!strcmp(s.state, "error") || s.state[0] == '\0')
            start("check"); // nothing found yet: look first
    }
    refresh();
}

page_pack_t pp_gh_update = {
    .p_arr = {
        .cur = 0,
        .max = ROW_BACK + 1,
    },
    .name = "GitHub Update",
    .create = page_gh_update_create,
    .enter = page_gh_update_enter,
    .exit = page_gh_update_exit,
    .on_created = NULL,
    .on_update = NULL,
    .on_roller = NULL,
    .on_click = page_gh_update_on_click,
    .on_right_button = NULL,
};
