#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Settings from the phone page. The page's CGI (www/cgi-bin/goggle) drops a
// one-line "key=value" request into WEB_CTL_DIR; a thread here applies it with
// the same code the menus use, writes the result back, and keeps a JSON
// snapshot of the current settings there for the page to show. The thread
// also logs flights (core/flight_log.c).
#define WEB_CTL_DIR "/tmp/lumen_web"

// Bumped after each change from the phone; menu pages compare it on entry
// and redraw their values when it moved.
extern volatile uint32_t g_web_settings_gen;

void web_ctl_start(void);

// Applies one request. Returns 0 and sets *msg to "ok", or -1 with a reason.
// Must not hold lvgl_mutex: it takes it as needed.
int web_ctl_apply(const char *key, const char *value, const char **msg);

#ifdef __cplusplus
}
#endif
