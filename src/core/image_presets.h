#pragma once

// Image presets: one tap for the light you're flying in. Each is an offset
// from this goggle model's default picture (the defaults differ between Box
// Pro and the Goggles), clamped to the settings' ranges.

#include <stdint.h>

#define IMAGE_PRESET_COUNT 4 // Normal, Sunny, Overcast, Dusk

#define IMAGE_BRIGHTNESS_MAX 78
#define IMAGE_SATURATION_MAX 47
#define IMAGE_CONTRAST_MAX   47

static inline uint8_t image_preset_clamp(int v, int hi) {
    return (uint8_t)(v < 0 ? 0 : v > hi ? hi : v);
}

// From the defaults (def_*) to preset p's values.
static inline void image_preset_values(int p, int def_b, int def_s, int def_c,
                                       uint8_t *b, uint8_t *s, uint8_t *c) {
    static const int8_t delta[IMAGE_PRESET_COUNT][3] = {
        {0, 0, 0},    // Normal
        {-6, 6, 6},   // Sunny: tame the glare, bring back colour and punch
        {4, 8, 8},    // Overcast: lift a flat grey picture
        {14, -4, -4}, // Dusk: brighter shadows, softer so noise shows less
    };
    if (p < 0 || p >= IMAGE_PRESET_COUNT)
        p = 0;
    *b = image_preset_clamp(def_b + delta[p][0], IMAGE_BRIGHTNESS_MAX);
    *s = image_preset_clamp(def_s + delta[p][1], IMAGE_SATURATION_MAX);
    *c = image_preset_clamp(def_c + delta[p][2], IMAGE_CONTRAST_MAX);
}
