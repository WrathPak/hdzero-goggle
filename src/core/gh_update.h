#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Fetching firmware from the GitHub releases to the SD card, for the
// "Get from GitHub" row of the Updates page. script/gh_update.sh does the
// work on its own thread; these read its status file. Nothing is flashed.

// Press: looks for the latest release, or downloads the file it found.
void gh_update_press(void);

// The row's text for the current state (LVGL recolor markup). Returns true the
// first time it sees a finished download, so the page can rescan the SD card.
bool gh_update_label(char *buf, size_t size);

// Looks for a newer release quietly, about a minute after Wi-Fi (station
// mode) comes up and every 6 hours after. Call often; it may block for the
// few seconds the check takes, so not from the UI thread.
void gh_update_auto_tick(void);
// True, with its tag, when that check found a newer release than this one.
bool gh_update_available(char *tag, size_t size);

#ifdef __cplusplus
}
#endif
