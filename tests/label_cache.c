// SPDX-License-Identifier: GPL-3.0-only
#include "label_cache.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void) {
    char dir[] = "/tmp/glassyass-label-XXXXXX";
    assert(mkdtemp(dir));
    struct labels *s = calloc(1, LABEL_BYTES);
    assert(s);
    s->signature = 42;
    const uint16_t words[] = {0x41, 0, 0x3042, 0xd83c, 0xdf93};
    assert(!labels_add(s, words, 0) && !labels_add(s, words, LABEL_UNITS+1));
    assert(labels_add(s, words, 5) && labels_add(s, words, 2));
    assert(labels_save(dir, s));
    assert(!labels_read(dir, 1, 2) && !labels_read(dir, 42, 1));
    struct labels *found = labels_read(dir, 42, 2);
    assert(found && found->used == 9 && !memcmp(s, found, sizeof *s + 18));
    free(found);
    char path[128];
    snprintf(path, sizeof path, "%s/launcher-labels-v1.bin", dir);
    FILE *f = fopen(path, "r+b");
    assert(f && fseek(f, -1, SEEK_END) == 0 && fputc(123, f) != EOF && !fclose(f));
    assert(!labels_read(dir, 42, 2));
    assert(!truncate(path, 10) && !labels_read(dir, 42, 2));
    s->data[0] = 99; // Valid checksum but invalid row span.
    assert(labels_save(dir, s) && !labels_read(dir, 42, 2));
    s->used = 0;
    s->count = 0;
    uint16_t full[LABEL_UNITS] = {42};
    while (labels_add(s, full, LABEL_UNITS)) {}
    assert(s->used <= (LABEL_BYTES - sizeof *s) / 2 && s->count > 500);
    free(s);
    assert(!unlink(path) && !rmdir(dir));
    puts("label cache ok");
}
