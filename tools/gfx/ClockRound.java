// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import java.lang.reflect.Method;

// Exercises Android's actual premultiplied pixels and Canvas filter.
// No icon pack or private launcher data is needed.
public final class ClockRound {
    private static Bitmap bitmap(int w, int h) {
        return Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
    }

    public static void main(String[] args) throws Exception {
        Class.forName("org.glassyass.launcher.Home");
        Method pack = Artwork.class.getDeclaredMethod("packHands", Bitmap.class, Bitmap.class, Bitmap.class);
        Method restore = Artwork.class.getDeclaredMethod("restoreHand", Bitmap.class, byte[].class, int.class);
        pack.setAccessible(true);
        restore.setAccessible(true);
        Bitmap[] layers = {bitmap(521, 512), bitmap(521, 512), bitmap(521, 512)};
        Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
        for (int i = 0; i < layers.length; i++) {
            Canvas c = new Canvas(layers[i]);
            paint.setColor(0x9e435563 + i * 0x2025070c);
            c.drawRoundRect(249 + i, 125 - 53 * i, 273 - i, 276 + 4 * i, 8, 8, paint);
        }
        byte[] data = (byte[])pack.invoke(null, (Object[])layers);
        if (data == null || data.length > 128 * 1024) throw new AssertionError("bad clock size");
        Bitmap scratch = layers[0].copy(Bitmap.Config.ARGB_8888, true);
        Bitmap before = bitmap(241, 241), after = bitmap(241, 241);
        Canvas a = new Canvas(before), b = new Canvas(after);
        RectF r = new RectF(0.25f, 0.5f, 240.25f, 240.5f);
        paint.setColor(Color.WHITE);
        for (int second = 0; second < 60; second++) {
            before.eraseColor(0xff141313);
            after.eraseColor(0xff141313);
            for (int i = 0; i < 3; i++) {
                if (!(boolean)restore.invoke(null, scratch, data, i) || !layers[i].sameAs(scratch))
                    throw new AssertionError("hand " + i);
                float angle = second * 6 + i * 91.5f;
                a.save(); b.save();
                a.rotate(angle, 120, 120); b.rotate(angle, 120, 120);
                a.drawBitmap(layers[i], null, r, paint);
                b.drawBitmap(scratch, null, r, paint);
                a.restore(); b.restore();
            }
            if (!before.sameAs(after)) throw new AssertionError("rotation " + second);
        }
        Bitmap month = bitmap(512, 512);
        Canvas m = new Canvas(month);
        // app_process has no Android font service. Use antialiased marks
        // across the same cells here and actual text in the Home comparison.
        for (int i = 1; i <= 31; ++i) {
            int x = i % 7 * 64 + 18, y = i / 7 * 64 + 92;
            m.drawRoundRect(x, y, x + 7, y + 21, 3, 3, paint);
        }
        m.drawCircle(260, 179, 28, paint);
        m.drawCircle(511, 511, 7, paint);
        byte[] runs = Artwork.packMonth(month);
        if (runs == null || runs.length > 262144) throw new AssertionError("month span limit");
        for (int step = 0; step < 60; ++step) {
            before.eraseColor(0xff141313);
            after.eraseColor(0xff141313);
            r.set(.25f, .5f, 161.5f + step, 161.75f + step);
            if (!(boolean)restore.invoke(null, scratch, data, 3)) throw new AssertionError("clear");
            scratch.reconfigure(512, 512, Bitmap.Config.ARGB_8888);
            if (!scratch.isPremultiplied() || !Artwork.monthLayer(scratch, runs, false) || !scratch.sameAs(month)) throw new AssertionError("month restore");
            a.drawBitmap(month, null, r, paint);
            b.drawBitmap(scratch, null, r, paint);
            if (!before.sameAs(after)) throw new AssertionError("month filtering " + step);
            if (!Artwork.monthLayer(scratch, runs, true)) throw new AssertionError("month clear");
            scratch.reconfigure(521, 512, Bitmap.Config.ARGB_8888);
            if (!(boolean)restore.invoke(null, scratch, data, step % 3) || !scratch.sameAs(layers[step % 3]))
                throw new AssertionError("hand after month");
        }
        System.out.println("60 exact calendar sizes and hand switches, " + runs.length + " month bytes");
        if ((boolean)restore.invoke(null, scratch, new byte[1], 2) ||
            pack.invoke(null, layers[0], layers[1], before) != null) throw new AssertionError("invalid input");
        System.out.println("60 exact clock rotations, 180 layer comparisons, " + data.length + " packed bytes");
    }
}
