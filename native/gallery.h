// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Pairs of exclusive UTF-16 offsets delimit each folded filename and folder.
// A -1 folder end reuses the preceding folder without copying or rescanning it.
// Returns absolute row indices in the prefix of ends, in provider order.
int gallery_match(const uint16_t *text, int units, int *ends, int rows,
                  const uint16_t *query, int length, int base);

// Packed MediaStore blocks retain original spelling for getItem(). A block
// outside ASCII needs Android's context-sensitive ROOT fold before matching.
enum { GALLERY_BLOCK=512, GALLERY_NEEDS_ROOT=-2 };
int gallery_search(const uint16_t *text, int units, const int *ends, int rows,
                   const uint16_t *query, int length, int base, bool folded, int *matches);

// Mixed blocks keep only ROOT-folded replacements. Pairs are (field, source
// start) before folding and (field, exclusive replacement end) afterwards.
struct gallery_roots {
    const uint16_t *text;
    int units, count;
    const int *pairs;
};
int gallery_root_fields(const uint16_t *text,int units,const int *ends,int rows,int *pairs);
int gallery_search_roots(const uint16_t *text,int units,const int *ends,int rows,
                         const uint16_t *query,int length,int base,bool folded,int *matches,
                         const struct gallery_roots *roots);

// Append a block directly to the result. The cursor tracks the next absolute
// row, number of matches, and whether this block needs Android's ROOT fold.
enum { SEARCH_BASE, SEARCH_USED, SEARCH_FOLD, SEARCH_FIELDS };
int gallery_append(int total,int rows,int count,int capacity,int cursor[SEARCH_FIELDS]);

// Activity-wide pixels indexed by whole dp through 84. The wider notice
// and both image request sizes follow, then the platform decode choices.
enum { GALLERY_NOTE_WIDTH=85, GALLERY_TILE, GALLERY_PREVIEW,
       GALLERY_PROVIDER_THUMBS, GALLERY_IMAGE_DECODER, GALLERY_LAYOUT };
void gallery_layout(float density, int sdk, int out[GALLERY_LAYOUT]);
enum { GALLERY_SELECTABLE=GALLERY_LAYOUT, GALLERY_INSETS, GALLERY_HIDDEN,
       GALLERY_SHOWN, GALLERY_IMMERSIVE, GALLERY_BARS, GALLERY_SCREEN };
void gallery_screen(float density, int sdk, int out[GALLERY_SCREEN]);

// Screen plan followed by drawable records and shared button metrics.
enum { GS_FILL, GS_RADIUS, GS_STROKE, GS_EDGE, GS_FIELDS };
enum gallery_shape { GS_GLASS, GS_ACTION, GS_CLEAR, GS_PAIR, GS_SEARCH, GS_ACTIVE,
                     GS_INACTIVE, GS_COVER, GS_HEADING, GS_THUMB, GS_COUNT };
enum { GS_BUTTON_SIZE=GALLERY_SCREEN+GS_COUNT*GS_FIELDS, GS_PAD, GS_ACTION_PAD, GS_PAD_Y,
       GS_BUTTON_SP, GS_ARROW_SP, GS_RIPPLE, GS_INK, GS_ACTIVE_INK, GS_MUTED, GS_SUBTITLE,
       GS_BAR_TOP, GS_BAR_MID, GS_BAR_END, GALLERY_GUI };
void gallery_gui(float density,int sdk,int out[GALLERY_GUI]);

// Exact target size for ImageDecoder (false if unnecessary), or power of two
// sample factor in result[0] for BitmapFactory.
bool gallery_decode(int width, int height, int edge, bool legacy, int result[2]);

enum gallery_event {
    PHOTO_RESET, PHOTO_DOWN, PHOTO_CANCEL, PHOTO_UP, PHOTO_PAN, PHOTO_SCALE, PHOTO_TOGGLE, PHOTO_DRAW
};
enum { PHOTO_FACTOR, PHOTO_X, PHOTO_Y, PHOTO_DOWN_X, PHOTO_DOWN_Y, PHOTO_SWIPE,
       PHOTO_LEFT, PHOTO_TOP, PHOTO_RIGHT, PHOTO_BOTTOM, PHOTO_STATE };
// Returns swipe direction (-1, 0, +1). On DRAW, a and b are bitmap dimensions.
// Pan is clamped only at draw time so multiple deltas in a frame accumulate.
int gallery_event(float *state, int event, float a, float b, float value, int width, int height);

// Raw event when index is negative, otherwise a target or a view action.
enum { PHOTO_RETURN=-4, PHOTO_DISMISS=-3, PHOTO_DIRTY=-2, PHOTO_STILL=-1 };
int gallery_gesture(float *state,int event,float a,float b,float value,int w,int h,int index);

// Resolve the final swipe with the drag axis, including reduced-motion releases
// that never established an axis. Returns a photo index or a PHOTO_* action.
int gallery_release(float *state,float x,float y,float threshold,int w,int h,
                    int index,int count,int axis,bool dragging,bool widget);

enum gallery_page { GALLERY_LIBRARY, GALLERY_COLLECTIONS, GALLERY_ALBUM, GALLERY_RESULTS,
                    GALLERY_BACK, GALLERY_SEARCH, GALLERY_FINISH = -1 };
// Submitting a search is distinct from restoring the results page.
int gallery_page(int current, int request, bool loaded, bool empty_query);
enum { BROWSE_FIRST, BROWSE_CLEAR, BROWSE_LIBRARY, BROWSE_COLLECTIONS,
       BROWSE_SINGLE, BROWSE_SELECTION, BROWSE_FIELDS, GALLERY_IGNORE=-2 };
int gallery_browse(int current,int request,bool loaded,bool empty,int first,int groups,
                   int out[BROWSE_FIELDS]);
int gallery_reopen(const int64_t *ids, int rows, const int *subset, int count, int64_t id);

// Thumbnail window and selection. An unchanged or out-of-bounds move is ignored.
enum { STRIP_COUNT, STRIP_START, STRIP_PREVIOUS, STRIP_NEXT, STRIP_FIELDS };
bool gallery_strip(int total, int width_dp, int current, int target, int out[STRIP_FIELDS]);

// A slide updates selection on two cells, or rebinds the whole strip if its
// origin moves. The selected row and every cell position refer to the subset.
enum { STRIP_MAX=5, STRIP_DIRTY=STRIP_FIELDS, STRIP_SELECTED, STRIP_POSITIONS,
       STRIP_PLAN=STRIP_POSITIONS+STRIP_MAX, STRIP_BACK=STRIP_PLAN, STRIP_FORWARD,
       STRIP_NAV, STRIP_END, STRIP_SLOTS, STRIP_VIEW=STRIP_SLOTS+STRIP_MAX, STRIP_TITLE=32 };
struct gallery_view {
    int plan[STRIP_VIEW];
    float alpha[STRIP_MAX], scale[STRIP_MAX];
    char title[STRIP_TITLE];
};
bool gallery_view(int total, int width_dp, int current, int target, bool widget,
                  struct gallery_view *view);

// Shared photo transition. Android supplies the current fit/zoom rectangle,
// a grid anchor and a snapshot at gesture release. One fixed buffer is reused.
enum gallery_motion { GM_OPEN, GM_CLOSE, GM_RETURN, GM_SLIDE, GM_ZOOM, GM_DRAG };
enum { GM_IMAGE=0, GM_TILE=4, GM_DX=8, GM_DY, GM_BEGIN,
       GM_STEP, GM_X, GM_Y, GM_OPENNESS, GM_DIM, GM_CHROME, GM_NEIGHBOR,
       GM_CLIP, GM_DRAW=GM_CLIP+4, GM_LENGTH=GM_DRAW+4 };
// The viewer keeps the neighbor fit across frames, replacing it only on
// image or viewport changes. The original motion prefix remains compatible.
enum { GM_ALPHA=GM_LENGTH, GM_FADE, GM_SIDE, GM_FIT=GM_SIDE+4, GM_FRAME=GM_FIT+4 };
void gallery_neighbor(float p[static GM_FRAME],int bw,int bh,int w,int h);
int gallery_render(float p[static GM_FRAME],int mode,float progress,int w,int h);
enum { GM_HORIZONTAL=1, GM_VERTICAL=2 };
int gallery_motion(float state[static GM_LENGTH], int mode, float progress, int width, int height);

// One decision per access check, provider response or completed search.
// Null captions leave the existing subtitle intact (including "Searching…").
enum gallery_stage { GA_ACCESS, GA_LIBRARY, GA_PHOTOS, GA_OPTIONS, GA_MANAGE };
enum gallery_action { GA_CONTINUE, GA_REFRESH, GA_REQUEST, GA_SETTINGS, GA_SEARCH,
                      GA_OPT_VIEW, GA_OPT_REQUEST, GA_ZOOM_IN, GA_ZOOM_OUT, GA_ACCESS_MENU };
enum { GA_SUBTITLE, GA_TITLE, GA_DETAIL, GA_BUTTON, GA_FIELDS };
enum { GA_ACTION, GA_FORGET, GA_VISIBLE };
struct gallery_panel {
    int values[GA_FIELDS];
    const char *labels[GA_FIELDS];
    char count[48];
};
// For a menu, count is the zoom step and groups indicates a mounted grid.
// Negative actions are visible but disabled. Empty slots have no caption.
void gallery_panel(enum gallery_stage stage,int count,int groups,bool opted,bool granted,
                   bool partial,bool retry,struct gallery_panel *out);

// Snapshot the live transform before Android cancels the old animator.
// During drag, return the neighboring position (including one past either
// edge), or GM_NO_SIDE for vertical motion. Axis stays locked until release.
enum { GM_NO_SIDE=-2 };
int gallery_begin(float p[static GM_FRAME],int mode,int direction);
int gallery_drag(float p[static GM_FRAME],float dx,float dy,int w,int h,int index,int count,int axis);
