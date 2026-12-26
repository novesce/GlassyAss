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
        if ((boolean)restore.invoke(null, scratch, new byte[1], 2) ||
            pack.invoke(null, layers[0], layers[1], before) != null) throw new AssertionError("invalid input");
        System.out.println("60 exact clock rotations, 180 layer comparisons, " + data.length + " packed bytes");
    }
}
