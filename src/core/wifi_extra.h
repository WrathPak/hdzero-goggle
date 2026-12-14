#pragma once

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

// Backup Wi-Fi networks, read from lumen/wifi.txt on the SD card: one per
// line as "network name,password". The goggles try the network saved in the
// menu first, then these in order, so a phone hotspot can be the fallback.
#define WIFI_EXTRA_FILE "lumen/wifi.txt"
#define WIFI_EXTRA_MAX  8

// Writes wpa_supplicant network blocks for each valid line of in. Returns the
// number written. Lines starting with # and blank lines are skipped.
int wifi_extra_convert(FILE *in, FILE *out);

// wifi_extra_convert() on the SD card file, if there is one.
int wifi_extra_networks_write(FILE *out);

#ifdef __cplusplus
}
#endif
