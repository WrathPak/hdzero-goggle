/* Host tests for the Lumen pilot logo file format and backup Wi-Fi parser. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "record/logo_file.h"
#include "core/wifi_extra.h"
#include "core/mdns.h"
#include "ui/spectrum_calc.h"
#include "core/flight_log.h"
#include "record/rolling.h"
#include "core/battery_eta.h"
#include "core/version_cmp.h"
#include "core/recent_channels.h"
#include "core/quad_profile.h"
#include "core/spotter.h"
#include "core/image_presets.h"
#include <time.h>

#include <arpa/inet.h>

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

static size_t make_query(uint8_t *q, uint16_t id, const char *labels, uint16_t type, uint16_t cls) {
    // labels like "\x05Lumen\x05local"
    uint8_t *p = q;
    *p++ = id >> 8, *p++ = id & 0xFF;
    *p++ = 0, *p++ = 0;    // standard query
    *p++ = 0, *p++ = 1;    // one question
    memset(p, 0, 6), p += 6;
    size_t const l = strlen(labels) + 1;
    memcpy(p, labels, l), p += l;
    *p++ = type >> 8, *p++ = type & 0xFF;
    *p++ = cls >> 8, *p++ = cls & 0xFF;
    return (size_t)(p - q);
}

static void test_mdns(void) {
    uint8_t q[128], r[512];
    uint32_t const ip = htonl(0xC0A80428); // 192.168.4.40

    // Multicast query, mixed case, QU bit set: answered to the group, ID 0, no question.
    size_t n = make_query(q, 0x1234, "\x05LuMeN\x05local", 1, 0x8001);
    size_t len = mdns_build_reply(q, n, MDNS_HOST, ip, 0, r, sizeof(r));
    CHECK(len == 12 + 13 + 10 + 4);
    CHECK(r[0] == 0 && r[1] == 0 && r[2] == 0x84 && r[5] == 0 && r[7] == 1);
    CHECK(memcmp(r + 12, "\x05lumen\x05local\x00", 13) == 0);
    CHECK(r[25] == 0 && r[26] == 1 && r[27] == 0x80 && r[28] == 1); // A, cache-flush IN
    CHECK(memcmp(r + len - 4, &ip, 4) == 0);

    // One-shot (legacy) query: echoes the ID and the question.
    len = mdns_build_reply(q, n, MDNS_HOST, ip, 1, r, sizeof(r));
    CHECK(len == 12 + 17 + 13 + 10 + 4);
    CHECK(r[0] == 0x12 && r[1] == 0x34 && r[5] == 1 && r[7] == 1);

    // ANY is answered; AAAA, other names, and responses are not.
    n = make_query(q, 1, "\x05lumen\x05local", 255, 1);
    CHECK(mdns_build_reply(q, n, MDNS_HOST, ip, 0, r, sizeof(r)) > 0);
    n = make_query(q, 1, "\x05lumen\x05local", 28, 1);
    CHECK(mdns_build_reply(q, n, MDNS_HOST, ip, 0, r, sizeof(r)) == 0);
    n = make_query(q, 1, "\x06lumens\x05local", 1, 1);
    CHECK(mdns_build_reply(q, n, MDNS_HOST, ip, 0, r, sizeof(r)) == 0);
    n = make_query(q, 1, "\x05lumen\x05local", 1, 1);
    q[2] = 0x84;
    CHECK(mdns_build_reply(q, n, MDNS_HOST, ip, 0, r, sizeof(r)) == 0);

    // Malformed input never reads past the packet.
    n = make_query(q, 1, "\x05lumen\x05local", 1, 1);
    for (size_t cut = 0; cut < n; cut++)
        CHECK(mdns_build_reply(q, cut, MDNS_HOST, ip, 0, r, sizeof(r)) == 0);
    q[12] = 0xC0, q[13] = 12; // a name pointing at itself
    CHECK(mdns_build_reply(q, n, MDNS_HOST, ip, 0, r, sizeof(r)) == 0);
    q[12] = 0x3F;             // label longer than the packet
    CHECK(mdns_build_reply(q, n, MDNS_HOST, ip, 0, r, sizeof(r)) == 0);
}

static void test_spectrum(void) {
    // The driver's channel table (A, B, E, F, R, L) and those channels' frequencies.
    static const uint32_t tab[48] = {
        0x2a05, 0x299b, 0x2991, 0x2987, 0x291d, 0x2913, 0x2909, 0x289f,
        0x2903, 0x290c, 0x2916, 0x291f, 0x2989, 0x2992, 0x299c, 0x2a05,
        0x2895, 0x288b, 0x2881, 0x2817, 0x2a0f, 0x2a19, 0x2a83, 0x2a8d,
        0x2906, 0x2910, 0x291a, 0x2984, 0x298e, 0x2998, 0x2a02, 0x2a0c,
        0x281d, 0x2890, 0x2902, 0x2915, 0x2987, 0x299a, 0x2a0c, 0x2a1f,
        0x2609, 0x261c, 0x268e, 0x2701, 0x2713, 0x2786, 0x2798, 0x280b,
    };
    static const uint16_t mhz[48] = {
        5865, 5845, 5825, 5805, 5785, 5765, 5745, 5725,
        5733, 5752, 5771, 5790, 5809, 5828, 5847, 5866,
        5705, 5685, 5665, 5645, 5885, 5905, 5925, 5945,
        5740, 5760, 5780, 5800, 5820, 5840, 5860, 5880,
        5658, 5695, 5732, 5769, 5806, 5843, 5880, 5917,
        5361, 5399, 5435, 5473, 5509, 5547, 5583, 5621, // the driver tunes HDZero Low, not analog L
    };
    for (int i = 0; i < 48; i++) {
        // B8 (5866) is programmed as A1 (5865) in the table: 1 MHz apart, the
        // synthesizer's 2 MHz step. Allow that one step.
        uint32_t const r = spectrum_rtc6715_reg(mhz[i]);
        CHECK(r == tab[i] || (mhz[i] == 5866 && r == spectrum_rtc6715_reg(5865)));
    }
    CHECK(SPECTRUM_POINTS == 66);
    CHECK(spectrum_point_mhz(0) == 5300 && spectrum_point_mhz(SPECTRUM_POINTS - 1) == 5950);
    CHECK(spectrum_strength(300, 500, 1500) == 0);
    CHECK(spectrum_strength(1000, 500, 1500) == 50);
    CHECK(spectrum_strength(2000, 500, 1500) == 100);
    CHECK(spectrum_strength(1850, 0, 0) == 50); // no calibration: 1600-2100 mV
    uint8_t lv[SPECTRUM_POINTS] = {0};
    lv[(5660 - 5300) / 10] = 80;              // a transmitter near R1 (5658)
    CHECK(spectrum_channel_level(lv, 5658, 15) == 80);
    CHECK(spectrum_channel_level(lv, 5695, 15) == 0); // R2 is clear
}

static void test_flights(void) {
    setenv("TZ", "UTC", 1);
    tzset();
    char line[200];
    time_t const t = 1797260531; // 2026-12-14 15:02:11 UTC
    flight_log_format(line, sizeof(line), t, 183, "R1", "/mnt/extsd/DCIM/100HDZRO/hdz_012.mp4", "");
    CHECK(strcmp(line, "2026-12-14 15:02:11,183,R1,hdz_012.mp4\n") == 0);
    flight_log_format(line, sizeof(line), t, 7, "F,4\"", NULL, NULL); // separators dropped
    CHECK(strcmp(line, "2026-12-14 15:02:11,7,F4,\n") == 0);
    flight_log_format(line, sizeof(line), t, 95, "R3", "hdz_013.mp4", "5in, freestyle");
    CHECK(strcmp(line, "2026-12-14 15:02:11,95,R3,hdz_013.mp4,5in freestyle\n") == 0);

    FILE *f = tmpfile();
    fputs("2026-12-13 20:00:00,300,R2,a.mp4\n"
          "2026-12-14 15:02:11,183,R1,b.mp4\n"
          "garbage line\n"
          "2026-12-14 15:10:00,x,R1,c.mp4\n"
          "2026-12-14 15:20:00,-5,R1,c.mp4\n"
          "2026-12-14 16:00:00,240,L1,\n", f);
    rewind(f);
    flight_stats_t st;
    flight_log_sum(f, "2026-12-14", &st);
    CHECK(st.flights == 2 && st.seconds == 423 && st.longest == 240);
    CHECK(st.last_count == 2 && !strcmp(st.last[0], "16:00  4:00  L1") && !strcmp(st.last[1], "15:02  3:03  R1"));
    rewind(f);
    flight_log_sum(f, NULL, &st);
    CHECK(st.flights == 3 && st.seconds == 723 && st.longest == 300);
    fclose(f);
    // the quad's name when logged, newest five kept
    f = tmpfile();
    for (int i = 0; i < 6; i++)
        fprintf(f, "2026-12-14 1%d:00:00,%d,R3,x.mp4%s\n", i, 60 + i, i == 5 ? ",5in Freestyle" : "");
    fputs("2026-12-14 17:00:00,3725,F4,y.mp4,\n", f);
    rewind(f);
    flight_log_sum(f, "2026-12-14", &st);
    CHECK(st.flights == 7 && st.last_count == FLIGHT_LAST_MAX);
    CHECK(!strcmp(st.last[0], "17:00  1h 02m  F4"));
    CHECK(!strcmp(st.last[1], "15:00  1:05  5in Freestyle"));
    CHECK(!strcmp(st.last[4], "12:00  1:02  R3"));
    fclose(f);
    flight_log_sum(NULL, NULL, &st); // no log yet
    CHECK(st.flights == 0 && st.seconds == 0);
    CHECK(signal_score(0x00) == 100);
    CHECK(signal_score(0x10) == 100);
    CHECK(signal_score(0x58) == 50);
    CHECK(signal_score(0xA0) == 0);
    CHECK(signal_score(0xFF) == 0);
}

// Image presets: offsets from the model's defaults, kept in range.
static void test_image_presets(void) {
    uint8_t b, s, c;
    image_preset_values(0, 39, 47, 30, &b, &s, &c);
    CHECK(b == 39 && s == 47 && c == 30); // Normal is the default
    image_preset_values(1, 39, 47, 30, &b, &s, &c);
    CHECK(b == 33 && s == 47 && c == 36); // Box Pro saturation already at the top
    image_preset_values(1, 39, 28, 25, &b, &s, &c);
    CHECK(b == 33 && s == 34 && c == 31);
    image_preset_values(3, 70, 2, 2, &b, &s, &c);
    CHECK(b == 78 && s == 0 && c == 0); // clamped both ways
    image_preset_values(9, 39, 28, 25, &b, &s, &c);
    CHECK(b == 39 && s == 28 && c == 25); // unknown preset: Normal
}

// Spotter view: frames rebuilt from the recorder's ring chunks.
static void test_spotter(void) {
    uint8_t buf[8];
    spot_asm_t a = {.buf = buf, .size = sizeof(buf)};
    CHECK(spot_asm_add(&a, SPOT_BEG_END, 4, 10, (const uint8_t *)"ab", 2) && a.len == 2 && a.type == 4 && a.ms == 10);
    CHECK(!spot_asm_add(&a, SPOT_BEGIN, 1, 20, (const uint8_t *)"cd", 2));
    CHECK(!spot_asm_add(&a, SPOT_MIDDLE, 1, 20, (const uint8_t *)"ef", 2));
    CHECK(spot_asm_add(&a, SPOT_END, 1, 20, (const uint8_t *)"g", 1) && a.len == 5 && !memcmp(buf, "cdefg", 5) && a.type == 1);
    CHECK(!spot_asm_add(&a, SPOT_MIDDLE, 2, 30, (const uint8_t *)"x", 1)); // start missed
    CHECK(!spot_asm_add(&a, SPOT_END, 2, 30, (const uint8_t *)"y", 1));
    CHECK(!spot_asm_add(&a, SPOT_BEGIN, 2, 40, (const uint8_t *)"12345", 5));
    CHECK(!spot_asm_add(&a, SPOT_END, 2, 40, (const uint8_t *)"6789", 4)); // too big: dropped
    CHECK(spot_asm_add(&a, SPOT_BEG_END, 2, 50, (const uint8_t *)"ok", 2) && a.len == 2);
    uint8_t h[9];
    spot_frame_header(h, 0x01020304, 0x0A0B0C0D, 1);
    CHECK(h[0] == 1 && h[3] == 4 && h[4] == 0x0A && h[7] == 0x0D && h[8] == 1);
}

// Quad profiles: one ini line each.
static void test_quad_profiles(void) {
    char name[QUAD_NAME_LEN];
    quad_clean_name(name, sizeof(name), "  5\" Freestyle, \"rip\"\n ");
    CHECK(!strcmp(name, "5 Freestyle rip"));
    quad_clean_name(name, sizeof(name), "5in__Freestyle_");
    CHECK(!strcmp(name, "5in Freestyle"));
    quad_clean_name(name, sizeof(name), "a very long quad name that goes on");
    CHECK(strlen(name) == 20 && !strcmp(name, "a very long quad nam"));

    quad_profile_t q;
    CHECK(quad_parse("Whoop,h1.2,0,1,", &q));
    CHECK(!strcmp(q.name, "Whoop") && !q.ch.analog && q.ch.band == 1 && q.ch.ch == 2 && !q.osd && q.audio && !q.logo[0]);
    CHECK(quad_parse("Cine,a33,1,0,my logo, v2.png", &q));
    CHECK(q.ch.analog && q.ch.ch == 33 && q.osd && !q.audio && !strcmp(q.logo, "my logo, v2.png"));
    CHECK(quad_parse("Old,h0.4,1,1", &q) && !q.logo[0]); // no logo field
    CHECK(!quad_parse("NoChan,x,1,1,", &q));
    CHECK(!quad_parse(",h0.1,1,1,", &q)); // no name
    CHECK(!quad_parse("Bad,h0.1,2,1,", &q));
    CHECK(!quad_parse("Short,h0.1", &q));

    char line[160];
    quad_parse("Cine,a33,1,0,my logo, v2.png", &q);
    quad_format(&q, line, sizeof(line));
    CHECK(!strcmp(line, "Cine,a33,1,0,my logo, v2.png"));
    quad_profile_t back;
    CHECK(quad_parse(line, &back) && !memcmp(&back.ch, &q.ch, sizeof(q.ch)) && !strcmp(back.logo, q.logo));
}

// Recent channels: newest first, no repeats, five at most.
static void test_recent_channels(void) {
    recent_channel_t c;
    CHECK(recent_parse("h0.3", &c) && !c.analog && c.band == 0 && c.ch == 3);
    CHECK(recent_parse("h1.8", &c) && c.band == 1 && c.ch == 8);
    CHECK(recent_parse("a12", &c) && c.analog && c.ch == 12);
    CHECK(!recent_parse("h1.9", &c));  // low band has 8
    CHECK(!recent_parse("h0.13", &c));
    CHECK(!recent_parse("a49", &c));
    CHECK(!recent_parse("h0.3x", &c));
    CHECK(!recent_parse("", &c));

    recent_list_t l;
    recent_load(&l, "h0.3,a12,bogus,h0.3,h1.1");
    CHECK(l.count == 3); // bad and repeated codes dropped
    char csv[64];
    recent_save(&l, csv, sizeof(csv));
    CHECK(!strcmp(csv, "h0.3,a12,h1.1"));

    recent_parse("a12", &c);
    CHECK(recent_push(&l, &c)); // moves to the front
    recent_save(&l, csv, sizeof(csv));
    CHECK(!strcmp(csv, "a12,h0.3,h1.1"));
    CHECK(!recent_push(&l, &c)); // already newest

    const char *more[] = {"h0.1", "h0.2", "h0.4"};
    for (int i = 0; i < 3; i++) {
        recent_parse(more[i], &c);
        recent_push(&l, &c);
    }
    recent_save(&l, csv, sizeof(csv));
    CHECK(!strcmp(csv, "h0.4,h0.2,h0.1,a12,h0.3")); // oldest (h1.1) dropped

    // cycling: from the newest to the next, wrapping round
    recent_parse("h0.4", &c);
    CHECK(recent_next(&l, &c) == &l.item[1]);
    recent_parse("h0.3", &c);
    CHECK(recent_next(&l, &c) == &l.item[0]);
    recent_parse("h1.5", &c); // not in the list: newest
    CHECK(recent_next(&l, &c) == &l.item[0]);
    recent_load(&l, "h0.3");
    recent_parse("h0.3", &c);
    CHECK(recent_next(&l, &c) == NULL);
    recent_load(&l, "");
    CHECK(recent_next(&l, NULL) == NULL);
}

// Update notice: release tag against the installed version.
static void test_version_cmp(void) {
    CHECK(version_is_newer("v1.0.1-lumen", "1.0.0-lumen-7ac5fa9"));
    CHECK(version_is_newer("1.1.0", "1.0.9-lumen"));
    CHECK(version_is_newer("v2.0.0", "1.9.9"));
    CHECK(!version_is_newer("v1.0.0-lumen", "1.0.0-lumen-7ac5fa9")); // same release, untagged build
    CHECK(!version_is_newer("v1.0.0", "1.0.1-lumen"));
    CHECK(!version_is_newer("v1.0.10", "1.0.10"));
    CHECK(version_is_newer("v1.0.10", "1.0.9"));  // numbers, not text
    CHECK(!version_is_newer("nightly", "1.0.0"));
    CHECK(!version_is_newer("v1.0.1", ""));
    CHECK(!version_is_newer(NULL, "1.0.0"));
}

// Goggle battery time left from the cell voltage trend.
static void test_battery_eta(void) {
    battery_eta_t e;
    battery_eta_reset(&e);
    CHECK(battery_eta_minutes(&e, 3500) == -1); // nothing yet
    // 4.00 V per cell falling 10 mV a minute, a sample every 15 s
    for (int k = 0; k < 8; k++)
        battery_eta_add(&e, k * 15, 4000 - k * 15 * 10 / 60);
    CHECK(battery_eta_minutes(&e, 3500) == -1); // under 3 minutes of trend
    for (int k = 8; k < 40; k++)
        battery_eta_add(&e, k * 15, 4000 - k * 15 * 10 / 60);
    // at 39 * 15 s the line is at 3902.5 mV: 40.25 minutes to 3500 mV
    int const m = battery_eta_minutes(&e, 3500);
    CHECK(m >= 39 && m <= 41);
    // older samples roll off; still the same trend
    for (int k = 40; k < 60; k++)
        battery_eta_add(&e, k * 15, 4000 - k * 15 * 10 / 60);
    CHECK(battery_eta_minutes(&e, 3500) >= 34 && battery_eta_minutes(&e, 3500) <= 36);
    CHECK(battery_eta_minutes(&e, 3900) == 0); // already below the warning
    // a fresh pack starts over
    battery_eta_add(&e, 60 * 15, 4150);
    CHECK(battery_eta_minutes(&e, 3500) == -1);
    // flat voltage (a charger, or idle): unknown
    battery_eta_reset(&e);
    for (int k = 0; k < 40; k++)
        battery_eta_add(&e, k * 15, 3900 + (k % 2));
    CHECK(battery_eta_minutes(&e, 3500) == -1);
    // readings of 0 (no battery reading yet) are ignored
    battery_eta_add(&e, 1000, 0);
    CHECK(e.count == 40);
}

// Loop recording only ever deletes names the recorder makes.
static void test_rolling_names(void) {
    CHECK(rolling_is_candidate("hdz_0014.mp4"));
    CHECK(rolling_is_candidate("hdz_0014-Heat3.ts"));
    CHECK(rolling_is_candidate("20261214-162000.mp4"));
    CHECK(rolling_is_candidate("20261214-162000-R3.mp4"));
    CHECK(rolling_is_candidate("20261214-162000-L8.TS"));
    CHECK(!rolling_is_candidate("20261214-162000-.mp4"));
    CHECK(!rolling_is_candidate("20261214-162000_R3.mp4"));
    CHECK(!rolling_is_candidate("20261214-162000-R 3.mp4"));
    CHECK(!rolling_is_candidate("20261214-162000-R3.jpg"));
    CHECK(!rolling_is_candidate("2026121x-162000-R3.mp4"));
    CHECK(!rolling_is_candidate("hot_20261214-162000-R3.mp4"));
    CHECK(!rolling_is_candidate("holiday.mp4"));
}

int main(void) {
    test_rolling_names();
    test_battery_eta();
    test_version_cmp();
    test_recent_channels();
    test_quad_profiles();
    test_spotter();
    test_image_presets();
    test_flights();
    test_spectrum();
    test_mdns();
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
