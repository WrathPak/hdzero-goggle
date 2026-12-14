CC ?= cc
CFLAGS ?= -std=gnu11 -Wall -Wextra -Wno-unused-parameter
.DEFAULT_GOAL := all

.PHONY: all run clean

all: test_lumen mdns_serve

test_lumen: test_lumen.c ../../src/core/flight_log.c ../../src/core/flight_log.h ../../src/record/logo_file.h ../../src/core/wifi_extra.c ../../src/core/wifi_extra.h ../../src/core/mdns.c ../../src/core/mdns.h ../../src/record/rolling.c ../../src/record/rolling.h ../../src/core/battery_eta.c ../../src/core/battery_eta.h ../../src/core/version_cmp.c ../../src/core/version_cmp.h ../../src/core/recent_channels.c ../../src/core/recent_channels.h ../../src/core/quad_profile.c ../../src/core/quad_profile.h ../../src/core/spotter.c ../../src/core/spotter.h
	$(CC) $(CFLAGS) -DWIFI_EXTRA_NO_PATHS -DMDNS_NO_THREAD -DFLIGHT_LOG_NO_PATHS -DBATTERY_ETA_NO_DEVICE -DRECENT_NO_DEVICE -DSPOTTER_NO_DEVICE -I../../src -I../../src/record test_lumen.c ../../src/core/flight_log.c ../../src/core/wifi_extra.c ../../src/core/mdns.c ../../src/record/rolling.c ../../src/core/battery_eta.c ../../src/core/version_cmp.c ../../src/core/recent_channels.c ../../src/core/quad_profile.c ../../src/core/spotter.c -o $@

mdns_serve: mdns_serve.c ../../src/core/mdns.c ../../src/core/mdns.h
	$(CC) $(CFLAGS) -I../../src mdns_serve.c ../../src/core/mdns.c -pthread -o $@

run: all
	./test_lumen
	sh ./test_clips.sh
	sh ./test_goggle_cgi.sh
	sh ./test_flights_cgi.sh
	python3 ./test_mdns_live.py
	@if command -v ffmpeg >/dev/null && command -v qemu-arm >/dev/null && [ -d $${ROOTFS:-/root/rootfs} ]; then sh ./test_fmp4_cut.sh; else echo "fmp4 cut: skipped (needs ffmpeg, qemu-arm and the BoxPro rootfs)"; fi

clean:
	rm -f test_lumen mdns_serve lumen_logo_test.bin
