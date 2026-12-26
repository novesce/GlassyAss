// SPDX-License-Identifier: GPL-3.0-only
#include "label_cache.h"
#include "gnu23.h"
#include "icon_cache.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define FILE_NAME "launcher-labels-v1.bin"
static_assert(sizeof(struct labels) == 24);
constexpr unsigned units = (LABEL_BYTES - sizeof(struct labels)) / sizeof(uint16_t);

bool labels_add(struct labels *s, const uint16_t *text, unsigned n) {
    if (!s || !text || !n || n > LABEL_UNITS || s->count >= LABEL_LIMIT || s->used >= units - n)
        return false;
    s->data[s->used++] = n;
    memcpy(s->data + s->used, text, n * sizeof *text);
    s->used += n;
    ++s->count;
    return true;
}

static uint64_t checksum(const struct labels *s) {
    return icon_cache_hash(s->data, s->used * sizeof *s->data, s->signature ^ s->count);
}

static bool transfer(int fd, void *buffer, size_t bytes, bool save) {
    unsigned char *p = buffer;
    while (bytes) {
        ssize_t n = save ? write(fd, p, bytes) : read(fd, p, bytes);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        bytes -= n;
        p += n;
    }
    return true;
}

bool labels_save(const char *dir, struct labels *s) {
    if (!dir || !s || !s->signature || !s->count || s->count > LABEL_LIMIT || s->used > units)
        return false;
    int root = open(dir, O_DIRECTORY | O_RDONLY | O_CLOEXEC);
    if (root < 0) return false;
    char tmp[64];
    snprintf(tmp, sizeof tmp, FILE_NAME ".%d", (int)getpid());
    // One scan executor per process. Never truncate a file another scan is reading.
    int fd = openat(root, tmp, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
    bool ok = false;
    if (fd >= 0) {
        s->check = checksum(s);
        ok = transfer(fd, s, sizeof *s + s->used * sizeof *s->data, true);
        if (close(fd) || !ok || renameat(root, tmp, root, FILE_NAME)) {
            unlinkat(root, tmp, 0);
            ok = false;
        }
    }
    close(root);
    return ok;
}

struct labels *labels_read(const char *dir, uint64_t signature, unsigned count) {
    if (!dir || !signature || !count || count > LABEL_LIMIT) return nullptr;
    int root = open(dir, O_DIRECTORY | O_RDONLY | O_CLOEXEC);
    if (root < 0) return nullptr;
    int fd = openat(root, FILE_NAME, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    close(root);
    if (fd < 0) return nullptr;
    struct stat st;
    struct labels *s = nullptr;
    if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size >= (off_t)sizeof *s &&
            st.st_size <= LABEL_BYTES) {
        size_t size = st.st_size;
        s = malloc(size);
        if (s && transfer(fd, s, size, false) && s->signature == signature && s->count == count &&
                s->used <= units && size == sizeof *s + s->used * sizeof *s->data &&
                s->check == checksum(s)) {
            unsigned pos = 0;
            for (unsigned i = 0; i < count; ++i) {
                if (pos >= s->used) goto miss;
                unsigned n = s->data[pos++];
                if (!n || n > LABEL_UNITS || n > s->used - pos) goto miss;
                pos += n;
            }
            if (pos == s->used) {
                close(fd);
                return s;
            }
        }
    }
miss:
    free(s);
    close(fd);
    return nullptr;
}
