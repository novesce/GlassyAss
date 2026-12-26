// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// The standalone API 1 package has a freestanding libfast with no dynamic
// dependencies. Its caller supplies Build.VERSION.SDK (also on API 3-28).
// Only the embedded, hosted APK has Bionic and the API 26 sysroot.
#if defined(__ANDROID__) && __STDC_HOSTED__ && defined(__ANDROID_MIN_SDK_VERSION__) && __ANDROID_MIN_SDK_VERSION__ >= 26
#include <android/api-level.h>
#include <dlfcn.h>
static int legacy_platform(int sdk) {
    int level = -1;
    if (sdk >= 29) {
        void *lib = dlopen("libc.so", RTLD_NOW | RTLD_LOCAL);
        if (lib) {
            int (*device_api)(void) = (int (*)(void))dlsym(lib, "android_get_device_api_level");
            if (device_api) level = device_api();
            dlclose(lib);
        }
    }
#if __ANDROID_API__ < 29
    // The NDK's inline implementation reads ro.build.version.sdk.
    if (level < 1) level = android_get_device_api_level();
#endif
    return level > 0 && level < sdk ? level : sdk;
}
#else
static int legacy_platform(int sdk) { return sdk; }
#endif
