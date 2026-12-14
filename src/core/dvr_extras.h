#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DVR_LOGO_DIR      "lumen/logos" // on the SD card
#define DVR_LOGO_NAME_MAX 64
#define DVR_LOGO_LIST_MAX 16

// Starts the background work: keeping the pilot logo file the recorder reads in
// step with the settings and the SD card. Call once from the UI thread.
void dvr_extras_init(void);

// Fills names with the PNG logos on the SD card, sorted. Returns the count.
int dvr_logo_list(char names[][DVR_LOGO_NAME_MAX], int max);

// Rebuilds the logo file now, instead of on the next check.
void dvr_logo_refresh(void);

// Free space and recording time left on the card, as one line of text.
// Returns false when there is no card.
bool dvr_sd_summary(char *buf, size_t size);

// Deletes every clip that is not a favourite and has no star marks.
// Returns the number deleted, or -1 when it cannot run now (recording, no card).
int dvr_delete_unmarked(void);

// Starts or stops the phone download web server to match Wi-Fi and the setting.
void dvr_web_apply(void);

// The address a phone should open, or NULL when the server is not reachable.
const char *dvr_web_address(void);

#ifdef __cplusplus
}
#endif
