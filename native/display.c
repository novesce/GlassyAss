// SPDX-License-Identifier: GPL-3.0-only
// Inspect a suspect driver once at Home startup. Keep EGL out of the
// loader's dependency set on devices that never need the probe.
#include "power.h"
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <dlfcn.h>
#include <jni.h>
#include <pthread.h>
#include <android/api-level.h>
#include <malloc.h>
#include <time.h>
#include "trace_scope.h"

static pthread_once_t once = PTHREAD_ONCE_INIT;
static bool software;

static bool probe(void *egl, void *gles) {
#define RESOLVE(lib, name) \
    typeof(&name) p_##name = (typeof(&name))dlsym(lib, #name); \
    if (!p_##name) return false
    RESOLVE(gles, glGetString);
    RESOLVE(egl, eglGetCurrentContext);
    if (p_eglGetCurrentContext() != EGL_NO_CONTEXT)
        return software_renderer((const char *)p_glGetString(GL_RENDERER));

    RESOLVE(egl, eglGetDisplay);
    RESOLVE(egl, eglInitialize);
    RESOLVE(egl, eglChooseConfig);
    RESOLVE(egl, eglCreateContext);
    RESOLVE(egl, eglCreatePbufferSurface);
    RESOLVE(egl, eglMakeCurrent);
    RESOLVE(egl, eglDestroySurface);
    RESOLVE(egl, eglDestroyContext);
    RESOLVE(egl, eglTerminate);
#undef RESOLVE

    EGLDisplay display = p_eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY || !p_eglInitialize(display, nullptr, nullptr)) return false;

    const EGLint request[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
                              EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE};
    const EGLint attrs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    const EGLint size[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
    EGLConfig config;
    EGLint count = 0;
    EGLContext context = EGL_NO_CONTEXT;
    EGLSurface pixel = EGL_NO_SURFACE;
    bool result = false;
    if (!p_eglChooseConfig(display, request, &config, 1, &count) || count < 1) goto done;
    context = p_eglCreateContext(display, config, EGL_NO_CONTEXT, attrs);
    if (context == EGL_NO_CONTEXT) goto done;
    pixel = p_eglCreatePbufferSurface(display, config, size);
    if (pixel != EGL_NO_SURFACE && p_eglMakeCurrent(display, pixel, pixel, context)) {
        result = software_renderer((const char *)p_glGetString(GL_RENDERER));
        p_eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }
done:
    if (pixel != EGL_NO_SURFACE) p_eglDestroySurface(display, pixel);
    if (context != EGL_NO_CONTEXT) p_eglDestroyContext(display, context);
    p_eglTerminate(display);
    return result;
}

static void identify(void) {
    void *egl = dlopen("libEGL.so", RTLD_NOW | RTLD_LOCAL);
    if (!egl) return;
    void *gles = dlopen("libGLESv2.so", RTLD_NOW | RTLD_LOCAL);
    if (gles) {
        software = probe(egl, gles);
        dlclose(gles);
    }
    dlclose(egl);
}

static bool check_driver(int automatic, bool virtual_device) {
#if defined(__x86_64__) || defined(__i386__)
    virtual_device = true;
#endif
    return automatic != FULL || virtual_device;
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_PowerBudget_probeNeeded(
        JNIEnv *, jclass, jint automatic, jboolean emulator, jint selected) {
    return !(render_plan(selected, automatic, false) & RENDER_LEGACY) &&
        check_driver(automatic, emulator);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_PowerBudget_softwarePlan(
        JNIEnv *, jclass, jint selected, jint automatic, jboolean low) {
    return render_plan(selected, automatic, low) | RENDER_DIRECT;
}

// Software ViewGroup fades leave large free layers in Bionic's allocator.
// Return only unused pages, off the display thread, once per cooldown.
// Android 8 devices don't export this option. Never change global decay.
JNIEXPORT void JNICALL Java_org_glassyass_launcher_PanelHost_releaseLayers(JNIEnv *, jclass) {
    static time_t last;
    static pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;
    struct timespec ts;
    if (android_get_device_api_level() < 28 || clock_gettime(CLOCK_MONOTONIC, &ts) ||
        pthread_mutex_trylock(&gate)) return;
    if (!last || ts.tv_sec - last >= 5) {
        last = ts.tv_sec;
        TRACE_SCOPE("Release idle software layers");
        int (*purge)(int, int) = dlsym(RTLD_DEFAULT, "mallopt");
        if (purge) (void)purge(M_PURGE, 0);
    }
    pthread_mutex_unlock(&gate);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_PowerBudget_renderPlan(
        JNIEnv *env, jclass cls, jint selected, jint automatic, jboolean low, jboolean virtual_device) {
    int plan = render_plan(selected, automatic, low);
    if (plan & RENDER_LEGACY) return plan | RENDER_DIRECT;
    if (check_driver(automatic, virtual_device)) {
        pthread_once(&once, identify);
        if (software) plan |= RENDER_DIRECT;
    }
    return plan;
}
