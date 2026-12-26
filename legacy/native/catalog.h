// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "legacy_kernels.h"

// One direct buffer per package scan. The worker sorts it, then the
// Handler publishes the complete snapshot to the UI thread. No process-wide
// state, JNI references or native addresses outlive a call. Up to 65536
// apps, each order word holds the original index below a search result.
// Dock updates only touch scratch, so both projections survive each other.
//
// Native endian u32: count, [keyStart, labelStart] * count, end,
// order[count], scratch[5 + count]. Offsets count 16-bit words. The two
// spare bits in labelStart describe the preceding key: Latin-1 bytes,
// optionally with one pad byte. Labels always retain scan-time UTF-16.
enum { KEY_BYTES = 0x80000000u, KEY_PAD = 0x40000000u, TEXT_OFFSET = 0x3fffffffu };

// No terminators: NUL and unpaired surrogates are data. Keep every
// non-Latin-1 key wide, including keys with just one wide code unit.
static unsigned legacy_key_format(const jchar *key, unsigned length) {
    for (unsigned i = 0; i < length; ++i)
        if (key[i] > 255) return 0;
    return KEY_BYTES | ((length & 1) ? KEY_PAD : 0);
}

static void legacy_pack_key(jchar *out, const jchar *key, unsigned length, unsigned format) {
    if (format & KEY_BYTES) {
        unsigned char *bytes = (unsigned char *)out;
        for (unsigned i = 0; i < length; ++i) bytes[i] = (unsigned char)key[i];
        if (format & KEY_PAD) bytes[length] = 0;
    } else {
        for (unsigned i = 0; i < length; ++i) out[i] = key[i];
    }
}

typedef struct {
    unsigned n;
    const unsigned *offsets;
    unsigned *order, *scratch;
    const jchar *text;
} LegacyCatalog;

static unsigned legacy_original(const LegacyCatalog *c, unsigned i) {
    return c->n <= 65536 ? (unsigned)port_legacy_original_index(c->order[i]) : c->order[i];
}

static bool legacy_storage(LegacyCatalog *c, unsigned *data, unsigned bytes) {
    if (!data || ((uintptr_t)data & 3u) || bytes < 28 || bytes > INT32_MAX || (bytes & 1u)) return false;
    unsigned n = data[0];
    if (n > (bytes - 28) / 16) return false;
    int header = port_legacy_catalog_header(n), order = port_legacy_catalog_order(n), scratch = port_legacy_catalog_scratch(order, n);
    c->n = n;
    c->offsets = data + 1;
    c->order = data + order / 4;
    c->scratch = data + scratch / 4;
    c->text = (const jchar *)data + port_legacy_catalog_text_start(header);
    unsigned units = c->offsets[2 * n];
    if (c->offsets[0] || units > INT32_MAX / 2 || (unsigned)port_legacy_catalog_bytes(header, units) != bytes)
        return false;
    return true;
}

static bool legacy_catalog(LegacyCatalog *c, unsigned *data, unsigned bytes, bool sorted) {
    if (!legacy_storage(c, data, bytes)) return false;
    unsigned n = c->n;
    for (unsigned i = 0; i < n; ++i) {
        unsigned word = c->offsets[2 * i + 1], label = word & TEXT_OFFSET;
        if ((word & ~TEXT_OFFSET) == KEY_PAD || c->offsets[2 * i] >= label ||
            label > c->offsets[2 * i + 2] ||
            (sorted && (legacy_original(c, i) >= n || (c->order[i] >> 16) >= n))) return false;
    }
    return true;
}

typedef struct {
    const jchar *p;
    unsigned length;
    bool narrow;
} LegacyText;

static jchar legacy_unit(LegacyText text, unsigned i) {
    return text.narrow ? ((const unsigned char *)text.p)[i] : text.p[i];
}

static LegacyText legacy_field(const LegacyCatalog *c, unsigned id, bool label) {
    const unsigned *row = c->offsets + 2 * id;
    unsigned middle = row[1] & TEXT_OFFSET;
    if (label) return (LegacyText){c->text + middle, row[2] - middle, false};
    unsigned length = middle - row[0];
    bool narrow = row[1] & KEY_BYTES;
    if (narrow) length = 2 * length - !!(row[1] & KEY_PAD);
    return (LegacyText){c->text + row[0], length, narrow};
}

static int legacy_compare_labels(LegacyText a, LegacyText b) {
    unsigned n = a.length < b.length ? a.length : b.length;
    for (unsigned i = 0; i < n; ++i)
        if (a.p[i] != b.p[i]) return (int)a.p[i] - (int)b.p[i];
    return (int)a.length - (int)b.length;
}

// Bottom-up stable merge. Equal labels retain PackageManager order, as in
// Collections.sort. Never sort Java object references in native memory.
static void legacy_sort(LegacyCatalog *c) {
    unsigned *src = c->order, *dst = c->scratch, n = c->n;
    bool sorted = true;
    for (unsigned i = 0; i < n; ++i) {
        src[i] = i;
        if (sorted && i && legacy_compare_labels(legacy_field(c, i - 1, true),
                                          legacy_field(c, i, true)) > 0) sorted = false;
    }
    if (sorted) {
        c->scratch[0] = 0;
        return;
    }
    for (unsigned width = 1; width < n; width *= 2) {
        for (unsigned start = 0; start < n; start += 2 * width) {
            unsigned mid = start + width < n ? start + width : n;
            unsigned end = mid + width < n ? mid + width : n;
            unsigned left = start, right = mid;
            for (unsigned k = start; k < end; ++k) {
                if (right == end || (left < mid &&
                    legacy_compare_labels(legacy_field(c, src[left], true),
                                   legacy_field(c, src[right], true)) <= 0))
                    dst[k] = src[left++];
                else dst[k] = src[right++];
            }
        }
        unsigned *swap = src;
        src = dst;
        dst = swap;
    }
    if (src != c->order)
        for (unsigned i = 0; i < n; ++i) c->order[i] = src[i];

    // Flatten cycles into sequential moves for the Java reference list.
    // Complement the first destination of each cycle. The next destination
    // is its source unless we reach another leader (or the end sentinel).
    // Order has a spare top bit even for the largest valid direct buffer.
    unsigned moves = 0;
    for (unsigned i = 0; i < n; ++i) {
        if (c->order[i] >= n || c->order[i] == i) continue;
        c->scratch[++moves] = ~i;
        for (unsigned src = c->order[i]; port_legacy_cycle_continues(src, i);) {
            c->scratch[++moves] = src;
            unsigned next = c->order[src];
            c->order[src] |= 0x80000000u;
            src = next;
        }
    }
    for (unsigned i = 0; i < n; ++i) c->order[i] &= 0x7fffffffu;
    c->scratch[0] = moves;
    c->scratch[moves + 1] = ~0u;
}

static bool legacy_contains(LegacyText label, LegacyText query) {
    if (!query.length) return true;
    if (label.length < query.length) return false;
    for (unsigned i = 0; i <= label.length - query.length; ++i) {
        if (label.p[i] != query.p[0]) continue;
        unsigned j = 1;
        while (j < query.length && label.p[i + j] == query.p[j]) ++j;
        if (j == query.length) return true;
    }
    return false;
}

// A longer prefix can only lose matches. Compact from left to right,
// preserving every low-half sort index when the destination is the catalog.
static int legacy_matches(const LegacyCatalog *c, LegacyText query, unsigned *rows, int previous) {
    int count = 0, end = previous < 0 ? (int)c->n : previous;
    for (int i = 0; i < end; ++i) {
        unsigned id = previous < 0 ? (unsigned)i : rows ? rows[i] : c->order[i] >> 16;
        if (port_legacy_row_outside(id, c->n)) return -1;
        if (!legacy_contains(legacy_field(c, legacy_original(c, id), true), query)) continue;
        if (rows) rows[count] = id;
        else c->order[count] = legacy_original(c, count) | (id << 16);
        ++count;
    }
    return count;
}

static bool legacy_suffix(LegacyText package, const char *suffix, unsigned length) {
    if (package.length < length) return false;
    for (unsigned i = 0; i < length; ++i)
        if (legacy_unit(package, package.length - length + i) != (unsigned char)suffix[i]) return false;
    return true;
}

static unsigned legacy_role(LegacyText key) {
    unsigned n = 0;
    while (n < key.length && legacy_unit(key, n) != '/') ++n;
    if (n == key.length) return 4;
    LegacyText package = {key.p, n, key.narrow};
#define ENDS(s) legacy_suffix(package, s, sizeof(s) - 1)
    if (ENDS(".dialer")) return 0;
    if (ENDS(".messaging") || ENDS(".mms")) return 1;
    if (ENDS(".browser") || ENDS(".chrome")) return 2;
    if (ENDS(".camera") || ENDS(".camera2")) return 3;
#undef ENDS
    return 4;
}

static LegacyText legacy_key(const LegacyCatalog *c, unsigned i) {
    return legacy_field(c, legacy_original(c, i), false);
}

static bool legacy_key_equal(LegacyText a, LegacyText b) {
    if (a.length != b.length) return false;
    for (unsigned i = 0; i < a.length; ++i)
        if (legacy_unit(a, i) != legacy_unit(b, i)) return false;
    return true;
}

// Empty lines and missing components are ignored. Preserve all occurrences
// of an installed key, even when they resolve to the same sorted activity.
static LegacyText legacy_saved_line(LegacyText saved, unsigned *cursor) {
    unsigned start = *cursor, end = start;
    while (end < saved.length && saved.p[end] != '\n') ++end;
    *cursor = end + 1;
    return (LegacyText){saved.p + start, end - start, false};
}

// A newly pinned activity may be a later alias of the same component.
// Resolve it to the first sorted entry in the same pass that excludes all
// aliases from Home. Keep each repetition of an imported pin in its slot.
static unsigned legacy_project(LegacyCatalog *c, const LegacyText *keys, unsigned count) {
    unsigned *pins = c->scratch;
    for (unsigned i = 0; i < count; ++i) pins[i] = c->n;
    unsigned desktop = 0;
    for (unsigned i = 0; i < c->n; ++i) {
        LegacyText key = legacy_key(c, i);
        bool pinned = false;
        for (unsigned j = 0; j < count; ++j) {
            if (!legacy_key_equal(keys[j], key)) continue;
            if (i < pins[j]) pins[j] = i;
            pinned = true;
        }
        if (!pinned) c->scratch[port_legacy_desktop_slot(desktop++)] = i;
    }
    c->scratch[4] = desktop;
    unsigned found = 0;
    for (unsigned i = 0; i < count; ++i)
        if (pins[i] != c->n) pins[found++] = pins[i];
    return found;
}

// Imported docks can exceed both four entries and the number of installed
// apps. Count first, then write exact-sized results and compact the desktop
// in place. Only the first duplicate is pinned, but all are hidden on Home.
static unsigned legacy_import_pins(LegacyCatalog *c, LegacyText saved, jint *order) {
    unsigned *hidden = c->scratch + 5, count = 0;
    if (order)
        for (unsigned i = 0; i < c->n; ++i) hidden[i] = 0;
    for (unsigned cursor = 0; cursor < saved.length;) {
        LegacyText key = legacy_saved_line(saved, &cursor);
        if (!key.length) continue;
        bool found = false;
        for (unsigned i = 0; i < c->n; ++i) {
            if (!legacy_key_equal(legacy_key(c, i), key)) continue;
            if (!order) {
                ++count;
                break;
            }
            if (!found) order[count++] = (jint)i;
            found = true;
            hidden[i] = 1;
        }
    }
    if (order) {
        unsigned desktop = 0;
        for (unsigned i = 0; i < c->n; ++i)
            if (!hidden[i]) hidden[desktop++] = i;
        c->scratch[4] = desktop;
    }
    return count;
}

// Resolve up to four saved keys while projecting Home, without rescanning
// the catalog for each key. Longer imports can still resolve to <=4 pins
// when an app has disappeared. Return the exact installed count either way.
static unsigned legacy_dock(LegacyCatalog *c, LegacyText saved) {
    LegacyText keys[4];
    unsigned count = 0;
    if (!saved.p) {
        unsigned roles[4];
        for (unsigned r = 0; r < 4; ++r) roles[r] = c->n;
        for (unsigned i = 0; i < c->n; ++i) {
            unsigned r = legacy_role(legacy_key(c, i));
            if (r < 4 && roles[r] == c->n) roles[r] = i;
        }
        for (unsigned r = 0; r < 4; ++r)
            if (roles[r] != c->n) keys[count++] = legacy_key(c, roles[r]);
    } else {
        for (unsigned cursor = 0; cursor < saved.length;) {
            LegacyText key = legacy_saved_line(saved, &cursor);
            if (!key.length) continue;
            if (count == 4) {
                count = legacy_import_pins(c, saved, NULL);
                if (count <= 4) legacy_import_pins(c, saved, (jint *)c->scratch);
                return count;
            }
            keys[count++] = key;
        }
    }
    return legacy_project(c, count ? keys : NULL, count);
}
