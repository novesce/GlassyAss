// SPDX-License-Identifier: GPL-3.0-only
#include <dlfcn.h>
#include <jni.h>
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>

static_assert(__STDC_VERSION__ >= 202311L && __ANDROID_API__ == 26);
static_assert(!__BIONIC_AVAILABILITY_GUARD(27));
static_assert(RTLD_LOCAL == 0 && RTLD_NOW == (sizeof(void *) == 4 ? 0 : 2));
static atomic_uint hits;

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_probe(JNIEnv *env, jclass cls, jint value) {
    volatile char sample[32] = {0};
    atomic_fetch_add_explicit(&hits, 1, memory_order_relaxed);
    return (int)sin(value) + sample[(unsigned)value % 32] + android_get_device_api_level();
}
