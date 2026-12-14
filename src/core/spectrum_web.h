#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Starts the thread that sweeps the band for the phone page while it asks
// (Box Pro and Goggle 2, which have the analog receiver; nothing elsewhere).
void spectrum_web_start(void);

// The goggles' own Spectrum page is open (it owns the receiver meanwhile).
void spectrum_web_goggle_page(bool open);

#ifdef __cplusplus
}
#endif
