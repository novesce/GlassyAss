// SPDX-License-Identifier: GPL-3.0-only
#ifndef GLASSYASS_CONTROL_SETTINGS_H
#define GLASSYASS_CONTROL_SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

struct control_row {
    int divider, end, height, indent;
};
struct control_options {
    struct control_row plain, icon;
    int start, symbol, vertical, gap, next, track_w, track_h, line, check;
};
struct control_options control_options(float density, int screen_width);

struct control_switch {
    uint32_t track;
    float progress, left, top, right, bottom;
};

// Fraction is the eased ValueAnimator time. Start is the previous physical
// sample, so a second tap can reverse an unfinished slide without a jump.
struct control_switch control_switch_frame(int width, int height, float density,
                                           bool dark, bool rtl, float start, bool on, float fraction);

// Setup can be interrupted by authentication and Android's permission page.
// Keep the pending choice separate from the grant that can actually be saved.
enum control_setup_event { SETUP_OPEN, SETUP_CHECK, SETUP_TOGGLE };
enum control_setup_flag {
    SETUP_ENABLED = 1, SETUP_WANTED = 2, SETUP_GRANTED = 4, SETUP_PROMPT = 8
};
int control_setup(int event, bool enable, bool enabled, bool wanted, bool granted);
void control_setup_state(uint8_t out[4], int event, bool enable, bool enabled, bool wanted, bool granted);


// The UI thread stages only changed switches. Each request is overwritten
// by its corresponding frame in the same six native-order words.
struct control_slide {
    int width, height, rtl, on;
    float start, fraction;
};
void control_slides(void *rows, int count, float density, bool dark);

struct control_style {
    struct control_options metrics;
    int accent, ripple, stroke, hint, note, back, next;
};
struct control_style control_style(float density, int width, bool dark, int ink);

// Two complete row recipes, common metrics, then mark inks and gradient pairs.
enum { CONTROL_MARKS = 41, CONTROL_TICK = CONTROL_MARKS+10, CONTROL_TRANSFORMS = CONTROL_TICK+9,
       CONTROL_STYLE_WORDS = CONTROL_TRANSFORMS+10*4 };
void control_style_words(int32_t out[CONTROL_STYLE_WORDS], float density, int width, bool dark, int ink);

enum { CONTROL_SLIDE_WORDS = 7 }; // dirty word and six in-place words
void control_switch_rows(int32_t *rows, int count, float density, bool dark);
// The first seven labels are common to multiple screens. Each subsequent
// label has one heading or icon/action word in the style buffer's suffix.
enum control_mark {
    CONTROL_GROUP=-1, CONTROL_BACK_MARK, CONTROL_NEXT, CONTROL_CHECK, CONTROL_BACKGROUND, CONTROL_POSITION,
    CONTROL_EDITOR, CONTROL_RECORD, CONTROL_LANGUAGE, CONTROL_START, CONTROL_VIBRATE
};
enum { CONTROL_MENU_ROWS=9, CONTROL_MENU_WORDS=CONTROL_STYLE_WORDS+CONTROL_MENU_ROWS,
       CONTROL_MENU_CHARS=768, CONTROL_LANGUAGE_CHARS=384 };
// Android supplies Locale.getLanguage(), never the raw preference tag.
int control_menu(uint16_t text[CONTROL_MENU_CHARS], int32_t rows[CONTROL_MENU_ROWS],
                 const uint16_t *language, int length);
int control_languages(uint16_t text[CONTROL_LANGUAGE_CHARS]);
#endif
