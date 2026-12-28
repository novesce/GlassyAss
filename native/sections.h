// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SECTION_TOOLS = -2, SECTION_OTHER = -1, SECTION_MINI = -3, SECTION_CUSTOM = 100 };
enum { SECTION_INTERNAL = 1, SECTION_LIBRARY = 2, SECTION_PICKS = 4, SECTION_CONCEALED = 8 };
enum { SECTION_MANAGE, SECTION_SHELF, SECTION_ASSIGN, SECTION_LAYOUT };
enum { SECTION_RECENT = -1, SECTION_HIDDEN = -2, SECTION_SUGGEST = -3 };

// Native and Java share int32 words. Rows are in locale order. The SCAN
// column is a separate permutation: SCAN[i] is the i-th discovered app.
// SCOPE identifies the preference key, BUCKET the exact ICU heading.
enum { SEC_FLAGS, SEC_AUTO, SEC_SCAN, SEC_SCOPE, SEC_BUCKET, SEC_LOW, SEC_HIGH, SEC_SELECTED, SEC_APP_WORDS };

// Resolve automatic categories once per scan, before preference overrides.
bool sections_prepare(int32_t *apps, size_t words);

// Layout after the app rows, mirrored by Catalog.Sections:
//   m label records: persistent id, canonical label index, begin, end, listed
//   4 counts (groups, recent, headings, offered), 8 recent indices
//   m+3 group indices, then n each of members, headings, offers and scratch.
// Labels start with Utilities, Other, Mini Apps, then Android and custom
// IDs in creation order. Equal display names share a canonical index. For the Add Apps
// sheet, target is a canonical label index; pass -1 to omit the offer list.
enum { SEC_ID, SEC_LABEL, SEC_BEGIN, SEC_END, SEC_LISTED, SEC_LABEL_WORDS };
enum { SEC_GROUPS, SEC_RECENTS, SEC_HEADINGS, SEC_OFFERS, SEC_COUNTS };
enum { SEC_NEWEST = 8, SEC_EXTRA = 3 };
bool sections_build(int32_t *data, size_t words, int n, int m, int mode, int target,
                    bool hidden, int suggestions);

// Same layout from the label records onward, borrowing read-only scan rows.
bool sections_group(const int32_t *apps, int32_t *labels, size_t words, int n, int m,
                    int mode, int target, bool hidden, int suggestions);

// Index rail. Negative results reject a DOWN, pass through a gap, or
// clear the last haptic target on UP/CANCEL. Nonnegative results select.
enum { SECTION_REJECT = -1, SECTION_KEEP = -2, SECTION_RESET = -3 };
struct sections_rail { float step, origin; };
struct sections_rail sections_measure(int count, int available, int full, int pitch, int inset);
int sections_touch(int action, float y, float step, int count, int last, int ascent, int pitch);
int sections_jump(const int32_t *positions, int count, int current, bool forward);

// Non-negative ranks select visible cards. Ties keep discovery order.
int sections_visible(const int32_t *ranks, int n, int32_t *order);
