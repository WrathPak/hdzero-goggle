#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "ui/ui_main_menu.h"

extern page_pack_t pp_wifi;

extern void page_wifi_get_statusbar_text(char *buffer, int size);
void page_wifi_flying_tick(void);
// Starts Wi-Fi from the saved settings straight after the menu is built, so
// it doesn't wait for the video bring-up and SD card check.
void page_wifi_early_start(void);

#ifdef __cplusplus
}
#endif
