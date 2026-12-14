/* Host tests for the Lumen pilot logo file format and backup Wi-Fi parser. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "record/logo_file.h"
#include "core/wifi_extra.h"

static int failures = 0;
#define CHECK(c)                                                          \
    do {                                                                  \
        if (!(c)) {                                                       \
            fprintf(stderr, "%s:%d: FAIL %s\n", __FILE__, __LINE__, #c); \
            failures++;                                                   \
        }                                                                 \
    } while (0)

static void test_fit(void) {
    uint32_t w, h;
    logo_fit(960, 311, 240, 144, &w, &h);
    CHECK(w == 240 && h == 77);
    logo_fit(100, 400, 240, 144, &w, &h); // tall: height limits
    CHECK(h == 144 && w == 36);
    logo_fit(50, 20, 240, 144, &w, &h); // never enlarges
    CHECK(w == 50 && h == 20);
    logo_fit(0, 20, 240, 144, &w, &h);
    CHECK(w == 0 && h == 0);
    CHECK(logo_align_up(77) == 80 && logo_align_up(80) == 80 && logo_align_up(1) == 16);
}

static void test_scale(void) {
    // 4x2 source: left half opaque red, right half transparent; scaled to 2x1.
    uint8_t src[4 * 2 * 4];
    for (int y = 0; y < 2; y++)
        for (int x = 0; x < 4; x++) {
            uint8_t *p = src + (y * 4 + x) * 4;
            p[0] = 255, p[1] = 0, p[2] = 0, p[3] = x < 2 ? 255 : 0;
        }
    uint32_t out[16 * 16];
    logo_scale(src, 4, 2, out, 2, 1, 16, 16);
    // Centred: offset (7, 7).
    CHECK(out[7 * 16 + 7] == 0xFFFF0000u);
    CHECK(out[7 * 16 + 8] == 0);
    CHECK(out[0] == 0);

    // A half-transparent edge keeps its colour instead of darkening.
    uint8_t edge[2 * 4] = {200, 100, 50, 255, 0, 0, 0, 0};
    uint32_t one[16 * 16];
    logo_scale(edge, 2, 1, one, 1, 1, 16, 16);
    uint32_t const px = one[7 * 16 + 7];
    CHECK((px >> 24) == 128);
    CHECK(((px >> 16) & 0xFF) == 200 && ((px >> 8) & 0xFF) == 100 && (px & 0xFF) == 50);
}

static void test_position(void) {
    int x, y;
    logo_position(1280, 720, 240, 80, LOGO_CORNER_BOTTOM_RIGHT, &x, &y);
    CHECK(x % 16 == 0 && y % 16 == 0);
    CHECK(x + 240 <= 1280 - 16 && y + 80 <= 720 - 16);
    CHECK(x > 900 && y > 560);
    logo_position(1280, 720, 240, 80, LOGO_CORNER_TOP_LEFT, &x, &y);
    CHECK(x == 32 && y == 32);
    logo_position(1920, 1080, 320, 112, LOGO_CORNER_TOP_RIGHT, &x, &y);
    CHECK(y == 48 && x % 16 == 0 && x + 320 <= 1920);
    logo_position(100, 100, 320, 112, LOGO_CORNER_BOTTOM_RIGHT, &x, &y);
    CHECK(x == 0 && y == 0); // clamped, never negative
}

static void test_file(void) {
    const char *path = "lumen_logo_test.bin";
    uint32_t px[32 * 16];
    for (int i = 0; i < 32 * 16; i++)
        px[i] = 0xFF000000u | (uint32_t)i;
    CHECK(logo_file_write(path, px, 32, 16, LOGO_CORNER_TOP_RIGHT) == 0);
    logo_header_t hdr;
    uint32_t *back = logo_file_read(path, &hdr);
    CHECK(back != NULL);
    if (back) {
        CHECK(hdr.width == 32 && hdr.height == 16 && hdr.corner == LOGO_CORNER_TOP_RIGHT);
        CHECK(memcmp(back, px, sizeof(px)) == 0);
        free(back);
    }

    // Unaligned or corrupt files are refused.
    CHECK(logo_file_write(path, px, 30, 16, 0) == 0);
    CHECK(logo_file_read(path, &hdr) == NULL);
    FILE *fp = fopen(path, "wb");
    fputs("not a logo", fp);
    fclose(fp);
    CHECK(logo_file_read(path, &hdr) == NULL);
    // Truncated pixels are refused.
    CHECK(logo_file_write(path, px, 32, 16, 0) == 0);
    fp = fopen(path, "r+b");
    fseek(fp, 0, SEEK_END);
    long const size = ftell(fp);
    fclose(fp);
    CHECK(truncate(path, size - 4) == 0);
    CHECK(logo_file_read(path, &hdr) == NULL);
    remove(path);
    CHECK(logo_file_read(path, &hdr) == NULL); // missing
}

static void test_wifi(void) {
    const char *text =
        "\xEF\xBB\xBF# backup networks\n"
        "Brett's iPhone, hotspotpass\r\n"
        "\n"
        "Cafe Free,\n"
        "short,1234\n"
        "Bad\"quote,password\"x\n"
        "Home, pass,with,commas\n"
        "123456789012345678901234567890123,toolongname\n";
    FILE *in = fmemopen((void *)text, strlen(text), "r");
    char out[2048] = "";
    FILE *o = fmemopen(out, sizeof(out), "w");
    int const n = wifi_extra_convert(in, o);
    fclose(o);
    fclose(in);
    CHECK(n == 3);
    // "Brett's iPhone" in hex, with the passphrase as-is.
    CHECK(strstr(out, "ssid=42726574742773206950686f6e65\npsk=\"hotspotpass\"\npriority=90") != NULL);
    CHECK(strstr(out, "ssid=436166652046726565\nkey_mgmt=NONE\npriority=89") != NULL);
    CHECK(strstr(out, "psk=\"pass,with,commas\"\npriority=88") != NULL);
    CHECK(strstr(out, "short") == NULL && strstr(out, "1234\"") == NULL);
}

int main(void) {
    test_fit();
    test_scale();
    test_position();
    test_file();
    test_wifi();
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("lumen: all tests passed\n");
    return 0;
}
