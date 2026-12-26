// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.Intent;
import android.graphics.*;
import android.view.*;
import android.widget.*;
import java.io.File;

// One optional photo per launcher. Publish the sharp and blurred variants
// together on the UI thread. Each is a read-only texture from that point on.
final class ControlBackground {
    private Bitmap sharp, soft;
    private boolean loading, photo, image, blur;
    private int generation;
    private static native int[] previewPlan(int count, int height, float density);
    private static native void crop(float[] out, int w, int h, int sw, int sh);
    private final RectF dest = new RectF();
    private int viewW, viewH, sourceW, sourceH;
    private float[] bounds;
    private RectF destination(int w, int ht, int sw, int sh) {
        if (bounds == null) bounds = new float[4];
        if (w != viewW || ht != viewH || sw != sourceW || sh != sourceH) {
            crop(bounds, w, ht, sw, sh);
            dest.set(bounds[0], bounds[1], bounds[2], bounds[3]);
            viewW = w;
            viewH = ht;
            sourceW = sw;
            sourceH = sh;
        }
        return dest;
    }
    private final Paint filter = new Paint(Paint.FILTER_BITMAP_FLAG);
    private java.lang.ref.WeakReference<View> preview, panel;
    void attach(View root) { panel = new java.lang.ref.WeakReference<>(root); }

    static boolean blurred(Home h) {
        return h.prefs.getBoolean("cc_blur",true) && (h.blur() || h.frost());
    }
    static void blur(Home h,boolean enabled) {
        h.prefs.edit().putBoolean("cc_blur",enabled).apply();
        h.controlBackground.prepare(h);
    }

    void changed(Home h) {
        generation++;
        loading = false;
        sharp = soft = null;
        h.prefs.edit().putBoolean("cc_photo",true).putBoolean("cc_image",true).apply();
        View p = preview == null ? null : preview.get();
        if (p != null && p.isAttachedToWindow()) show(h);
        else prepare(h);
    }

    void prepare(Home h) {
        photo = h.prefs.getBoolean("cc_photo",false);
        image = h.prefs.getBoolean("cc_image",true);
        blur = blurred(h) && !(photo && h.lite());
        if (h.fast()) return;
        if (!photo || !image || sharp != null || loading || h.optics.isShutdown()) return;
        int version = ++generation;
        loading = true;
        h.optics.execute(() -> {
            Bitmap bitmap = null, small = null;
            try {
                BitmapFactory.Options options = new BitmapFactory.Options();
                options.inPreferredConfig = Bitmap.Config.ARGB_8888;
                options.inSampleSize = 2;
                bitmap = BitmapFactory.decodeFile(new File(h.getFilesDir(),"control-image").getPath(),options);
                if (bitmap != null && !h.lite()) {
                    small = Bitmap.createScaledBitmap(bitmap,Math.max(1,bitmap.getWidth()/5),
                        Math.max(1,bitmap.getHeight()/5),true);
                    if (small == bitmap || !small.isMutable()) small = small.copy(Bitmap.Config.ARGB_8888,true);
                    if (!Home.blurPanel(small)) small = null;
                    bitmap.prepareToDraw();
                    if (small != null) small.prepareToDraw();
                }
            } catch (RuntimeException | OutOfMemoryError ignored) {
                small = null;
            }
            Bitmap ready = bitmap, blurred = small;
            h.ui.post(() -> {
                if (version != generation || h.ptr == 0) return;
                loading = false;
                sharp = ready;
                soft = blurred;
                if (ready == null) h.prefs.edit().remove("cc_photo").apply();
                View p = preview == null ? null : preview.get();
                if (p != null) p.invalidate();
                View target = panel == null ? null : panel.get();
                if (target != null) target.invalidate();
            });
        });
    }
    void trim() {
        generation++;
        loading = false;
        sharp = soft = null;
    }

    static void paint(Home h, Canvas c, int w, int ht) {
        if (h.fast()) {
            c.drawColor(Surface.FAST_BG);
            return;
        }
        ControlBackground cache = h.controlBackground;
        Bitmap source = cache.image && cache.photo ? (cache.blur ? cache.soft : cache.sharp) : null;
        if (source == null) source = cache.blur ? h.surface.controlBlur : h.surface.wallpaper;
        if (source != null && !source.isRecycled()) {
            RectF dest = cache.destination(w, ht, source.getWidth(), source.getHeight());
            c.drawBitmap(source,null,dest,cache.filter);
        } else c.drawColor(0xff172039);
        c.drawColor(cache.image ? 0x54000000 : 0x74000000);
    }

    static void show(Home h) {
        ControlSettings settings = new ControlSettings(h);
        LinearLayout content = settings.page("Background",() -> ControlSettings.show(h));
        content.setGravity(Gravity.CENTER_HORIZONTAL);
        ControlBackground cache = h.controlBackground;
        cache.prepare(h);
        String[] ids = ControlEditor.items(h);
        // Five editor fields, preview size, then bounds and center per symbol.
        int[] grid = previewPlan(ids.length, h.surface.getHeight(), h.density);
        ControlEditorPreview controls = new ControlEditorPreview(h,0,grid);
        android.graphics.drawable.Drawable[] symbols = new android.graphics.drawable.Drawable[ids.length];
        for (int i=0;i<ids.length;i++) {
            Bitmap app = ControlEditor.icon(h,ids[i]);
            symbols[i] = app == null ? new ControlGlyphs(h,ids[i])
                : new android.graphics.drawable.BitmapDrawable(h.getResources(),app);
            int at = 7 + 6*i;
            symbols[i].setBounds(grid[at++],grid[at++],grid[at++],grid[at]);
        }
        View sample = new View(h) {
            final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG);
            @Override protected void onDraw(Canvas canvas) {
                paint(h,canvas,getWidth(),getHeight());
                canvas.save();
                canvas.scale(getWidth()/100f,getWidth()/100f);
                controls.onDraw(canvas);
                ink.setColor(0x40ffffff);
                int at = 11;
                for (android.graphics.drawable.Drawable symbol : symbols) {
                    canvas.drawCircle(grid[at],grid[at+1],9,ink);
                    symbol.draw(canvas);
                    at += 6;
                }
                canvas.restore();
            }
        };
        cache.preview = new java.lang.ref.WeakReference<>(sample);
        sample.setBackground(h.rounded(0xff16161a,18));
        sample.setClipToOutline(true);
        sample.setContentDescription("Preview Control Center");
        sample.setOnClickListener(v -> h.showControls(() -> show(h)));
        content.addView(sample,grid[5],grid[6]);
        TextView change = ControlPosition.label(h,"Change Image");
        change.setTextColor(0xff0a84ff);
        change.setGravity(Gravity.CENTER);
        change.setOnClickListener(v -> {
            Intent choose = new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("image/*")
                .addCategory(Intent.CATEGORY_OPENABLE);
            try { h.owner().startActivityForResult(choose,911); }
            catch (android.content.ActivityNotFoundException | SecurityException ex) {
                Toast.makeText(h,"No image picker available",Toast.LENGTH_SHORT).show();
            }
        });
        content.addView(change,-1,h.dp(54));
        LinearLayout options = ControlPosition.group(h,content);
        Runnable update = () -> { cache.prepare(h); sample.invalidate(); };
        settings.option(options,"Background Image","cc_image",true,update);
        settings.option(options,"Blur Effect","cc_blur",true,update);
    }
}
