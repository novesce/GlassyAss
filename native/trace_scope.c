// SPDX-License-Identifier: GPL-3.0-only
#include "trace_scope.h"
#include <android/api-level.h>
#include <dlfcn.h>
#include <jni.h>

struct trace_hooks trace_hooks;
static void *runtime;

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *, void *) {
    // Keep this optional. No loader calls, locks, dynamic strings or clocks
    // in the render/input loops. Labels contain no user or application data.
    if (android_get_device_api_level() < 23) return JNI_VERSION_1_6;
    void *lib = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return JNI_VERSION_1_6;
    struct trace_hooks hooks = {
        .enabled = dlsym(lib, "ATrace_isEnabled"),
        .begin = dlsym(lib, "ATrace_beginSection"),
        .end = dlsym(lib, "ATrace_endSection"),
    };
    if (hooks.enabled && hooks.begin && hooks.end) {
        trace_hooks = hooks;
        runtime = lib;
    } else {
        dlclose(lib);
    }
    return JNI_VERSION_1_6;
}

JNIEXPORT void JNICALL JNI_OnUnload(JavaVM *, void *) {
    if (runtime) dlclose(runtime);
}
