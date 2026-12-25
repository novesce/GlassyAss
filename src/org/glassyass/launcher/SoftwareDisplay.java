// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.opengl.*;
import android.os.Build;
import java.util.Locale;
import static android.opengl.EGL14.*;

// Android can expose a "hardware accelerated" Canvas backed by a CPU GLES
// implementation. In that case render Home directly to the window buffer.
// Only a positive driver identification changes how the window is created.
final class SoftwareDisplay {
    private static Boolean detected;

    static boolean useCanvas(boolean constrained) {
        if (detected != null) return detected;
        if (!constrained && !Build.SUPPORTED_ABIS[0].startsWith("x86")
                && !Build.HARDWARE.equals("ranchu") && !Build.HARDWARE.equals("goldfish"))
            return false;
        try {
            detected = probe();
        } catch (RuntimeException unavailable) {
            detected = false;
        }
        return detected;
    }

    private static boolean software() {
        String id = GLES20.glGetString(GLES20.GL_RENDERER);
        if (id == null) return false;
        id = id.toLowerCase(Locale.ROOT);
        return id.contains("swiftshader") || id.contains("llvmpipe")
            || id.contains("softpipe") || id.contains("software rasterizer");
    }

    private static boolean probe() {
        if (!EGL_NO_CONTEXT.equals(eglGetCurrentContext())) return software();
        EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (EGL_NO_DISPLAY.equals(display) || !eglInitialize(display, null, 0, null, 0))
            return false;
        EGLContext context = EGL_NO_CONTEXT;
        EGLSurface pixel = EGL_NO_SURFACE;
        try {
            int[] request = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
                EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE};
            EGLConfig[] config = new EGLConfig[1];
            int[] count = new int[1];
            if (!eglChooseConfig(display, request, 0, config, 0, 1, count, 0) || count[0] < 1)
                return false;
            context = eglCreateContext(display, config[0], EGL_NO_CONTEXT,
                new int[]{EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}, 0);
            if (EGL_NO_CONTEXT.equals(context)) return false;
            pixel = eglCreatePbufferSurface(display, config[0],
                new int[]{EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE}, 0);
            if (EGL_NO_SURFACE.equals(pixel) || !eglMakeCurrent(display, pixel, pixel, context))
                return false;
            try {
                return software();
            } finally {
                eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            }
        } finally {
            if (!EGL_NO_SURFACE.equals(pixel)) eglDestroySurface(display, pixel);
            if (!EGL_NO_CONTEXT.equals(context)) eglDestroyContext(display, context);
            eglTerminate(display);
        }
    }
}
