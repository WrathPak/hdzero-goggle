#pragma once

// Pure helpers for the Spectrum page, kept free of LVGL and drivers so the
// host tests can check them.

#include <stdint.h>

#define SPECTRUM_MIN_MHZ  5300
#define SPECTRUM_MAX_MHZ  5950
#define SPECTRUM_STEP_MHZ 10
#define SPECTRUM_POINTS   ((SPECTRUM_MAX_MHZ - SPECTRUM_MIN_MHZ) / SPECTRUM_STEP_MHZ + 1)

// RTC6715 synthesizer register for a receive frequency: the LO sits 479 MHz
// below, and LO = 2 * (N * 32 + A) MHz with an 8 MHz crystal and R = 8. Gives
// the same values as the driver's 48-channel table.
static inline uint32_t spectrum_rtc6715_reg(uint16_t mhz) {
    uint32_t const na = (uint32_t)(mhz - 479) / 2;
    return ((na / 32) << 7) | (na % 32);
}

static inline uint16_t spectrum_point_mhz(int i) {
    return (uint16_t)(SPECTRUM_MIN_MHZ + i * SPECTRUM_STEP_MHZ);
}

// 0..100 from the receiver's RSSI voltage, using the Analog RSSI calibration
// when it is valid, else the default 1600-2100 mV span.
static inline uint8_t spectrum_strength(int mv, int cal_min, int cal_max) {
    if (cal_max <= cal_min) {
        cal_min = 1600;
        cal_max = 2100;
    }
    if (mv <= cal_min)
        return 0;
    if (mv >= cal_max)
        return 100;
    return (uint8_t)((mv - cal_min) * 100 / (cal_max - cal_min));
}

// Occupancy of a video channel: the strongest point within +-half_bw MHz.
static inline uint8_t spectrum_channel_level(const uint8_t *level, uint16_t mhz, int half_bw) {
    uint8_t best = 0;
    for (int i = 0; i < SPECTRUM_POINTS; i++) {
        int const d = (int)spectrum_point_mhz(i) - (int)mhz;
        if (d >= -half_bw && d <= half_bw && level[i] > best)
            best = level[i];
    }
    return best;
}
