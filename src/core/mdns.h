#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// A minimal mDNS responder: answers "lumen.local" with the address of one
// network interface, so a phone can open http://lumen.local instead of an IP.
// It answers A (IPv4) questions for that one name and ignores everything else.
#define MDNS_HOST "lumen.local"

// Builds the answer to an mDNS query packet. legacy is set for a one-shot
// query (sent from a port other than 5353), which gets a unicast reply that
// echoes its ID and question. Returns the reply length, or 0 when the packet
// does not ask for host. ip is in network byte order.
size_t mdns_build_reply(const uint8_t *query, size_t len, const char *host, uint32_t ip,
                        int legacy, uint8_t *out, size_t out_size);

// Starts the responder for host on interface ifname (e.g. "wlan0"); port is
// normally 5353. Safe to call when it is already running.
void mdns_start(const char *ifname, const char *host, uint16_t port);
void mdns_stop(void);

#ifdef __cplusplus
}
#endif
