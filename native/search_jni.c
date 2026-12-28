// SPDX-License-Identifier: GPL-3.0-only
#include "trace_scope.h"
#include "search.h"
#include "routes.h"
#include <jni.h>

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Catalog_query(
        JNIEnv *env, jclass, jobject buffer, jstring folded, jboolean suggest, jlong now, jint maximum) {
    TRACE_SCOPE("Search");
    jlong bytes = buffer ? (*env)->GetDirectBufferCapacity(env, buffer) : -1;
    if (!folded || bytes < SEARCH_HEADER || bytes > INT32_MAX)
        return SEARCH_INVALID;
    void *data = (*env)->GetDirectBufferAddress(env, buffer);
    jsize length = (*env)->GetStringLength(env, folded);
    // ART may need a temporary allocation to expand a compact String.
    // Use a bounded stack copy for ordinary queries, including embedded NULs.
    jchar local[64];
    if (length <= 64) {
        if (length) (*env)->GetStringRegion(env, folded, 0, length, local);
        return search_window(data, (size_t)bytes, local, length, suggest, now, maximum);
    }
    const jchar *text = (*env)->GetStringChars(env, folded, nullptr);
    if (!text) return SEARCH_NOMEM;
    int found = search_window(data, (size_t)bytes, text, length, suggest, now, maximum);
    (*env)->ReleaseStringChars(env, folded, text);
    return found;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Catalog_rank(
        JNIEnv *env, jclass, jobject buffer, jint length, jboolean suggest, jlong now) {
    TRACE_SCOPE("Search");
    jlong bytes = buffer ? (*env)->GetDirectBufferCapacity(env, buffer) : -1;
    if (bytes < SEARCH_HEADER || bytes > INT32_MAX)
        return SEARCH_INVALID;
    void *data = (*env)->GetDirectBufferAddress(env, buffer);
    return search_direct(data, (size_t)bytes, length, suggest, now);
}


// Replace the metrics pass and suggestion-row pass with one transfer. Grid
// inputs are copied before the scratch array is reused for result identities.
JNIEXPORT void JNICALL Java_org_glassyass_launcher_HomeSearch_overlay(
        JNIEnv *env,jclass,jintArray grid,jintArray out,jfloatArray detail,jfloat density,
        jint width,jint available,jboolean labels,jboolean glass) {
    enum { CELLS=RM_COUNT, SUGGEST=CELLS+SC_BINDINGS, TOTAL=SUGGEST+FIND_SUGGEST_WORDS };
    static_assert(RM_COUNT==23 && SC_FIELDS==11 && TOTAL==67);
    if (!grid || !out || !detail || (*env)->GetArrayLength(env,grid)<9 ||
        (*env)->GetArrayLength(env,out)!=TOTAL || (*env)->GetArrayLength(env,detail)!=2 ||
        !(density>0 && density<=64) || (unsigned)available>FIND_RESULTS) return;
    jint g[9], plan[TOTAL]={};
    jfloat extra[2];
    (*env)->GetIntArrayRegion(env,grid,0,9,g);
    if (g[0]<1 || g[0]>4 || g[2]<0 || g[2]>INT32_MAX-1024) return;
    route_metrics(g[2],density,width,plan,extra);
    struct search_sizes sizes={g[2],g[4],g[6],plan[RM_INSET],plan[RM_ELEVATION],
        plan[RM_HEADING],plan[RM_LABEL_INSET],plan[RM_GAP],plan[RM_ROW]};
    search_cells(plan+CELLS,sizes,labels,available>0,plan[RM_CORNER],glass,g[7]);
    struct route_list rows=route_suggestions(available,g[0]);
    find_suggestions(plan+SUGGEST,rows.first,rows.total,g[1]);
    (*env)->SetFloatArrayRegion(env,detail,0,2,extra);
    (*env)->SetIntArrayRegion(env,out,0,TOTAL,plan);
}
