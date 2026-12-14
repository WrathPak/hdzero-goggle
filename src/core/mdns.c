#include "mdns.h"

#include <ctype.h>
#include <string.h>

#define DNS_TYPE_A   1
#define DNS_TYPE_ANY 255
#define DNS_CLASS_IN 1
#define MDNS_TTL     120

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)((p[0] << 8) | p[1]);
}

static uint8_t *wr16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
    return p + 2;
}

// Reads the name at *pos as "label.label" into name (lower case), following
// compression pointers. Advances *pos past the name. Returns 0 on bad input.
static int read_name(const uint8_t *msg, size_t len, size_t *pos, char *name, size_t size) {
    size_t p = *pos, n = 0;
    int jumped = 0, hops = 0;
    while (p < len) {
        uint8_t const l = msg[p];
        if (l == 0) {
            if (!jumped)
                *pos = p + 1;
            name[n] = '\0';
            return 1;
        }
        if ((l & 0xC0) == 0xC0) {
            if (p + 1 >= len || ++hops > 8)
                return 0;
            size_t const target = ((size_t)(l & 0x3F) << 8) | msg[p + 1];
            if (!jumped)
                *pos = p + 2;
            jumped = 1;
            p = target;
            continue;
        }
        if ((l & 0xC0) || p + 1 + l > len || n + l + 2 > size)
            return 0;
        if (n)
            name[n++] = '.';
        for (uint8_t i = 0; i < l; i++)
            name[n++] = (char)tolower(msg[p + 1 + i]);
        p += 1 + l;
    }
    return 0;
}

static uint8_t *write_name(uint8_t *p, const char *host) {
    while (*host) {
        const char *dot = strchr(host, '.');
        size_t const l = dot ? (size_t)(dot - host) : strlen(host);
        *p++ = (uint8_t)l;
        memcpy(p, host, l);
        p += l;
        host += l + (dot ? 1 : 0);
    }
    *p++ = 0;
    return p;
}

size_t mdns_build_reply(const uint8_t *query, size_t len, const char *host, uint32_t ip,
                        int legacy, uint8_t *out, size_t out_size) {
    if (len < 12 || (query[2] & 0x80) || (query[2] & 0x78)) // a response, or not a standard query
        return 0;
    size_t const host_len = strlen(host);
    if (host_len + 2 > 255 || out_size < 12 + 2 * (host_len + 2) + 4 + 14)
        return 0;

    char lower[256];
    for (size_t i = 0; i <= host_len; i++)
        lower[i] = (char)tolower((unsigned char)host[i]);

    uint16_t const qdcount = rd16(query + 4);
    size_t pos = 12;
    int asked = 0;
    for (uint16_t q = 0; q < qdcount && !asked; q++) {
        char name[256];
        if (!read_name(query, len, &pos, name, sizeof(name)) || pos + 4 > len)
            return 0;
        uint16_t const type = rd16(query + pos);
        uint16_t const cls = rd16(query + pos + 2) & 0x7FFF; // top bit: unicast-response wanted
        pos += 4;
        asked = strcmp(name, lower) == 0 && cls == DNS_CLASS_IN &&
                (type == DNS_TYPE_A || type == DNS_TYPE_ANY);
    }
    if (!asked)
        return 0;

    uint8_t *p = out;
    p = wr16(p, legacy ? rd16(query) : 0); // ID
    p = wr16(p, 0x8400);                   // response, authoritative
    p = wr16(p, legacy ? 1 : 0);           // questions
    p = wr16(p, 1);                        // answers
    p = wr16(p, 0);
    p = wr16(p, 0);
    if (legacy) {
        p = write_name(p, host);
        p = wr16(p, DNS_TYPE_A);
        p = wr16(p, DNS_CLASS_IN);
    }
    p = write_name(p, host);
    p = wr16(p, DNS_TYPE_A);
    p = wr16(p, legacy ? DNS_CLASS_IN : 0x8000 | DNS_CLASS_IN); // cache-flush on multicast
    p = wr16(p, 0);
    p = wr16(p, MDNS_TTL);
    p = wr16(p, 4);
    memcpy(p, &ip, 4);
    p += 4;
    return (size_t)(p - out);
}

/* ------------------------------------------------------------- responder */

#if defined(_WIN32) || defined(MDNS_NO_THREAD)
void mdns_start(const char *ifname, const char *host, uint16_t port) {
    (void)ifname, (void)host, (void)port;
}
void mdns_stop(void) {}
#else
#include <arpa/inet.h>
#include <net/if.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

// Each start bumps the generation; a thread exits once it is no longer current,
// so a quick stop and start never leaves two responders running.
static atomic_uint generation = 0;
static atomic_bool running = false;
static pthread_t thread;
static char cfg_if[IFNAMSIZ];
static char cfg_host[64];
static uint16_t cfg_port;

static int if_addr(int fd, uint32_t *ip) {
    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    snprintf(ifr.ifr_name, sizeof(ifr.ifr_name), "%s", cfg_if);
    if (ioctl(fd, SIOCGIFADDR, &ifr) != 0)
        return 0;
    *ip = ((struct sockaddr_in *)&ifr.ifr_addr)->sin_addr.s_addr;
    return 1;
}

static void *mdns_thread(void *arg) {
    unsigned const gen = (unsigned)(uintptr_t)arg;
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        return NULL;
    }
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
#ifdef SO_REUSEPORT
    setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &one, sizeof(one));
#endif
    unsigned char ttl = 255;
    setsockopt(fd, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl));
    struct timeval tv = {1, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(cfg_port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        close(fd);
        return NULL;
    }

    struct sockaddr_in group;
    memset(&group, 0, sizeof(group));
    group.sin_family = AF_INET;
    group.sin_port = htons(5353);
    group.sin_addr.s_addr = inet_addr("224.0.0.251");

    uint32_t joined_ip = 0;
    uint8_t in[1500], out[512];
    while (running && generation == gen) {
        // Join (again) whenever the interface gets a new address: Wi-Fi may
        // come up after the responder starts, or move to another network.
        uint32_t ip = 0;
        if (if_addr(fd, &ip) && ip != joined_ip) {
            struct ip_mreq mreq;
            mreq.imr_multiaddr = group.sin_addr;
            mreq.imr_interface.s_addr = ip;
            setsockopt(fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq));
            struct in_addr ifaddr = {ip};
            setsockopt(fd, IPPROTO_IP, IP_MULTICAST_IF, &ifaddr, sizeof(ifaddr));
            joined_ip = ip;
        }

        struct sockaddr_in from;
        socklen_t fromlen = sizeof(from);
        ssize_t const n = recvfrom(fd, in, sizeof(in), 0, (struct sockaddr *)&from, &fromlen);
        if (n <= 0 || !joined_ip)
            continue;
        int const legacy = ntohs(from.sin_port) != 5353;
        size_t const r = mdns_build_reply(in, (size_t)n, cfg_host, joined_ip, legacy, out, sizeof(out));
        if (r == 0)
            continue;
        // One-shot queries get a direct reply; normal ones go to the group.
        sendto(fd, out, r, 0, legacy ? (struct sockaddr *)&from : (struct sockaddr *)&group,
               sizeof(struct sockaddr_in));
    }
    close(fd);
    return NULL;
}

void mdns_start(const char *ifname, const char *host, uint16_t port) {
    if (running)
        return;
    snprintf(cfg_if, sizeof(cfg_if), "%s", ifname);
    snprintf(cfg_host, sizeof(cfg_host), "%s", host);
    cfg_port = port;
    running = true;
    unsigned const gen = ++generation;
    if (pthread_create(&thread, NULL, mdns_thread, (void *)(uintptr_t)gen) != 0) {
        running = false;
        return;
    }
    pthread_detach(thread);
}

void mdns_stop(void) {
    running = false; // the thread notices within its 1 s receive timeout
}
#endif
