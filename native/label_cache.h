// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// One ordered snapshot in private, disposable storage. Native endian, UTF-16
// like Android. Keep package names, aliases and user overrides out of the file.
enum { LABEL_LIMIT = 4096, LABEL_UNITS = 1024, LABEL_BYTES = 1024 * 1024 };
struct labels {
    uint64_t signature, check;
    uint32_t count, used;
    uint16_t data[];
};
bool labels_add(struct labels *s, const uint16_t *text, unsigned n);
bool labels_save(const char *dir, struct labels *s);
struct labels *labels_read(const char *dir, uint64_t signature, unsigned count);
