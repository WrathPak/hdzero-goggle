/* Runs the mDNS responder on loopback for test_mdns_live.py. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "core/mdns.h"

int main(int argc, char **argv) {
    int const port = argc > 1 ? atoi(argv[1]) : 15353;
    mdns_start("lo", MDNS_HOST, (uint16_t)port);
    sleep(argc > 2 ? atoi(argv[2]) : 5);
    mdns_stop();
    return 0;
}
