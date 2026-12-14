#include "core/spotter.h"

#include <string.h>

bool spot_asm_add(spot_asm_t *a, uint8_t buff_type, uint8_t frame_type, uint32_t ms,
                  const uint8_t *data, size_t n) {
    if (buff_type == SPOT_BEGIN || buff_type == SPOT_BEG_END) {
        a->len = 0;
        a->open = true;
        a->type = frame_type;
        a->ms = ms;
    } else if (!a->open) {
        return false; // the rest of a frame whose start we missed
    }
    if (a->len + n > a->size) {
        a->open = false; // too big to keep: drop it
        return false;
    }
    memcpy(a->buf + a->len, data, n);
    a->len += n;
    if (buff_type == SPOT_END || buff_type == SPOT_BEG_END) {
        a->open = false;
        return true;
    }
    return false;
}

void spot_frame_header(uint8_t out[9], uint32_t len, uint32_t ms, uint8_t type) {
    out[0] = (uint8_t)(len >> 24);
    out[1] = (uint8_t)(len >> 16);
    out[2] = (uint8_t)(len >> 8);
    out[3] = (uint8_t)len;
    out[4] = (uint8_t)(ms >> 24);
    out[5] = (uint8_t)(ms >> 16);
    out[6] = (uint8_t)(ms >> 8);
    out[7] = (uint8_t)ms;
    out[8] = type;
}

#ifndef SPOTTER_NO_DEVICE
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

// The recorder's shared-memory ring (src/record/avshare.c): two connect
// bytes (video, audio), then 56 chunk headers per medium, then 56 video
// chunks of 10 KB and 56 audio chunks of 1 KB. A chunk is the reader's while
// its wflag is 0; the reader sets it back to 1.
#define RING_KEY    0x568066
#define RING_COUNT  56
#define RING_CHUNK  (10 * 1024)
#define RING_MEDIA  2

#pragma pack(push, 1)
typedef struct {
    volatile char wflag;
    char frame_type;
    char media_type;
    char buff_type;
    uint64_t timestamp;
    int length;
} ring_head_t;
#pragma pack(pop)

static atomic_bool watching = false;

// Wi-Fi power save holds packets back and sends them in bursts, which makes
// the picture stutter. It's turned off only while a phone watches, to spare
// the battery the rest of the time. Returns whether it was on before.
#define WIFI_PS "/sys/kernel/debug/ieee80211/phy0/xradio/ps_disable"
static bool wifi_power_save(bool on) {
    char was[64] = "";
    FILE *f = fopen(WIFI_PS, "r");
    if (f) {
        if (!fgets(was, sizeof(was), f))
            was[0] = '\0';
        fclose(f);
    }
    f = fopen(WIFI_PS, "w");
    if (f) {
        fputs(on ? "0" : "1", f);
        fclose(f);
    }
    return !strncmp(was, "ps_disable=0", 12);
}

bool spotter_watching(void) {
    return watching;
}

static bool send_all(int fd, const void *p, size_t n) {
    const uint8_t *b = p;
    while (n) {
        ssize_t const w = send(fd, b, n, MSG_NOSIGNAL);
        if (w <= 0) {
            if (w < 0 && errno == EINTR)
                continue;
            return false;
        }
        b += w;
        n -= (size_t)w;
    }
    return true;
}

static void reply(int fd, const char *status, const char *body) {
    char out[256];
    int const n = snprintf(out, sizeof(out),
                           "HTTP/1.1 %s\r\nContent-Type: text/plain\r\nAccess-Control-Allow-Origin: *\r\n"
                           "Content-Length: %u\r\nConnection: close\r\n\r\n%s",
                           status, (unsigned)strlen(body), body);
    send_all(fd, out, (size_t)n);
}

// Reads the request line; true for GET /live.
static bool wants_live(int fd) {
    char req[1024];
    size_t got = 0;
    struct timeval tv = {2, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    while (got < sizeof(req) - 1) {
        ssize_t const r = recv(fd, req + got, sizeof(req) - 1 - got, 0);
        if (r <= 0)
            return false;
        got += (size_t)r;
        req[got] = '\0';
        if (strstr(req, "\r\n\r\n"))
            break;
    }
    return !strncmp(req, "GET /live", 9);
}

// Streams frames to fd until it goes away or another phone takes over.
static void stream(int fd, int listen_fd) {
    int const id = shmget(RING_KEY, 0, 0);
    uint8_t *base = id >= 0 ? shmat(id, NULL, 0) : (void *)-1;
    if (base == (void *)-1) {
        reply(fd, "503 Service Unavailable", "the recorder is not running");
        return;
    }
    static const char hdr[] = "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n"
                              "Cache-Control: no-store\r\nAccess-Control-Allow-Origin: *\r\n"
                              "Connection: close\r\n\r\n";
    if (!send_all(fd, hdr, sizeof(hdr) - 1)) {
        shmdt(base);
        return;
    }
    struct timeval tv = {3, 0};
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

    volatile uint8_t *connect = base;
    ring_head_t *head = (ring_head_t *)(base + RING_MEDIA);
    uint8_t *chunk = base + RING_MEDIA + sizeof(ring_head_t) * RING_COUNT * RING_MEDIA;

    bool const ours = connect[0] == 0;
    connect[0] = 1; // the recorder starts its live encoder for a reader
    watching = true;
    bool const ps_was_on = wifi_power_save(false);

    spot_asm_t a = {.buf = malloc(SPOTTER_FRAME_MAX), .size = SPOTTER_FRAME_MAX};
    int idx = 0, idle = 0;
    bool keyed = false; // the phone needs SPS/PPS and an I frame first
    while (a.buf) {
        ring_head_t *h = &head[idx];
        if (h->wflag == 0) {
            __sync_synchronize();
            int const n = h->length;
            bool const done = n > 0 && n <= RING_CHUNK &&
                              spot_asm_add(&a, (uint8_t)h->buff_type, (uint8_t)h->frame_type,
                                           (uint32_t)h->timestamp, chunk + (size_t)idx * RING_CHUNK, (size_t)n);
            __sync_synchronize();
            h->wflag = 1;
            idx = (idx + 1) % RING_COUNT;
            idle = 0;
            if (done) {
                if (!keyed && a.type == 4)
                    keyed = true;
                if (keyed) {
                    uint8_t fh[9];
                    spot_frame_header(fh, (uint32_t)a.len, a.ms, a.type);
                    if (!send_all(fd, fh, 9) || !send_all(fd, a.buf, a.len))
                        break;
                }
            }
            continue;
        }
        usleep(4000);
        if (++idle % 12 == 0) {
            // Every ~50 ms with nothing: see if the phone left, let a new
            // phone take over, and catch up if the writer started over
            // elsewhere (it goes back to slot 0 when the live encoder
            // restarts). The writer fills slots strictly in order, so unread
            // ones form a single run; go to its start. Look at our own slot
            // again first: it may have filled while we slept, and skipping
            // it would leave it unread, so the writer would stall on it.
            if (head[idx].wflag != 0) {
                for (int i = 1; i < RING_COUNT; i++) {
                    int const j = (idx + i) % RING_COUNT;
                    if (head[j].wflag == 0 && head[(j + RING_COUNT - 1) % RING_COUNT].wflag != 0) {
                        idx = j;
                        a.open = false;
                        break;
                    }
                }
            }
            struct pollfd p[2] = {{fd, POLLIN, 0}, {listen_fd, POLLIN, 0}};
            if (poll(p, 2, 0) > 0) {
                char tmp[64];
                if ((p[0].revents & (POLLIN | POLLHUP | POLLERR)) && recv(fd, tmp, sizeof(tmp), MSG_DONTWAIT) <= 0)
                    break;
                if (p[1].revents & POLLIN)
                    break; // another phone: it gets the stream
            }
        }
    }
    free(a.buf);
    watching = false;
    if (ps_was_on)
        wifi_power_save(true);
    if (ours) {
        connect[0] = 0;
        usleep(100000); // let the recorder see it before handing chunks back
        for (int i = 0; i < RING_COUNT; i++)
            head[i].wflag = 1;
    }
    shmdt(base);
}

static void *server(void *arg) {
    (void)arg;
    int const s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0)
        return NULL;
    int one = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_port = htons(SPOTTER_PORT), .sin_addr.s_addr = htonl(INADDR_ANY)};
    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(s, 4) != 0) {
        close(s);
        return NULL;
    }
    for (;;) {
        int const c = accept(s, NULL, NULL);
        if (c < 0) {
            usleep(100000);
            continue;
        }
        if (wants_live(c))
            stream(c, s);
        else
            reply(c, "404 Not Found", "try /live");
        close(c);
    }
    return NULL;
}

void spotter_start(void) {
    pthread_t t;
    if (pthread_create(&t, NULL, server, NULL) == 0)
        pthread_detach(t);
}

#ifdef SPOTTER_MAIN
// A stand-alone build for trying the server on the goggles from /tmp.
int main(void) {
    server(NULL);
    return 1;
}
#endif
#endif
