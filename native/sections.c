// SPDX-License-Identifier: GPL-3.0-only
#include "sections.h"
#include <string.h>

bool sections_prepare(int32_t *apps, size_t words) {
    if ((!apps && words) || words % SEC_APP_WORDS) return false;
    for (size_t i = 0; i < words; i += SEC_APP_WORDS) {
        int flags = apps[i + SEC_FLAGS];
        if (flags & SECTION_INTERNAL)
            apps[i + SEC_AUTO] = flags & (SECTION_LIBRARY | SECTION_PICKS) ? SECTION_MINI : SECTION_TOOLS;
    }
    return true;
}

static int resolve(const int32_t *labels, int m, int sorted, int id) {
    if (id < 0) {
        int slot = id == SECTION_TOOLS ? 0 : id == SECTION_MINI ? 2 : 1;
        return labels[slot * SEC_LABEL_WORDS + SEC_LABEL];
    }
    // A legacy store can already contain INT_MAX when another custom
    // category is appended. Keep creation order even if the ID wraps.
    for (int j = sorted; j < m; ++j)
        if (labels[j * SEC_LABEL_WORDS + SEC_ID] == id)
            return labels[j * SEC_LABEL_WORDS + SEC_LABEL];
    int lo = 3, hi = sorted;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        int key = labels[mid * SEC_LABEL_WORDS + SEC_ID];
        if (key == id) return labels[mid * SEC_LABEL_WORDS + SEC_LABEL];
        if (key < id) lo = mid + 1;
        else hi = mid;
    }
    return labels[SEC_LABEL_WORDS + SEC_LABEL]; // Unknown or deleted ID.
}

static int64_t installed(const int32_t *app) {
    return (int64_t)app[SEC_HIGH] * INT64_C(4294967296) + (uint32_t)app[SEC_LOW];
}

static void newest(const int32_t *apps, int *count, int32_t *recent, int i) {
    int pos = *count;
    int64_t time = installed(apps + i * SEC_APP_WORDS);
    // Strict comparison leaves equal timestamps in locale order.
    while (pos && installed(apps + recent[pos - 1] * SEC_APP_WORDS) < time) {
        if (pos < SEC_NEWEST) recent[pos] = recent[pos - 1];
        --pos;
    }
    if (pos < SEC_NEWEST) recent[pos] = i;
    if (*count < SEC_NEWEST) ++*count;
}

static void include(int32_t *labels, int32_t *order, int *count, int index, bool shelf) {
    int32_t *label = labels + index * SEC_LABEL_WORDS;
    if (label[SEC_LISTED] || (shelf && !label[SEC_END])) return;
    label[SEC_LISTED] = 1;
    order[(*count)++] = index;
}

bool sections_build(int32_t *data, size_t words, int n, int m, int mode, int target,
                    bool hidden, int suggestions) {
    if (!data || n < 0 || m < 3 ||
        words > INT32_MAX || words != (SEC_APP_WORDS + 4ULL) * n + (SEC_LABEL_WORDS + 1ULL) * m
            + SEC_COUNTS + SEC_NEWEST + SEC_EXTRA) return false;

    int start = n * SEC_APP_WORDS;
    return sections_group(data, data + start, words - start, n, m, mode, target, hidden, suggestions);
}

bool sections_group(const int32_t *data, int32_t *labels, size_t words, int n, int m,
                    int mode, int target, bool hidden, int suggestions) {
    if (!labels || (n && !data) || n < 0 || n > INT32_MAX / SEC_APP_WORDS || m < 3 ||
        target < -1 || target >= m || mode < SECTION_MANAGE || mode > SECTION_LAYOUT || suggestions < 0 ||
        words > INT32_MAX || words != 4ULL * n + (SEC_LABEL_WORDS + 1ULL) * m
            + SEC_COUNTS + SEC_NEWEST + SEC_EXTRA) return false;
    int32_t *counts = labels + m * SEC_LABEL_WORDS;
    int32_t *recent = counts + SEC_COUNTS, *order = recent + SEC_NEWEST;
    int32_t *members = order + m + SEC_EXTRA, *headings = members + n;
    int32_t *offers = headings + n, *resolved = offers + n;
    memset(counts, 0, SEC_COUNTS * sizeof *counts);
    // Members is unused until the final scatter. Borrow it as a set of
    // already offered preference keys while building the Add Apps sheet.
    int32_t *seen = members;
    if (target >= 0) memset(seen, 0, (size_t)n * sizeof *seen);
    if (labels[SEC_ID] != SECTION_TOOLS || labels[SEC_LABEL_WORDS + SEC_ID] != SECTION_OTHER ||
        labels[2 * SEC_LABEL_WORDS + SEC_ID] != SECTION_MINI) return false;
    int sorted = m;
    for (int j = 0; j < m; ++j) {
        int32_t *label = labels + j * SEC_LABEL_WORDS;
        if (label[SEC_LABEL] < 0 || label[SEC_LABEL] > j ||
            (j >= 3 && label[SEC_ID] < 0)) return false;
        if (j > 3 && j < sorted && label[SEC_ID] <= labels[(j - 1) * SEC_LABEL_WORDS + SEC_ID])
            sorted = j;
        label[SEC_END] = label[SEC_LISTED] = 0;
    }

    bool shelf = mode == SECTION_SHELF || mode == SECTION_LAYOUT;
    int visible = 0, previous = 0;
    for (int i = 0; i < n; ++i) {
        const int32_t *app = data + i * SEC_APP_WORDS;
        if ((unsigned)app[SEC_SCAN] >= (unsigned)n || (unsigned)app[SEC_SCOPE] >= (unsigned)n)
            return false;
        if (app[SEC_FLAGS] & SECTION_CONCEALED) {
            resolved[i] = -1;
            continue;
        }
        int group = resolved[i] = resolve(labels, m, sorted, app[SEC_SELECTED]);
        labels[group * SEC_LABEL_WORDS + SEC_END]++;
        if (shelf) {
            if (!(app[SEC_FLAGS] & SECTION_INTERNAL)) {
                if (mode == SECTION_LAYOUT) counts[SEC_RECENTS] = 1;
                else newest(data, counts + SEC_RECENTS, recent, i);
            }
            if (mode != SECTION_LAYOUT && (!visible || app[SEC_BUCKET] != previous))
                headings[counts[SEC_HEADINGS]++] = visible;
            previous = app[SEC_BUCKET];
        }
        ++visible;
        if (target >= 0 && target != group && !seen[app[SEC_SCOPE]]) {
            seen[app[SEC_SCOPE]] = 1;
            offers[counts[SEC_OFFERS]++] = i;
        }
    }

    int groups = 0, mini = labels[2 * SEC_LABEL_WORDS + SEC_LABEL];
    if (shelf) {
        if (suggestions) order[groups++] = SECTION_SUGGEST;
        if (counts[SEC_RECENTS]) order[groups++] = SECTION_RECENT;
        include(labels, order, &groups, mini, true);
    }
    for (int j = 3; j < m; ++j)
        if (labels[j * SEC_LABEL_WORDS + SEC_ID] >= SECTION_CUSTOM)
            include(labels, order, &groups, labels[j * SEC_LABEL_WORDS + SEC_LABEL], shelf);
    for (int i = 0; i < n; ++i) {
        int group = resolved[data[i * SEC_APP_WORDS + SEC_SCAN]];
        if (group >= 0) include(labels, order, &groups, group, shelf);
    }
    if (mode == SECTION_ASSIGN)
        for (int j = 0; j < m; ++j)
            include(labels, order, &groups, labels[j * SEC_LABEL_WORDS + SEC_LABEL], false);
    if (shelf && hidden) order[groups++] = SECTION_HIDDEN;
    counts[SEC_GROUPS] = groups;
    // The editor needs natural order only, never the member scatter.
    if (mode == SECTION_LAYOUT) return true;

    // Stable counting sort. Only the shelf prepends Library activities to
    // Mini Apps, in reverse encounter order just like repeated add(0, item).
    int offset = 0;
    for (int j = 0; j < m; ++j) {
        int32_t *label = labels + j * SEC_LABEL_WORDS;
        int count = label[SEC_END];
        label[SEC_BEGIN] = label[SEC_END] = offset;
        offset += count;
    }
    int32_t *first = labels + mini * SEC_LABEL_WORDS;
    if (shelf)
        for (int i = n; i-- > 0;) {
            const int32_t *app = data + i * SEC_APP_WORDS;
            if (resolved[i] == mini && (app[SEC_FLAGS] & SECTION_LIBRARY))
                members[first[SEC_END]++] = i;
        }
    for (int i = 0; i < n; ++i) {
        const int32_t *app = data + i * SEC_APP_WORDS;
        int group = resolved[i];
        if (group < 0) continue;
        if (shelf && group == mini && (app[SEC_FLAGS] & SECTION_LIBRARY)) continue;
        members[labels[group * SEC_LABEL_WORDS + SEC_END]++] = i;
    }
    return true;
}

struct sections_rail sections_measure(int count, int available, int full, int pitch, int inset) {
    if (full < available) full = available;
    float step = (float)full / (count > 0 ? count : 1);
    if (step > pitch) step = pitch;
    float origin = (full - step * count) * .5f - inset;
    return (struct sections_rail){step, origin > 0 ? origin : 0};
}

int sections_touch(int action, float y, float step, int count, int last, int ascent, int pitch) {
    if (!(step > 0)) return SECTION_REJECT;
    if (action == 1 || action == 3) return SECTION_RESET;
    if (action != 0 && action != 2) return SECTION_KEEP;
    if (action == 0 && (y < 0 || y >= count * step)) return SECTION_REJECT;
    float row = y / step;
    if (!(y >= 0 && row < count)) return SECTION_KEEP;
    int i = (int)row;
    return i != last && y - i * step < step * ascent / pitch ? i : SECTION_KEEP;
}

int sections_jump(const int32_t *positions, int count, int current, bool forward) {
    int lo = 0, hi = count;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (positions[mid] < current || (forward && positions[mid] == current)) lo = mid + 1;
        else hi = mid;
    }
    int index = forward ? lo : lo - 1;
    return index >= 0 && index < count ? positions[index] : -1;
}

// Sort indices only. The member ranges and the alphabetical search index
// stay intact when a card is moved or hidden. The default skips this pass.
int sections_visible(const int32_t *ranks, int n, int32_t *order) {
    int used = 0;
    for (int i = 0; i < n; ++i) {
        if (ranks[i] < 0) continue;
        int j = used++;
        while (j > 0 && ranks[order[j - 1]] > ranks[i]) {
            order[j] = order[j - 1];
            --j;
        }
        order[j] = i;
    }
    return used;
}
