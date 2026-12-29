// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { CONTROL_SLOTS = 12, CONTROL_COLUMNS = 4 };
enum control_change { CONTROL_SET, CONTROL_REMOVE, CONTROL_SWAP };
struct control_edit_grid {
    int left, top, small, large, gap, tiles, add, height;
};
struct control_edit_grid control_edit_grid(int width, int height, int short_side, bool tablet,
                                 int header, int footer, int margin);
struct control_edit_grid control_editor_layout(int width, int height, bool tablet, float density);
int control_change(int32_t order[CONTROL_SLOTS], int count, enum control_change change,
                   int position, int value);

// Low four bits hold the new count, followed by twelve changed slot bits
// (including the add affordance) and a flag for unsaved edits.
enum { CONTROL_DIRTY = 1 << 16 };
int control_edit_step(int32_t order[CONTROL_SLOTS], int count, enum control_change action,
                      int index, int value, const int32_t *original, int saved);
// Emit just the changed views but refresh all move targets. Appending a
// tile makes the previous last tile movable without rebinding that view.
enum control_binding { CONTROL_EMPTY, CONTROL_ADD, CONTROL_TILE };
struct control_bindings {
    int count, dirty, updates;
    int earlier[CONTROL_SLOTS], later[CONTROL_SLOTS];
    struct { int index, kind; } update[CONTROL_SLOTS];
};
bool control_bindings(struct control_bindings *out, int result);

int control_edit_page(int page, float down, float up, int threshold);

// Layout suffix for the board, after the original eight grid words.
struct control_board {
    int padding, remove, height;
    struct { int x, y; } slots[CONTROL_SLOTS];
};
struct control_board control_board(const struct control_edit_grid *g, int available, int tap);

// The picker and recorder keep their Android objects in their original order.
// Text is packed in UTF-16, with exclusive ends, including empty labels.
struct control_catalog {
    int count, length;
    const int32_t *ends;
    const uint16_t *text;
    int32_t *matches;
};
// Byte offsets within one direct buffer shared by packing and all queries.
struct control_catalog_layout { int ends, text, length; };
bool control_catalog_layout(struct control_catalog_layout *out, int count, int64_t bytes);
int control_filter(struct control_catalog c, const uint16_t *query, int length,
                   const int32_t *order, int used);
int control_packages(struct control_catalog c, const uint16_t *self, int length);

// Editor drawings in paint order. Keep fractional Canvas coordinates until
// rasterization, except for Drawable bounds which Android takes as integers.
enum control_preview_op { PREVIEW_BOX, PREVIEW_METER, PREVIEW_ICON, PREVIEW_TITLE, PREVIEW_TEXT };
enum { PREVIEW_CAPACITY = 30 };
struct control_preview_item {
    int op;
    uint32_t value; // ARGB, symbol index or text index
    float x, y, right, bottom, size, clip;
};
struct control_preview {
    float x, y, scale;
    int count;
    struct control_preview_item items[PREVIEW_CAPACITY];
};
void control_preview(struct control_preview *, const struct control_edit_grid *,
                     int page, int width, int height, float density);

// Drawable bounds are integer words and the unused size/clip fields
// carry the icon/text colors. The other Canvas operands stay binary32.
int control_preview_words(int32_t *out, const struct control_preview *p, int page);

// A nonnegative request is a tapped page. A probe asks whether the scroll
// view gets first refusal and in which direction. No view access from C.
enum control_page_request { CONTROL_PROBE = -2, CONTROL_RELEASE = -1 };
enum control_page_result {
    CONTROL_KEEP = -1, CONTROL_BACK = 4, CONTROL_FORWARD = 8,
    CONTROL_CAPTURE = 16, CONTROL_SCROLL_UP = 32, CONTROL_SCROLL_DOWN = 64
};
int control_navigate(int page, int request, float down, float y, float density, bool reduced);

// Replay prefix followed by symbol, ink, four bounds and three vector
// transform words per icon. Word 3 ends the drawing commands.
enum { PREVIEW_WORDS = 4 + 10*PREVIEW_CAPACITY };
int control_preview_pack(int32_t out[PREVIEW_WORDS], const struct control_preview *, int page);

// Consume the editor grid header and reuse it for the scaled Canvas preview.
int control_preview_background(int32_t out[PREVIEW_WORDS], int32_t grid[7]);
