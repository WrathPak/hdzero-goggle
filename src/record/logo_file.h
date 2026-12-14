/* Pilot logo hand-off between the goggles app and the recorder.
 *
 * The app decodes the PNG the pilot picked, scales it and writes it here as
 * raw ARGB8888; the recorder reads it when a recording starts and lays it over
 * the encoded video only, so the pilot never sees it in the goggles.
 *
 * Header-only and libc-only on purpose: both programs include it, and the
 * host tests in test/lumen compile it directly. */
#ifndef LOGO_FILE_H
#define LOGO_FILE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOGO_FILE      "/tmp/lumen_logo.bin"
#define LOGO_MAGIC     0x4F474C4CU /* "LLGO" */
#define LOGO_ALIGN     16          /* encoder overlays want 16-pixel steps */
#define LOGO_MAX_W     640
#define LOGO_MAX_H     368

enum {
    LOGO_CORNER_TOP_LEFT = 0,
    LOGO_CORNER_TOP_RIGHT,
    LOGO_CORNER_BOTTOM_LEFT,
    LOGO_CORNER_BOTTOM_RIGHT,
    LOGO_CORNER_COUNT
};

enum {
    LOGO_SIZE_SMALL = 0,
    LOGO_SIZE_MEDIUM,
    LOGO_SIZE_LARGE,
    LOGO_SIZE_COUNT
};

typedef struct {
    uint32_t magic;
    uint32_t width;  /* canvas size, multiples of LOGO_ALIGN */
    uint32_t height;
    uint32_t corner;
} logo_header_t;

static inline uint32_t logo_align_up(uint32_t v) {
    return (v + LOGO_ALIGN - 1) / LOGO_ALIGN * LOGO_ALIGN;
}

/* Largest box the logo may fill, for a 1280-wide recording. */
static inline void logo_size_box(int size, uint32_t *max_w, uint32_t *max_h) {
    static const uint32_t w[LOGO_SIZE_COUNT] = {160, 240, 320};
    static const uint32_t h[LOGO_SIZE_COUNT] = {96, 144, 192};
    if (size < 0 || size >= LOGO_SIZE_COUNT)
        size = LOGO_SIZE_MEDIUM;
    *max_w = w[size];
    *max_h = h[size];
}

/* Fits w x h inside max_w x max_h keeping its shape. Never enlarges. */
static inline void logo_fit(uint32_t w, uint32_t h, uint32_t max_w, uint32_t max_h,
                            uint32_t *out_w, uint32_t *out_h) {
    if (w == 0 || h == 0) {
        *out_w = *out_h = 0;
        return;
    }
    uint64_t ow = w, oh = h;
    if (ow > max_w) {
        oh = oh * max_w / ow;
        ow = max_w;
    }
    if (oh > max_h) {
        ow = ow * max_h / oh;
        oh = max_h;
    }
    *out_w = ow ? (uint32_t)ow : 1;
    *out_h = oh ? (uint32_t)oh : 1;
}

/* Scales straight-alpha RGBA bytes into ARGB8888 words with an area average,
 * centred on a transparent canvas of canvas_w x canvas_h. Colours are weighted
 * by alpha so the edges of a logo cut out of black do not turn dark. */
static inline void logo_scale(const uint8_t *rgba, uint32_t w, uint32_t h,
                              uint32_t *argb, uint32_t out_w, uint32_t out_h,
                              uint32_t canvas_w, uint32_t canvas_h) {
    memset(argb, 0, (size_t)canvas_w * canvas_h * sizeof(uint32_t));
    uint32_t const off_x = (canvas_w - out_w) / 2;
    uint32_t const off_y = (canvas_h - out_h) / 2;

    for (uint32_t oy = 0; oy < out_h; oy++) {
        uint32_t const y0 = (uint32_t)((uint64_t)oy * h / out_h);
        uint32_t y1 = (uint32_t)((uint64_t)(oy + 1) * h / out_h);
        if (y1 <= y0)
            y1 = y0 + 1;
        for (uint32_t ox = 0; ox < out_w; ox++) {
            uint32_t const x0 = (uint32_t)((uint64_t)ox * w / out_w);
            uint32_t x1 = (uint32_t)((uint64_t)(ox + 1) * w / out_w);
            if (x1 <= x0)
                x1 = x0 + 1;

            uint64_t sa = 0, sr = 0, sg = 0, sb = 0, n = 0;
            for (uint32_t y = y0; y < y1; y++) {
                const uint8_t *p = rgba + ((size_t)y * w + x0) * 4;
                for (uint32_t x = x0; x < x1; x++, p += 4) {
                    sr += (uint64_t)p[0] * p[3];
                    sg += (uint64_t)p[1] * p[3];
                    sb += (uint64_t)p[2] * p[3];
                    sa += p[3];
                    n++;
                }
            }
            uint32_t px = 0;
            if (sa > 0) {
                uint32_t const a = (uint32_t)((sa + n / 2) / n);
                uint32_t const r = (uint32_t)(sr / sa);
                uint32_t const g = (uint32_t)(sg / sa);
                uint32_t const b = (uint32_t)(sb / sa);
                px = (a << 24) | (r << 16) | (g << 8) | b;
            }
            argb[(size_t)(oy + off_y) * canvas_w + ox + off_x] = px;
        }
    }
}

/* Where the canvas goes in a frame_w x frame_h recording: a margin of about
 * 1/24 of the height from the chosen corner, on 16-pixel steps. */
static inline void logo_position(uint32_t frame_w, uint32_t frame_h,
                                 uint32_t logo_w, uint32_t logo_h, uint32_t corner,
                                 int *x, int *y) {
    int const margin = (int)((frame_h / 24 + LOGO_ALIGN / 2) / LOGO_ALIGN * LOGO_ALIGN);
    int const right = ((int)frame_w - (int)logo_w - margin) / LOGO_ALIGN * LOGO_ALIGN;
    int const bottom = ((int)frame_h - (int)logo_h - margin) / LOGO_ALIGN * LOGO_ALIGN;
    bool const is_right = (corner == LOGO_CORNER_TOP_RIGHT || corner == LOGO_CORNER_BOTTOM_RIGHT);
    bool const is_bottom = (corner == LOGO_CORNER_BOTTOM_LEFT || corner == LOGO_CORNER_BOTTOM_RIGHT);
    *x = is_right ? right : margin;
    *y = is_bottom ? bottom : margin;
    if (*x < 0)
        *x = 0;
    if (*y < 0)
        *y = 0;
}

/* Writes atomically: a recording that starts mid-write sees the old file or
 * none, never half of the new one. */
static inline int logo_file_write(const char *path, const uint32_t *argb,
                                  uint32_t w, uint32_t h, uint32_t corner) {
    char tmp[256];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp))
        return -1;
    FILE *fp = fopen(tmp, "wb");
    if (fp == NULL)
        return -1;
    logo_header_t const hdr = {LOGO_MAGIC, w, h, corner};
    size_t const count = (size_t)w * h;
    bool ok = fwrite(&hdr, sizeof(hdr), 1, fp) == 1 &&
              fwrite(argb, sizeof(uint32_t), count, fp) == count;
    ok = (fclose(fp) == 0) && ok;
    if (!ok || rename(tmp, path) != 0) {
        remove(tmp);
        return -1;
    }
    return 0;
}

/* Returns malloc'd pixels, or NULL when there is no usable logo. */
static inline uint32_t *logo_file_read(const char *path, logo_header_t *hdr) {
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return NULL;
    uint32_t *px = NULL;
    if (fread(hdr, sizeof(*hdr), 1, fp) == 1 && hdr->magic == LOGO_MAGIC &&
        hdr->width >= LOGO_ALIGN && hdr->height >= LOGO_ALIGN &&
        hdr->width <= LOGO_MAX_W && hdr->height <= LOGO_MAX_H &&
        hdr->width % LOGO_ALIGN == 0 && hdr->height % LOGO_ALIGN == 0 &&
        hdr->corner < LOGO_CORNER_COUNT) {
        size_t const count = (size_t)hdr->width * hdr->height;
        px = (uint32_t *)malloc(count * sizeof(uint32_t));
        if (px && fread(px, sizeof(uint32_t), count, fp) != count) {
            free(px);
            px = NULL;
        }
    }
    fclose(fp);
    return px;
}

#endif /* LOGO_FILE_H */
