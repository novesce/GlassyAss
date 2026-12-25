# SPDX-License-Identifier: GPL-3.0-only
# Isolated standalone C23 root-lab tools (excluded from default APK build).

CC      ?= gcc
CFLAGS  ?= -std=gnu23 -O2 -Wall -Wextra -Werror
LDFLAGS ?=

BINS := binder_probe io_uring_cache affinity_governor

.PHONY: all clean

all: $(BINS)

binder_probe: binder_probe.c
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS)

io_uring_cache: io_uring_cache.c
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS)

affinity_governor: affinity_governor.c
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS)

clean:
	rm -f $(BINS)
