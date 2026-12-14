#pragma once

// Spotter view: the goggles' live picture on a phone.
//
// The recorder's second (live) encoder makes H.264 at 720p30 whenever a reader
// is connected to the shared-memory ring it writes (the same ring the RTSP
// server uses). This reads that ring and sends whole frames over HTTP on port
// SPOTTER_PORT to one phone at a time; the phone page packs them into
// fragmented MP4 for the browser's video player.
//
// Wire format after the HTTP header, per frame:
//   u32 length (big endian), u32 milliseconds, u8 type (1 I, 2 P, 4 SPS/PPS),
//   then the H.264 data as the encoder made it.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SPOTTER_PORT      8081
#define SPOTTER_FRAME_MAX (512 * 1024)

// The ring's chunk positions within a frame.
enum { SPOT_BEGIN = 0, SPOT_MIDDLE = 1, SPOT_END = 2, SPOT_BEG_END = 3 };

// Puts frames back together from the ring's chunks.
typedef struct {
    uint8_t *buf;
    size_t size, len;
    bool open; // inside a frame
    uint8_t type;
    uint32_t ms;
} spot_asm_t;

// Adds one chunk; returns true when it completes a frame (buf/len/type/ms).
// A chunk out of order (a middle without a begin) drops the partial frame.
bool spot_asm_add(spot_asm_t *a, uint8_t buff_type, uint8_t frame_type, uint32_t ms,
                  const uint8_t *data, size_t n);

// The 9-byte header sent before each frame.
void spot_frame_header(uint8_t out[9], uint32_t len, uint32_t ms, uint8_t type);

#ifndef SPOTTER_NO_DEVICE
// Starts the server thread (port SPOTTER_PORT).
void spotter_start(void);
// True while a phone is watching.
bool spotter_watching(void);
#endif

#ifdef __cplusplus
}
#endif
