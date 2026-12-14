#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "core/settings.h"

void ui_osd_element_pos_init(void);
void ui_osd_element_pos_update();
void ui_osd_element_pos_on_enter();
void ui_osd_element_pos_cancel_and_hide();
int ui_osd_element_pos_handle_input(int key);

// The element's name in setting.ini ("flight_timer"), NULL past the end.
const char *osd_element_ini_name(int idx);
// The elements this goggle offers for placing, in menu order; returns how many.
int osd_element_menu_list(int out[OSD_GOGGLE_NUM]);

#ifdef __cplusplus
}
#endif
