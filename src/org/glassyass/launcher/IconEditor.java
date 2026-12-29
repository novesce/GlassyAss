// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Activity;
import android.content.*;
import android.graphics.*;
import android.net.Uri;
import android.os.*;
import android.provider.MediaStore;
import android.util.Size;
import android.view.*;
import android.widget.*;
import android.webkit.*;
import java.io.*;
import java.util.concurrent.*;

// The picker owns its own result across both the Home and Settings tasks.
// Keep the URI grant local to this activity. Only the cropped pixels survive.
public final class IconEditor extends Activity {
    static { System.loadLibrary("glassyass"); }
    static final int REQUEST = 918;
    private static final int SIDE = 384;
    private static native void frame(float[] rect, int width, int height, boolean fit,
        int zoom, float dx, float dy);

    static void open(Home h, Home.Item item, boolean files) {
        h.owner().startActivityForResult(new Intent(h, IconEditor.class)
            .putExtra("component", item.key).putExtra("name", item.name)
            .putExtra("files", files).putExtra("night", SettingsHub.isDark(h)), REQUEST);
    }

    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private final float[] rect = new float[4];
    private final RectF dest = new RectF();
    private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG | Paint.ANTI_ALIAS_FLAG);
    private Language language;
    private Bitmap source;
    private Uri uri;
    private Preview preview;
    private int zoom;
    private float dx, dy;
    private boolean fit, saving;

    @Override protected void onCreate(Bundle state) {
        if (!getIntent().getBooleanExtra("night", true))
            setTheme(android.R.style.Theme_Material_Light_Dialog_NoActionBar);
        super.onCreate(state);
        language = new Language(this);
        if (getIntent().getStringExtra("component") == null) { finish(); return; }
        setFinishOnTouchOutside(false);
        setContentView(new ProgressBar(this));
        if (state != null) {
            uri = state.getParcelable("source");
            zoom = state.getInt("zoom");
            fit = state.getBoolean("fit");
            dx = state.getFloat("x");
            dy = state.getFloat("y");
            if (uri != null) load();
            return;
        }
        boolean files = getIntent().getBooleanExtra("files", false);
        if (!files && Build.VERSION.SDK_INT >= 33) {
            try {
                startActivityForResult(new Intent(MediaStore.ACTION_PICK_IMAGES).setType("image/*"), REQUEST);
                return;
            } catch (ActivityNotFoundException | SecurityException ignored) {}
        }
        // Some document providers classify icons and unusual formats as generic binary data.
        Intent picker = new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
            .setType(files ? "*/*" : "image/*");
        try {
            startActivityForResult(picker, REQUEST);
        } catch (ActivityNotFoundException | SecurityException unavailable) {
            try { startActivityForResult(picker.setAction(Intent.ACTION_GET_CONTENT), REQUEST); }
            catch (ActivityNotFoundException | SecurityException missing) { fail("No image picker is available"); }
        }
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        state.putParcelable("source", uri);
        state.putInt("zoom", zoom);
        state.putBoolean("fit", fit);
        state.putFloat("x", dx);
        state.putFloat("y", dy);
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != REQUEST) return;
        if (result != RESULT_OK || data == null || data.getData() == null) { finish(); return; }
        uri = data.getData();
        if (!ContentResolver.SCHEME_CONTENT.equals(uri.getScheme())) { fail("Choose a file from Files or Photos"); return; }
        load();
    }

    private void load() {
        worker.execute(() -> {
            ContentResolver resolver = getContentResolver();
            Bitmap image = null;
            try {
                image = PhotoWidget.decode(resolver, uri);
            } catch (IOException | RuntimeException | OutOfMemoryError ignored) {}
            if (image == null && Build.VERSION.SDK_INT >= 29) {
                // A provider can supply a raster preview for formats the device cannot decode.
                try {
                    String type = resolver.getType(uri);
                    if (type != null && type.startsWith("image/") && !type.equals("image/svg+xml"))
                        image = resolver.loadThumbnail(uri, new Size(768, 768), null);
                } catch (IOException | RuntimeException | OutOfMemoryError ignored) {}
            }
            if (image != null) {
                Bitmap result = image;
                runOnUiThread(() -> loaded(result));
                return;
            }
            try {
                String svg = vectorData(resolver, uri);
                runOnUiThread(() -> loadVector(svg));
            } catch (Exception | OutOfMemoryError unsupported) { runOnUiThread(() -> loaded(null)); }
        });
    }

    // Some providers return application/octet-stream. Sniff only the root
    // element after a bounded read, including after gzip expansion.
    private static String vectorData(ContentResolver resolver, Uri uri) throws Exception {
        try (BufferedInputStream raw = new BufferedInputStream(resolver.openInputStream(uri))) {
            raw.mark(2);
            boolean gzip = raw.read() == 31 && raw.read() == 139;
            raw.reset();
            try (InputStream in = gzip ? new java.util.zip.GZIPInputStream(raw) : raw) {
                ByteArrayOutputStream out = new ByteArrayOutputStream();
                byte[] buffer = new byte[8192];
                for (int n; (n = in.read(buffer)) > 0;) {
                    if (out.size() + n > 1024 * 1024) return null;
                    out.write(buffer, 0, n);
                }
                byte[] bytes = out.toByteArray();
                org.xmlpull.v1.XmlPullParser parser = android.util.Xml.newPullParser();
                parser.setInput(new ByteArrayInputStream(bytes), null);
                if (parser.nextTag() != org.xmlpull.v1.XmlPullParser.START_TAG ||
                    !"svg".equals(parser.getName())) return null;
                return android.util.Base64.encodeToString(bytes, android.util.Base64.NO_WRAP);
            }
        }
    }

    // Use the optional system SVG decoder only for vector imports. The
    // document is an isolated image, never an interactive page. No network,
    // scripts, file reads, navigation or JavaScript bridge are permitted.
    private WebView vector;
    private void loadVector(String data) {
        if (isFinishing() || isDestroyed()) return;
        if (data == null) { loaded(null); return; }
        try {
            WebView view = vector = new WebView(this);
            WebSettings opts = view.getSettings();
            opts.setJavaScriptEnabled(false);
            opts.setAllowFileAccess(false);
            opts.setAllowContentAccess(false);
            opts.setBlockNetworkLoads(true);
            view.setBackgroundColor(Color.TRANSPARENT);
            view.setLayerType(View.LAYER_TYPE_SOFTWARE, null);
            view.setWebViewClient(new WebViewClient() {
                @Override public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest r) { return true; }
                @Override public boolean onRenderProcessGone(WebView v, RenderProcessGoneDetail detail) {
                    if (v == vector) finishVector(null);
                    return true;
                }
                @Override public void onPageFinished(WebView v, String url) {
                    if (v != vector) return;
                    v.postVisualStateCallback(1, new WebView.VisualStateCallback() {
                        @Override public void onComplete(long id) {
                            if (v != vector || isFinishing() || isDestroyed()) return;
                            Bitmap tile = null;
                            try {
                                tile = Bitmap.createBitmap(768, 768, Bitmap.Config.ARGB_8888);
                                v.draw(new Canvas(tile));
                                if (!hasPixels(tile)) tile = null;
                            } catch (RuntimeException | OutOfMemoryError ignored) { tile = null; }
                            finishVector(tile);
                        }
                    });
                }
            });
            FrameLayout frame = new FrameLayout(this);
            frame.addView(view, 768, 768);
            ProgressBar busy = new ProgressBar(this);
            busy.setBackgroundColor(getIntent().getBooleanExtra("night",true) ? 0xff444444 : 0xfff2f1f6);
            frame.addView(busy, -1, -1);
            setContentView(frame, new ViewGroup.LayoutParams(dp(72), dp(72)));
            view.postDelayed(() -> { if (view == vector) finishVector(null); }, 8000);
            String page = "<meta name=viewport content='width=device-width,initial-scale=1'>"
                + "<meta http-equiv=Content-Security-Policy content=\"default-src 'none'; img-src data:; style-src 'unsafe-inline'\">"
                + "<style>html,body,img{margin:0;width:100%;height:100%;object-fit:contain;overflow:hidden}</style>"
                + "<img src='data:image/svg+xml;base64," + data + "'>";
            view.loadData(android.util.Base64.encodeToString(page.getBytes(java.nio.charset.StandardCharsets.UTF_8),
                android.util.Base64.NO_WRAP), "text/html", "base64");
        } catch (RuntimeException | OutOfMemoryError unavailable) { finishVector(null); }
    }
    private static native boolean hasPixels(Bitmap tile);
    private void disposeVector() {
        WebView v = vector;
        if (v == null) return;
        vector = null;
        if (v.getParent() instanceof ViewGroup) ((ViewGroup)v.getParent()).removeView(v);
        v.destroy();
    }
    private void finishVector(Bitmap tile) {
        disposeVector();
        loaded(tile);
    }

    private void loaded(Bitmap image) {
        if (isDestroyed() || isFinishing()) {
            if (image != null) image.recycle();
            return;
        }
        if (image == null) { fail("Couldn’t open this image. Try a PNG or JPEG."); return; }
        source = image;
        LinearLayout body = new LinearLayout(this);
        body.setLayoutDirection(language.direction);
        body.setOrientation(LinearLayout.VERTICAL);
        body.setGravity(Gravity.CENTER_HORIZONTAL);
        int gap = dp(16);
        body.setPadding(gap, gap, gap, gap);
        TextView title = text(getIntent().getStringExtra("name"), 20);
        title.setTypeface(LauncherFonts.face(this,true));
        body.addView(title, -1, -2);
        preview = new Preview();
        int edge = Math.min(dp(208), getResources().getDisplayMetrics().heightPixels / 3);
        body.addView(preview, edge, edge);
        body.addView(text(language.text("Drag to position · Slide to zoom"), 14), -1, -2);
        SeekBar slider = new SeekBar(this);
        slider.setMax(300);
        slider.setProgress(zoom);
        slider.setContentDescription("Icon zoom");
        slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar v, int value, boolean user) { zoom = value; update(); }
            public void onStartTrackingTouch(SeekBar v) {}
            public void onStopTrackingTouch(SeekBar v) {}
        });
        body.addView(slider, -1, dp(46));
        LinearLayout actions = new LinearLayout(this);
        button(actions, "Cancel", v -> finish());
        button(actions, fit ? "Fill" : "Fit", v -> {
            fit = !fit;
            ((Button)v).setText(language.text(fit ? "Fill" : "Fit"));
            dx = dy = 0;
            slider.setProgress(0);
            update();
        });
        button(actions, "Save", v -> save());
        body.addView(actions, -1, -2);
        ScrollView scroller = new SpringScroll(this);
        scroller.addView(body, -1, -2);
        setContentView(scroller);
        getWindow().setLayout(Math.min(dp(372), getResources().getDisplayMetrics().widthPixels),
            ViewGroup.LayoutParams.WRAP_CONTENT);
        update();
    }

    private int dp(int n) { return Math.round(n * getResources().getDisplayMetrics().density); }
    private TextView text(String value, int size) {
        TextView view = new TextView(this);
        view.setText(value);
        view.setTypeface(LauncherFonts.face(this,false));
        view.setTextSize(size);
        view.setGravity(Gravity.CENTER);
        view.setPadding(0, dp(6), 0, dp(6));
        return view;
    }
    private void button(LinearLayout parent, String label, View.OnClickListener click) {
        Button b = new Button(this);
        b.setText(language.text(label));
        b.setAllCaps(false);
        b.setOnClickListener(click);
        parent.addView(b, new LinearLayout.LayoutParams(0, -2, 1));
    }
    private void update() {
        frame(rect, source.getWidth(), source.getHeight(), fit, zoom, dx, dy);
        dx = (rect[0] + rect[2] - 1) * .5f;
        dy = (rect[1] + rect[3] - 1) * .5f;
        preview.invalidate();
    }
    private void drawImage(Canvas canvas, int edge) {
        dest.set(rect[0] * edge, rect[1] * edge, rect[2] * edge, rect[3] * edge);
        canvas.drawBitmap(source, null, dest, paint);
    }

    private final class Preview extends View {
        private final Path path = new Path();
        private float x, y;
        Preview() {
            super(IconEditor.this);
            setContentDescription("Icon preview");
        }
        @Override protected void onSizeChanged(int w, int h, int oldW, int oldH) {
            Artwork.outline(path, w);
        }
        @Override protected void onDraw(Canvas canvas) {
            canvas.clipPath(path);
            canvas.drawColor(0x30888888);
            drawImage(canvas, getWidth());
        }
        @Override public boolean onTouchEvent(MotionEvent event) {
            if (event.getActionMasked() == MotionEvent.ACTION_DOWN)
                getParent().requestDisallowInterceptTouchEvent(true);
            if (event.getActionMasked() == MotionEvent.ACTION_MOVE && getWidth() > 0) {
                dx += (event.getX() - x) / getWidth();
                dy += (event.getY() - y) / getWidth();
                update();
            }
            x = event.getX();
            y = event.getY();
            return true;
        }
    }

    private void save() {
        if (saving) return;
        saving = true;
        // Snapshot the visible crop before dispatching PNG compression.
        Bitmap tile;
        try {
            tile = Bitmap.createBitmap(SIDE, SIDE, Bitmap.Config.ARGB_8888);
            drawImage(new Canvas(tile), SIDE);
        } catch (RuntimeException | OutOfMemoryError error) { fail("Couldn’t prepare this image"); return; }
        setContentView(new ProgressBar(this));
        worker.execute(() -> {
            File file = null;
            try {
                file = File.createTempFile("icon-", ".png", getFilesDir());
                try (FileOutputStream stream = new FileOutputStream(file)) {
                    if (!tile.compress(Bitmap.CompressFormat.PNG, 100, stream)) throw new IOException();
                }
                File ready = file;
                runOnUiThread(() -> {
                    if (isFinishing() || isDestroyed()) { ready.delete(); return; }
                    String key = getIntent().getStringExtra("component");
                    Artwork.select(this, key, ready.getName());
                    setResult(RESULT_OK, new Intent().putExtra("component", key));
                    finish();
                });
            } catch (IOException | RuntimeException | OutOfMemoryError error) {
                if (file != null) file.delete();
                runOnUiThread(() -> fail("Couldn’t save this icon"));
            } finally { tile.recycle(); }
        });
    }
    private void fail(String reason) {
        if (!isFinishing() && !isDestroyed()) {
            Toast.makeText(this, reason, Toast.LENGTH_LONG).show();
            finish();
        }
    }
    @Override protected void onDestroy() {
        disposeVector();
        worker.shutdown();
        super.onDestroy();
    }
}
