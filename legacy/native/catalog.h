// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// One direct buffer per package scan. Only the worker mutates order, then
// Handler publishes the complete snapshot to the UI thread. No process-wide
// state, JNI references or native addresses outlive a call.
//
// Native endian u32: count, [keyStart, labelStart] * count, end,
// order[count], scratch[5 + count]. The remaining u16s are Java UTF-16
// code units. Offsets are relative to the first u16. Labels already use the
// device locale's String.toLowerCase(). Keep even unpaired surrogates intact.
typedef struct {
    unsigned n;
    const unsigned *offsets;
    unsigned *order, *scratch;
    const jchar *text;
} LegacyCatalog;

static bool legacy_catalog(LegacyCatalog *c, unsigned *data, unsigned bytes, bool sorted) {
    if (!data || ((uintptr_t)data & 3u) || bytes < 28 || (bytes & 1u)) return false;
    unsigned n = data[0];
    if (n > (bytes - 28) / 16) return false;
    c->n = n;
    c->offsets = data + 1;
    c->order = data + 2 + 2 * n;
    c->scratch = c->order + n;
    c->text = (const jchar *)(c->scratch + 5 + n);
    unsigned units = (bytes - 28 - 16 * n) >> 1;
    if (c->offsets[0] || c->offsets[2 * n] != units) return false;
    for (unsigned i = 0; i < n; ++i) {
        if (c->offsets[2 * i] >= c->offsets[2 * i + 1] ||
            c->offsets[2 * i + 1] > c->offsets[2 * i + 2] ||
            (sorted && c->order[i] >= n)) return false;
    }
    return true;
}

typedef struct {
    const jchar *p;
    unsigned length;
} LegacyText;

static LegacyText legacy_field(const LegacyCatalog *c, unsigned id, bool label) {
    unsigned k = 2 * id + label;
    return (LegacyText){c->text + c->offsets[k], c->offsets[k + 1] - c->offsets[k]};
}

static int legacy_compare(LegacyText a, LegacyText b) {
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
        if (sorted && i && legacy_compare(legacy_field(c, i - 1, true),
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
                    legacy_compare(legacy_field(c, src[left], true),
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

    // Store one leader per nontrivial permutation cycle for the worker's
    // in-place list reorder. The compact list only overwrites visited flags
    // at or before i, so no additional allocation or Java scan is needed.
    unsigned *visited = c->scratch + 1, cycles = 0;
    for (unsigned i = 0; i < n; ++i) visited[i] = 0;
    for (unsigned i = 0; i < n; ++i) {
        if (visited[i] || c->order[i] == i) continue;
        for (unsigned next = c->order[i]; next != i; next = c->order[next])
            visited[next] = 1;
        visited[cycles++] = i;
    }
    c->scratch[0] = cycles;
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

static unsigned legacy_filter(const LegacyCatalog *c, LegacyText query, unsigned *results) {
    unsigned count = 0;
    for (unsigned i = 0; i < c->n; ++i)
        if (legacy_contains(legacy_field(c, c->order[i], true), query))
            results[count++] = i;
    return count;
}

static bool legacy_suffix(LegacyText package, const char *suffix, unsigned length) {
    if (package.length < length) return false;
    for (unsigned i = 0; i < length; ++i)
        if (package.p[package.length - length + i] != (unsigned char)suffix[i]) return false;
    return true;
}

static unsigned legacy_role(LegacyText key) {
    unsigned n = 0;
    while (n < key.length && key.p[n] != '/') ++n;
    if (n == key.length) return 4;
    LegacyText package = {key.p, n};
#define ENDS(s) legacy_suffix(package, s, sizeof(s) - 1)
    if (ENDS(".dialer")) return 0;
    if (ENDS(".messaging") || ENDS(".mms")) return 1;
    if (ENDS(".browser") || ENDS(".chrome")) return 2;
    if (ENDS(".camera") || ENDS(".camera2")) return 3;
#undef ENDS
    return 4;
}

static LegacyText legacy_key(const LegacyCatalog *c, unsigned i) {
    return legacy_field(c, c->order[i], false);
}

static bool legacy_key_equal(LegacyText a, LegacyText b) {
    return a.length == b.length && !legacy_compare(a, b);
}

// Empty lines and missing components are ignored. Preserve all occurrences
// of an installed key, even when they resolve to the same sorted activity.
static LegacyText legacy_saved_line(LegacyText saved, unsigned *cursor) {
    unsigned start = *cursor, end = start;
    while (end < saved.length && saved.p[end] != '\n') ++end;
    *cursor = end + 1;
    return (LegacyText){saved.p + start, end - start};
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
        if (!pinned) c->scratch[5 + desktop++] = i;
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
