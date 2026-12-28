// SPDX-License-Identifier: GPL-3.0-only
#include "catalog.h"
#include "gnu23.h"
#include "ported.h"
#include "search.h"
#include "sections.h"
#include <stdlib.h>
#include <string.h>

static bool valid(struct catalog_text text) {
    return text.length >= 0 && (!text.length || text.data);
}

static int measure(const struct catalog_text *filters, int n, bool metrics, bool stream, int *units, int *limit) {
    if (n < 0) return -1;
    int64_t bytes = search_bytes(n, 0, 0, metrics, stream);
    if (bytes > INT32_MAX) return -1;
    *units = *limit = 0;
    if (filters) {
        for (int i = 0; i < n; ++i) {
            int length = filters[i].length;
            if (!valid(filters[i]) || (bytes += 2LL * length) > INT32_MAX) return -1;
            *units += length;
            *limit = gnu_max(*limit, length);
        }
        bytes = search_bytes(n, *units, *limit, metrics, stream);
    }
    return bytes <= INT32_MAX ? (int)bytes : -1;
}

int catalog_search_size(const struct catalog_text *filters, int n, bool metrics) {
    int units, limit;
    return measure(filters, n, metrics, false, &units, &limit);
}

static bool pack(void *buffer, size_t bytes, const struct catalog_text *filters,
                 int n, bool metrics, bool stream) {
    int units, limit;
    if (!buffer || ((uintptr_t)buffer & 7) || bytes > INT32_MAX ||
        measure(filters, n, metrics, stream, &units, &limit) != (int)bytes) return false;
    int32_t header[] = {stream ? SEARCH_STREAM : SEARCH_FORMAT, (int)bytes, n, units, limit, metrics};
    static_assert(sizeof header == SEARCH_HEADER);
    memcpy(buffer, header, sizeof header);
    uint8_t *base = (uint8_t *)buffer + SEARCH_HEADER;
    int32_t *ends = (int32_t *)(base + 4 * n);
    uint16_t *labels = (uint16_t *)((uint8_t *)buffer + bytes - 2 * units - (metrics ? 0 : n));
    int end = 0;
    for (int i = 0; i < n; ++i) {
        if (filters && filters[i].length) {
            memcpy(labels + end, filters[i].data, 2u * filters[i].length);
            end += filters[i].length;
        }
        ends[i] = end;
    }
    return true;
}

bool catalog_search_pack(void *buffer, size_t bytes, const struct catalog_text *filters,
                         int n, bool metrics) {
    return pack(buffer, bytes, filters, n, metrics, false);
}

int catalog_stream(void *buffer, size_t bytes, const struct catalog_text *filters, int n, bool metrics) {
    int units, limit;
    if (!buffer) return measure(filters, n, metrics, true, &units, &limit);
    return pack(buffer, bytes, filters, n, metrics, true) ? (int)bytes : -1;
}

// Open addressing with row+1 as the occupied marker. Hashes never substitute
// for equality, including when a package occurs in several activities.
struct table {
    int32_t *slots;
    size_t mask;
    const struct catalog_text *keys;
};

static bool create(struct table *table, int n) {
    size_t size = 4;
    while (size / 2 < (size_t)n) {
        if (size > SIZE_MAX / sizeof(int32_t) / 2) return false;
        size *= 2;
    }
    table->mask = size - 1;
    table->slots = calloc(size, sizeof(int32_t));
    return table->slots != nullptr;
}

static bool equal(struct catalog_text a, struct catalog_text b) {
    return a.length == b.length && (!a.length || !memcmp(a.data, b.data, 2u * a.length));
}

static int32_t *bucket(const struct table *table, struct catalog_text key) {
    uint32_t hash = 2166136261u;
    for (int i = 0; i < key.length; ++i) hash = (hash ^ key.data[i]) * 16777619u;
    size_t at = (hash ^ (hash >> 16)) & table->mask;
    while (table->slots[at] && !equal(table->keys[table->slots[at] - 1], key))
        at = (at + 1) & table->mask;
    return table->slots + at;
}

static void representatives(struct table *table, const struct catalog_text *keys,
                            int n, int32_t *column, int stride) {
    memset(table->slots, 0, (table->mask + 1) * sizeof(int32_t));
    table->keys = keys;
    for (int i = 0; i < n; ++i) {
        int32_t *slot = bucket(table, keys[i]);
        if (!*slot) *slot = i + 1;
        column[i * stride] = *slot - 1;
    }
}

static bool discovery(struct table *out, const struct catalog_text *columns, int32_t *rows, int n) {
    struct table table = {.keys = columns};
    if (!create(&table, n)) return false;
    for (int i = 0; i < n; ++i)
        *bucket(&table, columns[i]) = i + 1;
    for (int i = 0; i < n; ++i) {
        int index = *bucket(&table, columns[n + i]) - 1;
        if (index < 0) {
            free(table.slots);
            return false;
        }
        rows[i * SEC_APP_WORDS + SEC_SCAN] = index;
    }
    *out = table;
    return true;
}

// ComponentName.flattenToString uses the full class name after the
// package separator. Once discovery is resolved, reuse those descriptors
// as borrowed scope slices, without copying package strings.
bool catalog_components(int32_t *rows, size_t words, struct catalog_text *columns, int n,
                        struct catalog_text launcher) {
    if (n < 0 || words > INT32_MAX || words != (uint64_t)n * SEC_APP_WORDS ||
        !valid(launcher) || (n && (!rows || !columns))) return false;
    if (!n) return true;
    for (int i = 0; i < 3 * n; ++i)
        if (!valid(columns[i])) return false;
    struct table table;
    if (!discovery(&table, columns, rows, n)) return false;
    for (int i = 0; i < n; ++i) {
        struct catalog_text key = columns[i];
        int p = 0;
        while (p < key.length && key.data[p] != '/') ++p;
        if (p == key.length) {
            free(table.slots);
            return false;
        }
        struct catalog_text pkg = {key.data, p}, type = {key.data + p + 1, key.length - p - 1};
        bool own = equal(pkg, launcher);
        columns[n + i] = own ? key : pkg;
        rows[i * SEC_APP_WORDS] = port_inventory_own_flag(own)
            | (equal(type, (struct catalog_text){u"Library", 7}) ? SECTION_LIBRARY : 0)
            | (equal(type, (struct catalog_text){u"GamePicks", 9}) ? SECTION_PICKS : 0);
    }
    representatives(&table, columns + n, n, rows + SEC_SCOPE, SEC_APP_WORDS);
    representatives(&table, columns + 2 * n, n, rows + SEC_BUCKET, SEC_APP_WORDS);
    free(table.slots);
    return sections_prepare(rows, words);
}

bool catalog_inventory(int32_t *rows, size_t words, const struct catalog_text *columns, int n) {
    if (n < 0 || words > INT32_MAX || words != (uint64_t)n * SEC_APP_WORDS) return false;
    if (!n) return true;
    if (!rows || !columns) return false;
    for (int i = 0; i < port_inventory_column_count(n); ++i)
        if (!valid(columns[i])) return false;
    struct table table;
    if (!discovery(&table, columns, rows, n)) return false;
    representatives(&table, columns + port_inventory_scope_cell(n, 0), n, rows + SEC_SCOPE, SEC_APP_WORDS);
    representatives(&table, columns + port_inventory_heading_cell(n, 0), n, rows + SEC_BUCKET, SEC_APP_WORDS);
    free(table.slots);
    return true;
}

bool catalog_snapshot(int32_t *rows, size_t words, const struct catalog_text *columns, int n) {
    if (n < 0 || words > INT32_MAX || words != (uint64_t)n * SEC_APP_WORDS || (words && !rows))
        return false;
    if (!n) return true;
    // Source and destination meet on the last row. Read all five fields
    // before writing it, including both halves of the signed install time.
    const int32_t *src = rows + words - 5 * n;
    for (int i = 0; port_inventory_scan_next(i, n); ++i, src += 5) {
        int at = port_inventory_app_word(i), flags = port_inventory_own_flag(src[0]) | src[1];
        int category = src[2], low = src[3], high = src[4];
        rows[at] = flags;
        rows[port_inventory_auto_word(at)] = category;
        rows[port_inventory_install_low(at)] = low;
        rows[port_inventory_install_high(at)] = high;
        rows[at + SEC_SELECTED] = 0;
    }
    return catalog_inventory(rows, words, columns, n) && sections_prepare(rows, words);
}

int catalog_labels(int32_t *rows, size_t words, const struct catalog_text *names, int n,
                   const struct catalog_text *target) {
    if (n <= 0 || !rows || !names || words > INT32_MAX || words < (uint64_t)n * SEC_LABEL_WORDS ||
        (target && !valid(*target))) return -2;
    for (int i = 0; i < n; ++i)
        if (!valid(names[i])) return -2;
    struct table table = {};
    if (!create(&table, n)) return -2;
    representatives(&table, names, n, rows + SEC_LABEL, SEC_LABEL_WORDS);
    int match = target ? *bucket(&table, *target) - 1 : -1;
    free(table.slots);
    return match;
}

// The three synthetic cards have preference IDs -4 through -6, distinct
// from the headings stored at -1 through -3 in the native group stream.
static int card_id(const int32_t *labels, int group) {
    return group < 0 ? group - SEC_EXTRA : labels[group * SEC_LABEL_WORDS + SEC_ID];
}

static struct catalog_text next_key(struct catalog_text *list) {
    int n = 0;
    while (n < list->length && list->data[n] != ',') ++n;
    struct catalog_text key = {list->data, n};
    int consumed = n + (n < list->length);
    list->data += consumed;
    list->length -= consumed;
    return key;
}

// Editor order accepts Integer.parseInt syntax, including leading zeros
// and a plus. Shelf preferences instead compare literal decimal strings.
static bool card_number(struct catalog_text key, bool literal, int *id) {
    if (!key.length) return false;
    bool negative = key.data[0] == '-';
    int i = negative || (!literal && key.data[0] == '+');
    if (i == key.length || (literal && key.data[i] == '0' && (negative || key.length > 1)))
        return false;
    unsigned value = 0;
    for (; i < key.length; ++i) {
        unsigned d = key.data[i] - '0';
        if (d > 9 || value > (INT32_MAX - d) / 10) return false;
        value = value * 10 + d;
    }
    // INT_MIN cannot identify a category. Only -1 through -6 are reserved.
    *id = negative ? -(int)value : (int)value;
    return true;
}

static int card_slot(const int32_t *labels, int m, int id) {
    if (id < 0) {
        if (id < -6) return -1;
        if (id <= -4) return m + (-id - 4);
        return id == SECTION_TOOLS ? 0 : id == SECTION_OTHER ? 1 : 2;
    }
    for (int j = 3; j < m; ++j)
        if (labels[j * SEC_LABEL_WORDS + SEC_ID] == id) return j;
    return -1;
}

static void append_card(int32_t *out, int *used, int32_t *seen, int slot, int id) {
    if (slot < 0 || seen[slot]) return;
    seen[slot] = 1;
    out[(*used)++] = id;
}

// Reuse the pending descriptor area for IDs and membership flags. Expand
// backwards so each final row can hold both move destinations as well.
static int editor_cards(int32_t *out, const int32_t *order, int count, const int32_t *labels,
                        int m, struct catalog_text saved) {
    static_assert(CARD_WORDS == 3 && CAT_STRIDE == 3);
    int32_t *seen = out + m + SEC_EXTRA;
    memset(seen, 0, (m + SEC_EXTRA) * sizeof *seen);
    int used = 0;
    while (saved.length) {
        int id;
        if (card_number(next_key(&saved), false, &id))
            append_card(out, &used, seen, card_slot(labels, m, id), id);
    }
    for (int i = 0; i < count; ++i) {
        int group = order[i];
        append_card(out, &used, seen, group < 0 ? m - group - 1 : group, card_id(labels, group));
    }
    append_card(out, &used, seen, m, -4);
    for (int i = 0; i < m; ++i)
        append_card(out, &used, seen, i, card_id(labels, i));
    append_card(out, &used, seen, m + 1, -5);
    for (int i = used; i-- > 0;) {
        int at = i * CARD_WORDS;
        out[at + CARD_ID] = out[i];
        out[at + CARD_UP] = i ? at - CARD_WORDS : -1;
        out[at + CARD_DOWN] = i + 1 < used ? at + CARD_WORDS : -1;
    }
    return used * CARD_WORDS;
}

// Match HashMap.put(key, size) even for duplicated and obsolete preference
// keys. Empty tokens in the middle count. Trailing empty tokens do not.
// One table for the saved text, no per-key strings or boxed ranks.
static bool shelf_cards(int32_t *order, int *count, const int32_t *labels, int m,
                        int32_t *scratch, struct catalog_cards cards) {
    struct catalog_text saved = cards.saved, omitted = cards.omitted;
    while (saved.length && saved.data[saved.length - 1] == ',') --saved.length;
    int32_t *ranks = scratch, *indices = ranks + m + SEC_EXTRA, *sorted = indices + m + SEC_EXTRA;
    static_assert(CAT_STRIDE == 3);
    for (int i = 0; i < m + SEC_EXTRA; ++i) ranks[i] = INT32_MAX;
    if (saved.length) {
        int tokens = 1;
        for (int i = 0; i < saved.length; ++i) tokens += saved.data[i] == ',';
        struct catalog_text *keys = calloc(tokens, sizeof *keys);
        struct table table = {.keys = keys};
        if (!keys || !create(&table, tokens)) {
            free(keys);
            return false;
        }
        int distinct = 0;
        while (saved.length) {
            struct catalog_text key = next_key(&saved);
            int32_t *slot = bucket(&table, key);
            int id;
            if (card_number(key, true, &id)) {
                int ref = card_slot(labels, m, id);
                if (ref >= 0) ranks[ref] = distinct;
            }
            if (!*slot) {
                keys[distinct++] = key;
                *slot = distinct;
            }
        }
        free(table.slots);
        free(keys);
        for (int i = 0; i < m + SEC_EXTRA; ++i)
            if (ranks[i] == INT32_MAX) ranks[i] = distinct;
    }
    while (omitted.length) {
        int id;
        if (card_number(next_key(&omitted), true, &id)) {
            int ref = card_slot(labels, m, id);
            if (ref >= 0) ranks[ref] = -1;
        }
    }
    for (int i = 0; i < *count; ++i)
        indices[i] = ranks[order[i] < 0 ? m - order[i] - 1 : order[i]];
    int used = sections_visible(indices, *count, sorted);
    for (int i = 0; i < used; ++i) ranks[i] = order[sorted[i]];
    memcpy(order, ranks, used * sizeof *order);
    *count = used;
    return true;
}

static int present(int32_t *data, size_t words, const int32_t *apps, int n, int start,
                   const struct catalog_text *names, int m, const struct catalog_text *target,
                   int mode, bool hidden, int suggestions, const struct catalog_cards *cards) {
    if (mode == SECTION_LAYOUT && (!cards || !cards->editor)) return -1;
    int plan = start + 3 * n + (SEC_LABEL_WORDS + 1) * m + SEC_COUNTS + SEC_NEWEST + SEC_EXTRA;
    int selected = catalog_labels(data + start, words - start, names, m, target);
    if (selected < -1 || !sections_group(apps, data + start, plan + n - start, n, m,
                                       mode, selected, hidden, suggestions)) return -1;

    int counts = port_catalog_counts(start, m);
    int order = port_catalog_order(counts);
    int members = port_catalog_members(order, m);
    int headings = port_catalog_headings(members, n);
    int offers = port_catalog_offers(headings, n);
    int32_t *out = data + plan;
    if (cards && cards->editor) {
        int size = editor_cards(out, data + order, data[counts], data + start, m, cards->saved);
        memmove(data, out, size * sizeof *data);
        return size;
    }
    if (cards && !shelf_cards(data + order, data + counts, data + start, m, out, *cards)) return -1;
    out[CAT_GROUPS] = data[counts];
    out[CAT_HEADINGS] = headings;
    out[CAT_HEADINGS_END] = headings + data[port_catalog_heading_count(counts)];
    out[CAT_OFFERS] = offers;
    out[CAT_OFFER_COUNT] = data[port_catalog_offer_count(counts)];

    // Keep item indices in place, including the independent newest-eight
    // list. Suggestions refer to the Java list. Hidden has no public rows.
    int32_t *row = out + CAT_HEADER;
    for (int i = 0; i < out[CAT_GROUPS]; ++i, row += CAT_STRIDE) {
        int group = data[port_catalog_group(order, i)];
        row[CAT_GROUP] = group;
        bool suggested = port_catalog_suggest(group);
        if (suggested || port_catalog_hidden(group)) {
            row[CAT_OFFSET] = 0;
            row[CAT_LENGTH] = suggested ? gnu_min(4, suggestions) : 0;
        } else if (port_catalog_recent(group)) {
            row[CAT_OFFSET] = port_catalog_newest(counts);
            row[CAT_LENGTH] = data[port_catalog_recent_count(counts)];
        } else {
            int at = start + SEC_LABEL_WORDS * group;
            int begin = data[port_catalog_start(at)];
            row[CAT_OFFSET] = members + begin;
            row[CAT_LENGTH] = data[port_catalog_end(at)] - begin;
        }
    }
    return (int)plan;
}

static int workspace(int start, int n, int m) {
    if (n < 0 || m < 3 || n > INT32_MAX / SEC_APP_WORDS) return -1;
    int64_t plan = start + 3LL * n + (SEC_LABEL_WORDS + 1LL) * m + SEC_COUNTS + SEC_NEWEST + SEC_EXTRA;
    int64_t capacity = CAT_HEADER + (int64_t)CAT_STRIDE * ((int64_t)m + SEC_EXTRA);
    int64_t size = plan + gnu_max(capacity, n);
    return size <= INT32_MAX ? (int)size : -1;
}

int catalog_sections(int32_t *data, size_t words, int n, const struct catalog_text *names, int m,
                     const struct catalog_text *target, int mode, bool hidden, int suggestions) {
    if (!data || n < 0 || n > INT32_MAX / SEC_APP_WORDS || words > INT32_MAX) return -1;
    int start = port_catalog_app(n);
    if (workspace(start, n, m) != (int)words) return -1;
    return present(data, words, data, n, start, names, m, target, mode, hidden, suggestions, nullptr);
}

// Keep the descriptor table, n members and up to eight recents before
// the first source (start + 5*m + 4). Headings and offers follow the
// members in both layouts, so they can safely slide toward the front.
enum { SHEET_PAD = CAT_HEADER + CAT_STRIDE * SEC_EXTRA + SEC_NEWEST - SEC_COUNTS };

int catalog_sheet_size(int n, int m) {
    if (n < 0 || n > INT32_MAX / SEC_APP_WORDS) return -1;
    return workspace(n + SHEET_PAD, n, m);
}

int catalog_sheet(int32_t *work, size_t words, const int32_t *apps, int n,
                  const struct catalog_text *names, int m, const struct catalog_text *target,
                  int mode, bool hidden, int suggestions) {
    if (!work || words > INT32_MAX || catalog_sheet_size(n, m) != (int)words) return -1;
    int start = n + SHEET_PAD;
    for (int j = m; j-- > 0;) work[start + SEC_LABEL_WORDS * j] = work[j];
    int plan = present(work, words, apps, n, start, names, m, target, mode, hidden, suggestions, nullptr);
    return catalog_compact(work, plan);
}

int catalog_card_sheet(int32_t *work, size_t words, const int32_t *apps, int n,
                       const struct catalog_text *names, int m, bool hidden, int suggestions,
                       struct catalog_cards cards) {
    if (!work || words > INT32_MAX || catalog_sheet_size(n, m) != (int)words ||
        !valid(cards.saved) || !valid(cards.omitted)) return -1;
    int start = n + SHEET_PAD;
    for (int j = m; j-- > 0;) work[start + SEC_LABEL_WORDS * j] = work[j];
    int size = present(work, words, apps, n, start, names, m, nullptr,
        cards.editor ? SECTION_LAYOUT : SECTION_SHELF, hidden, suggestions, &cards);
    return cards.editor ? size : catalog_compact(work, size);
}

int catalog_compact(int32_t *data, int plan) {
    if (port_catalog_invalid_plan(plan)) return -1;
    int groups = data[port_catalog_sheet_groups(plan)], end = port_catalog_sheet_row(0, groups);
    memcpy(data, data + plan, end * sizeof *data);
    for (int i = 0; i < groups; ++i) {
        int at = port_catalog_sheet_row(0, i);
        int offset = data[port_catalog_sheet_offset(at)], length = data[port_catalog_sheet_length(at)];
        if (!offset) continue; // Hidden and suggestions use no native members.
        data[port_catalog_sheet_offset(at)] = end;
        for (int k = 0; port_catalog_more_members(k, length); ++k)
            data[end++] = data[port_catalog_member_index(offset, k)];
    }
    int start = data[port_catalog_sheet_headings(plan)], stop = data[port_catalog_sheet_headings_end(plan)];
    data[CAT_HEADINGS] = end;
    for (int i = start; i < stop; ++i) data[end++] = data[i];
    data[CAT_HEADINGS_END] = data[CAT_OFFERS] = end;
    int offers = data[port_catalog_sheet_offers(plan)], count = data[port_catalog_sheet_offer_count(plan)];
    for (int i = 0; i < count; ++i) data[end++] = data[offers + i];
    return end;
}

struct reader {
    uint16_t *p, *end;
    struct catalog_order order;
    int capacity, titles, missing, error;
    struct table table;
};

static bool take(struct reader *r, uint16_t c) {
    while (r->p < r->end && (*r->p == ' ' || *r->p == '\t' || *r->p == '\n' || *r->p == '\r'))
        ++r->p;
    if (r->p == r->end || *r->p != c) return false;
    ++r->p;
    return true;
}

// Unescape into the original span. Escaped surrogate halves are independent
// code units just as in a Java String. No recursion or per-key allocations.
static bool string(struct reader *r, struct catalog_text *out) {
    if (!take(r, '"')) return false;
    uint16_t *begin = r->p, *dest = begin;
    while (r->p < r->end) {
        uint16_t c = *r->p++;
        if (c == '"') {
            *out = (struct catalog_text){begin, dest - begin};
            return true;
        }
        if (c < 32) return false;
        if (c == '\\') {
            if (r->p == r->end) return false;
            switch (c = *r->p++) {
            case '"': case '/': case '\\': break;
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case 'r': c = '\r'; break;
            case 'f': c = '\f'; break;
            case 'b': c = '\b'; break;
            case 'u':
                if (r->end - r->p < 4) return false;
                c = 0;
                for (int i = 0; i < 4; ++i) {
                    int digit = *r->p++;
                    if (digit >= '0' && digit <= '9') digit -= '0';
                    else if (digit >= 'a' && digit <= 'f') digit -= 'a' - 10;
                    else if (digit >= 'A' && digit <= 'F') digit -= 'A' - 10;
                    else return false;
                    c = 16 * c + digit;
                }
                break;
            default: return false;
            }
        }
        *dest++ = c;
    }
    return false;
}

static bool append(struct reader *r, int value) {
    if (r->order.words == r->capacity) {
        int next = r->capacity ? r->capacity * 2 : 32;
        int32_t *saved = realloc(r->order.saved, (size_t)next * sizeof *saved);
        if (!saved) {
            r->error = CATALOG_NOMEM;
            return false;
        }
        r->order.saved = saved;
        r->capacity = next;
    }
    r->order.saved[r->order.words++] = value;
    return true;
}

static bool key(struct reader *r) {
    struct catalog_text name;
    if (!string(r, &name)) return false;
    int found = *bucket(&r->table, name);
    return append(r, found ? found - 1 : r->missing);
}

static bool folder(struct reader *r) {
    struct catalog_text title = {};
    int start = r->order.words;
    bool apps = false;
    do {
        struct catalog_text field;
        if (!string(r, &field) || !take(r, ':')) return false;
        if (equal(field, (struct catalog_text){u"name", 4}) && !title.data) {
            if (!string(r, &title)) return false;
        } else if (equal(field, (struct catalog_text){u"apps", 4}) && !apps) {
            if (!take(r, '[') || !append(r, 0)) return false;
            if (!take(r, ']')) {
                do {
                    if (!key(r)) return false;
                } while (take(r, ','));
                if (!take(r, ']')) return false;
            }
            apps = true;
        } else return false;
    } while (take(r, ','));
    if (!take(r, '}')) return false;
    // A broken folder counts as a stale loose key for cold preload.
    if (!apps) return append(r, r->missing);
    r->order.saved[start] = ~(r->order.words - start - 1);
    if (title.data) {
        int slot = r->order.slots;
        if (slot >= r->titles) {
            int next = gnu_max(slot + 1, r->titles * 2);
            struct catalog_text *names = realloc(r->order.names, (size_t)next * sizeof *names);
            if (!names) {
                r->error = CATALOG_NOMEM;
                return false;
            }
            memset(names + r->titles, 0, (size_t)(next - r->titles) * sizeof *names);
            r->order.names = names;
            r->titles = next;
        }
        r->order.names[slot] = title;
        r->order.titles = slot + 1;
    }
    return true;
}

void catalog_free(struct catalog_order *order) {
    free(order->saved);
    free(order->names);
    *order = (struct catalog_order){};
}

int catalog_decode(struct catalog_order *out, uint16_t *json, int length,
                   const struct catalog_text *keys, int n) {
    if (!out || !json || length < 2 || n < 0 || (n && !keys)) return CATALOG_INVALID;
    // Bound both doubling allocations even on a 32-bit ABI.
    if ((size_t)length > SIZE_MAX / sizeof(struct catalog_text) || length > INT32_MAX / 2)
        return CATALOG_NOMEM;
    for (int i = 0; i < n; ++i)
        if (!valid(keys[i])) return CATALOG_INVALID;
    struct reader r = {.p = json, .end = json + length, .missing = n,
                       .table.keys = keys, .error = CATALOG_INVALID};
    if (!take(&r, '[')) return CATALOG_INVALID;
    if (!take(&r, ']')) {
        if (!create(&r.table, n)) return CATALOG_NOMEM;
        for (int i = 0; i < n; ++i) *bucket(&r.table, keys[i]) = i + 1;
        do {
            if (!(take(&r, '{') ? folder(&r) : key(&r))) goto fail;
            ++r.order.slots;
        } while (take(&r, ','));
        if (!take(&r, ']')) goto fail;
    }
    // JSONArray(String) accepts a complete array followed by trailing text.
    free(r.table.slots);
    *out = r.order;
    return 0;
fail:
    free(r.table.slots);
    catalog_free(&r.order);
    return r.error;
}
