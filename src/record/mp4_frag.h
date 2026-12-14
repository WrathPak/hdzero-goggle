#pragma once

#include <string.h>

// MP4 clips are written as a series of self-contained one-second fragments
// (fragmented MP4) instead of one index written at the very end. A clip cut off
// by a battery pull or a crash then still plays up to its last fragment on the
// card, the same as a TS clip, while staying a normal .mp4 that phones, the
// goggles' own player and editors open directly.
#define MP4_FRAG_MOVFLAGS "+frag_keyframe+empty_moov+default_base_moof"
#define MP4_FRAG_DURATION "1000000" // microseconds: also cut long GOPs

// Whether a muxer name (AVOutputFormat.name, e.g. "mov,mp4,m4a,3gp,3g2,mj2"
// or "mp4") is one of the MP4/MOV family that takes the options above.
static inline int mp4_frag_applies(const char *muxer) {
    return muxer && (strstr(muxer, "mp4") || strstr(muxer, "mov"));
}
