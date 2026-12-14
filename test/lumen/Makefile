CC ?= cc
CFLAGS ?= -std=gnu11 -Wall -Wextra -Wno-unused-parameter
.DEFAULT_GOAL := all

.PHONY: all run clean

all: test_lumen

test_lumen: test_lumen.c ../../src/record/logo_file.h ../../src/core/wifi_extra.c ../../src/core/wifi_extra.h
	$(CC) $(CFLAGS) -DWIFI_EXTRA_NO_PATHS -I../../src test_lumen.c ../../src/core/wifi_extra.c -o $@

run: all
	./test_lumen
	sh ./test_clips.sh

clean:
	rm -f test_lumen lumen_logo_test.bin
