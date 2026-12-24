// SPDX-License-Identifier: GPL-3.0-only
#include "mini.h"
#include <android/bitmap.h>
#include <jni.h>
#include <stdlib.h>

#define MINI(name) Java_org_glassyass_launcher_Mini_##name

JNIEXPORT void JNICALL MINI(keypad)(JNIEnv *env, jclass cls, jint width, jint height, jfloat density, jintArray out) {
    if (!out || (*env)->GetArrayLength(env, out) != MINI_BOXES*4) return;
    int boxes[MINI_BOXES][4];
    // A transient zero-size measure must not reuse the previous viewport.
    static const jint empty[MINI_BOXES*4];
    const jint *layout = keypad_layout(width,height,density,boxes) ? &boxes[0][0] : empty;
    (*env)->SetIntArrayRegion(env,out,0,MINI_BOXES*4,layout);
}
JNIEXPORT jint JNICALL MINI(columns)(JNIEnv *env, jclass cls, jint w, jfloat d, jint zoom) {
    return gallery_columns(w,d,zoom);
}
JNIEXPORT jintArray JNICALL MINI(albums)(JNIEnv *env, jclass cls, jintArray ids, jboolean subset, jint target) {
    if (!ids) return NULL;
    int n=(*env)->GetArrayLength(env,ids);
    if (!n || n > 1<<24) return (*env)->NewIntArray(env,0);
    int *temp=malloc(sizeof(int)*(size_t)n*(subset?1:2));
    if (!temp) return NULL;
    int *album=(*env)->GetIntArrayElements(env,ids,NULL);
    if (!album) { free(temp); return NULL; }
    int count=subset ? gallery_subset(album,n,target,temp) : gallery_groups(album,n,temp,temp+n);
    (*env)->ReleaseIntArrayElements(env,ids,album,JNI_ABORT);
    jintArray out=(*env)->NewIntArray(env,subset?count:count*2);
    if (out && count) {
        (*env)->SetIntArrayRegion(env,out,0,count,temp);
        if (!subset) (*env)->SetIntArrayRegion(env,out,count,count,temp+n);
    }
    free(temp);
    return out;
}
JNIEXPORT jstring JNICALL MINI(forecast)(JNIEnv *env,jclass cls,jfloatArray source,jboolean f,jintArray result) {
    enum { COUNT = FORECAST_ROWS * WEATHER_FIELDS };
    float input[COUNT];
    int out[COUNT];
    if (!source || !result || (*env)->GetArrayLength(env,source) != COUNT ||
        (*env)->GetArrayLength(env,result) != COUNT) return NULL;
    (*env)->GetFloatArrayRegion(env,source,0,COUNT,input);
    if (!weather_plan(input,out,f)) return NULL;
    (*env)->SetIntArrayRegion(env,result,0,COUNT,out);
    return (*env)->NewStringUTF(env,weather_name((int)input[2], input[3]!=0));
}
JNIEXPORT void JNICALL MINI(paintWeather)(JNIEnv *env,jclass cls,jobject bitmap,jint symbol,jboolean sky) {
    AndroidBitmapInfo b;
    void *p;
    if (!bitmap || AndroidBitmap_getInfo(env, bitmap, &b) || b.format != ANDROID_BITMAP_FORMAT_RGBA_8888
        || b.width>2048 || b.height>2048 || (!sky && b.width!=b.height)
        || AndroidBitmap_lockPixels(env,bitmap,&p)) return;
    if (sky) weather_sky(p,b.width,b.height,b.stride/4,symbol);
    else weather_icon(p,b.width,b.stride/4,symbol);
    AndroidBitmap_unlockPixels(env,bitmap);
}

JNIEXPORT jboolean JNICALL MINI(settingIcon)(JNIEnv *env,jclass cls,jobject bitmap,jstring name) {
    AndroidBitmapInfo b;
    if (!bitmap || !name || AndroidBitmap_getInfo(env,bitmap,&b) || b.format!=ANDROID_BITMAP_FORMAT_RGBA_8888
        || b.width>2048 || b.width!=b.height) return JNI_FALSE;
    const char *key=(*env)->GetStringUTFChars(env,name,NULL);
    if (!key) return JNI_FALSE;
    void *pixels;
    bool ok=false;
    if (!AndroidBitmap_lockPixels(env,bitmap,&pixels)) {
        ok=setting_icon(pixels,b.width,b.stride/4,key);
        AndroidBitmap_unlockPixels(env,bitmap);
    }
    (*env)->ReleaseStringUTFChars(env,name,key);
    return ok;
}
