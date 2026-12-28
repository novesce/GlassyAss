// SPDX-License-Identifier: GPL-3.0-only
#include "feed.h"
#include "control_layout.h"
#include "ported.h"
#include <jni.h>
#include <stddef.h>
#include <string.h>

#define PAGE(f) Java_org_glassyass_launcher_ZeroPage_##f

// The measured geometry stays immutable. Reuse the 16-word header and
// the four unused position pairs at the end of the smaller span.
struct page {
    struct feed state;
    int width;
    struct feed_plan plan;
    struct feed_metrics metrics;
    uint8_t children[FEED_CHILDREN];
    union {
        struct zero_span two;
        struct {
            uint8_t measured[offsetof(struct zero_span, offsets[4])];
            struct feed_render_plan render;
        };
    };
    struct zero_span four;
};
static_assert(sizeof(struct page) == sizeof(struct zero_layout));
static_assert(offsetof(struct page, two) == offsetof(struct zero_layout, two));
static_assert(offsetof(struct page, plan) == 16 && offsetof(struct page, metrics) == 40);

static_assert(offsetof(struct page, render) == 116 && offsetof(struct page, four) == 148);
static_assert(sizeof(struct feed_render_plan) == 32 && offsetof(struct page,children)==60);

static struct page *page(JNIEnv *env, jobject layout) {
    if (!layout || (*env)->GetDirectBufferCapacity(env, layout) != sizeof(struct page)) return nullptr;
    return (*env)->GetDirectBufferAddress(env, layout);
}

// A throwaway measurement buffer can return the lens in its first six words.
JNIEXPORT void JNICALL PAGE(predict)(JNIEnv *env, jclass, jobject layout, jint width, jint inset,
                                      jint top, jboolean rtl, jboolean night) {
    struct page *p = page(env, layout);
    if (!p) return;
    struct zero_layout z;
    memcpy(&z, p, sizeof z);
    auto lens = feed_lens(&z, width, inset, top, rtl, night);
    static_assert(sizeof lens == 6 * sizeof(jint));
    memcpy(p, &lens, sizeof lens);
}

JNIEXPORT jboolean JNICALL PAGE(step)(JNIEnv *env, jclass, jobject layout, jint event,
                                      jboolean reduced, jboolean night, jboolean clock,
                                      jfloat density, jintArray style) {
    struct page *p = page(env, layout);
    if (!p) return false;
    // SHOW occurs once, immediately after measure. Snapshot the measured
    // header before converting it into the persistent editor state.
    if (event == FEED_SHOW) {
        struct zero_layout m;
        memcpy(&m, p, offsetof(struct zero_layout, two));
        int ui[FS_FIELDS];
        if (!style || (*env)->GetArrayLength(env,style)!=FS_FIELDS || !feed_style(&m,density,ui)) return false;
        (*env)->SetIntArrayRegion(env,style,0,FS_FIELDS,ui);
        p->state = (struct feed){m.columns, clock, FEED_VIEW};
        p->metrics = (struct feed_metrics){m.top, m.edit_top, m.clock, m.alpha, night};
    }
    unsigned effects = feed_step(&p->state, event, reduced);
    if (!effects) return 0;
    p->metrics.night = night;
    p->plan = feed_plan(p->state, event, effects, p->metrics);
    unsigned ops = feed_commands(effects, &p->plan);
    return feed_dispatch(&p->render, ops, p->plan.flags);
}

JNIEXPORT jint JNICALL PAGE(tiles)(JNIEnv *env, jclass, jobject layout, jint ranked,
                                       jboolean found, jint available, jint flags) {
    struct page *p = page(env, layout);
    if (!p) return FEED_SEARCH;
    bool wide = p->plan.flags & FEED_WIDE;
    const struct zero_span *span = wide ? &p->four : &p->two;
    struct feed_tiles t = feed_targets(ranked, span->count, found, available);
    p->width = span->width;
    feed_render_plan(&p->render, p, port_feed_span_offset(wide ? 37 : 16, 0), t, flags);
    feed_children(p->plan.flags,flags,p->children);
    return t.clock_target;
}
