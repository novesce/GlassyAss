// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.*;
import android.graphics.*;
import android.media.ExifInterface;
import android.net.Uri;
import android.os.Build;
import android.provider.MediaStore;
import android.widget.ImageView;
import java.io.*;
import java.util.function.BooleanSupplier;
import java.util.function.Consumer;

/** One explicitly chosen picture per slot. Never scan the user's photo library. */
final class PhotoWidget extends ImageView {
    static final int ID = -2; // Positive slot IDs belong exclusively to AppWidgetHost.
    static final String EXTRA = "org.glassyass.launcher.PHOTO_SLOT";
    private static native void size(int width, int height, int[] dimensions);

    private static native float[] orientation(int exif);
    private static final int DISPLAY = 1, PLACEHOLDER = 2, COMMIT = 3, LOAD_ERROR = 4;
    private static native int completion(boolean restore, boolean live, boolean current, boolean decoded);

    static void pick(Home h, int code) {
        h.close();
        if (Build.VERSION.SDK_INT >= 33) {
            try {
                h.owner().startActivityForResult(new Intent(MediaStore.ACTION_PICK_IMAGES)
                    .setType("image/*"), code);
                return;
            } catch (ActivityNotFoundException | SecurityException ignored) {}
        }
        try {
            h.owner().startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType("image/*"), code);
        } catch (ActivityNotFoundException | SecurityException e) {
            h.slots.message("No photo picker is available");
        }
    }

    private static File file(Context context, int slot) {
        return new File(context.getNoBackupFilesDir(), "widget-photo-" + slot);
    }
    static void remove(Context context, int slot) {
        file(context, slot).delete();
    }
    static Bitmap read(Context context, int slot) {
        try {
            return BitmapFactory.decodeFile(file(context, slot).getPath());
        } catch (RuntimeException | OutOfMemoryError e) {
            return null;
        }
    }

    void fit(boolean entire) {
        setScaleType(entire ? ScaleType.FIT_CENTER : ScaleType.CENTER_CROP);
    }

    PhotoWidget(Home h, int slot, Bitmap bitmap, Runnable choose) {
        super(h);
        setBackgroundColor(0xff202027);
        fit(false);
        setContentDescription("Open photo in Gallery");
        setOnClickListener(v -> {
            Runnable open = () -> {
                if (isShown()) h.safe(new Intent(h, Gallery.class).putExtra(EXTRA, slot));
            };
            if (h.guard.locked.contains(h.getPackageName())) h.guard.authenticate(open);
            else open.run();
        });
        if (bitmap != null) {
            setImageBitmap(bitmap);
            return;
        }
        h.icons.execute(() -> {
            Bitmap restored = read(h, slot);
            boolean posted = h.ui.post(() -> {
                switch (completion(true, h.ptr != 0, getParent() != null, restored != null)) {
                case DISPLAY:
                    setImageBitmap(restored);
                    break;
                case PLACEHOLDER:
                    setContentDescription("Photo unavailable. Choose another photo");
                    setScaleType(ScaleType.CENTER_INSIDE);
                    setImageResource(android.R.drawable.ic_menu_gallery);
                    setOnClickListener(v -> choose.run());
                    break;
                default:
                    if (restored != null) restored.recycle();
                }
            });
            if (!posted && restored != null) restored.recycle();
        });
    }

    // Stage a bounded, metadata-free copy. A failed or superseded request
    // must leave both the previous picture and any bound provider untouched.
    static void prepare(Home h, int slot, Uri uri, BooleanSupplier current, Consumer<Bitmap> ready) {
        h.icons.execute(() -> {
            File temp = null;
            Bitmap decoded = null;
            try {
                decoded = decode(h.getContentResolver(), uri);
                if (decoded == null) throw new IOException();
                temp = File.createTempFile("widget-photo-", ".tmp", h.getCacheDir());
                try (OutputStream out = new FileOutputStream(temp)) {
                    if (!decoded.compress(Bitmap.CompressFormat.PNG, 100, out)) throw new IOException();
                }
                File staged = temp;
                Bitmap image = decoded;
                if (h.ui.post(() -> {
                    if (completion(false, h.ptr != 0, current.getAsBoolean(), true) == COMMIT) {
                        if (staged.renameTo(file(h, slot))) {
                            ready.accept(image);
                            return;
                        }
                        h.slots.message("Could not save this photo");
                    }
                    image.recycle();
                    staged.delete();
                })) return;
            } catch (IOException | RuntimeException | OutOfMemoryError e) {
                h.ui.post(() -> {
                    if (completion(false, h.ptr != 0, current.getAsBoolean(), false) == LOAD_ERROR)
                        h.slots.message("Could not load this photo");
                });
            }
            // No UI callback owns this copy if staging or posting failed.
            if (decoded != null) decoded.recycle();
            if (temp != null) temp.delete();
        });
    }

    static Bitmap decode(ContentResolver resolver, Uri uri) throws IOException {
        int[] dims = new int[3];
        if (Build.VERSION.SDK_INT >= 28) {
            return ImageDecoder.decodeBitmap(ImageDecoder.createSource(resolver, uri), (d, info, src) -> {
                size(info.getSize().getWidth(), info.getSize().getHeight(), dims);
                d.setTargetSize(dims[0], dims[1]);
                d.setAllocator(ImageDecoder.ALLOCATOR_SOFTWARE);
                d.setTargetColorSpace(ColorSpace.get(ColorSpace.Named.SRGB));
            });
        }
        BitmapFactory.Options opts = new BitmapFactory.Options();
        opts.inJustDecodeBounds = true;
        try (InputStream in = resolver.openInputStream(uri)) {
            BitmapFactory.decodeStream(in, null, opts);
        }
        size(opts.outWidth, opts.outHeight, dims);
        if (dims[2] == 0) return null;
        opts.inJustDecodeBounds = false;
        opts.inSampleSize = dims[2];
        Bitmap image;
        try (InputStream in = resolver.openInputStream(uri)) {
            image = BitmapFactory.decodeStream(in, null, opts);
        }
        if (image == null) return null;
        // API 26/27 BitmapFactory does not apply the camera orientation.
        int exif;
        try (InputStream in = resolver.openInputStream(uri)) {
            exif = new ExifInterface(in).getAttributeInt(ExifInterface.TAG_ORIENTATION, 1);
        } catch (IOException | RuntimeException ignored) {
            return image;
        }
        float[] values = orientation(exif);
        if (values == null) return image;
        Matrix m = new Matrix();
        m.setValues(values);
        Bitmap oriented = null;
        try {
            oriented = Bitmap.createBitmap(image, 0, 0, image.getWidth(), image.getHeight(), m, true);
            return oriented;
        } finally {
            // This source was never given to a View. Release it before PNG compression.
            if (image != oriented) image.recycle();
        }
    }
}
