// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <stdbool.h>
#include <stdint.h>

// Android resolves only these four intents. The store always has a fixed handler.
enum { ROLE_DIAL, ROLE_SMS, ROLE_WEB, ROLE_EMAIL, ROLE_HANDLERS };
enum { ROLE_OTHER = 4, ROLE_UNRANKED = 50 };
enum role_theme { ROLE_ORIGINAL, ROLE_THEMED, ROLE_PHOTOS };
enum { ROLE_GOOGLE_FOLDER = -1, ROLE_GAMES_FOLDER = -2 };

enum shortcut_policy { ALWAYS, FALLBACK, OPT_IN };
struct role_shortcut {
    const char *id, *label;
    int icon, rank;
    enum shortcut_policy policy;
};
extern const struct role_shortcut role_shortcuts[];
extern const int role_shortcut_count;
extern const int role_style_count;
const char *role_style_name(int style);
int role_style(const char *pkg);
int role_dock(const char *pkg);

// Copied as an opaque eight-byte value on each Item. Only C interprets it.
// No pointers or references to the scan survive publication to the UI.
struct __attribute__((may_alias)) role_placement {
    uint8_t style, rank, dock, score, priority, handlers, mail_id;
    int8_t google;
};
struct role_info {
    struct role_placement placement;
    int role, period, theme_score;
    enum role_theme theme;
};
struct role_info role_classify(const char *pkg, const char *activity,
                               const char *const handlers[ROLE_HANDLERS]);
bool role_preload(const struct role_info *app);
// Artwork.Roles keeps four words per activity. Resolve both live-icon
// schedules at scan time, since the power mode can change after binding.
enum { ROLE_FIELDS = 4, ROLE_PRELOAD = 1, ROLE_INCLUDED = 2,
       ROLE_SECONDS = 4, ROLE_MINUTES = 8, ROLE_LITE_SHIFT = 2 };
void role_fields(const struct role_info *rows, int count, int shortcuts, int mask, int *out);
struct role_columns { int id, label, icon; };
struct role_columns role_columns(int index);
// Map negative folder references to the first member's scratch slot.
void role_folders(int *plan, int size);
// Non-exported activities are zero rows. Resolve ties in PackageManager order.
// Defaults only. Explicit Mini Apps choices take precedence over this mask.
int roles_choose(struct role_info *apps, int count, bool themed);
// Output: Google count, Games count, member indices for each, then ordered
// item indices (negative folder IDs). Allocate count + 4 words.
int roles_layout(const struct role_placement *apps, const uint8_t *games, int count,
                 int columns, int dock, int *out);

// Use the role output buffer as a temporary package index. A zero tag
// excludes the row. Otherwise the high bits identify the first package
// occurrence (one based), even for repeated components in the label cache.
enum { ROLE_DUPLICATE = 64, ROLE_PACKAGE_SHIFT = 8 };
enum role_match { DIFFERENT_PACKAGE, ACTIVITY_ALIAS, SAME_COMPONENT, MATCH_FAILED };
typedef enum role_match (*role_compare)(void *context, int row, int previous);
typedef bool (*role_alias_hash)(void *context, int row, unsigned *hash);
unsigned role_inventory(int *scratch, int count, int row, const char *package,
                        role_compare compare, role_alias_hash alias_hash, void *context);
// Android packs game membership into the spare high bit of priority.
// In the UI stream each folder id is immediately followed by its members.
enum { ROLE_GAME = 128 };
int role_stream(const struct role_placement *apps, int count, int columns, int dock, int *out);
