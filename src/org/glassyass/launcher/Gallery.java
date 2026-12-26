// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Activity;
import android.app.Dialog;
import android.content.*;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.database.Cursor;
import android.graphics.*;
import android.graphics.drawable.*;
import android.net.Uri;
import android.os.*;
import android.provider.MediaStore;
import android.provider.MediaStore.Images.Media;
import android.provider.Settings;
import android.text.format.DateUtils;
import android.util.LruCache;
import android.util.Size;
import android.view.*;
import android.widget.*;
import java.io.IOException;
import java.io.InputStream;
import java.util.function.Consumer;
import static android.Manifest.permission.*;
import static android.os.Build.VERSION.SDK_INT;
import static android.view.View.*;

public final class Gallery extends Activity {
    private static final int BLUE = 0xff006be6, GLASS = 0x9828282c;
    private static final int READ = 1;
    private static final String PHOTOS = SDK_INT >= 33 ? READ_MEDIA_IMAGES : READ_EXTERNAL_STORAGE;
    private final HandlerThread thread = new HandlerThread("Gallery", android.os.Process.THREAD_PRIORITY_BACKGROUND);
    private final Handler main = new Handler(Looper.getMainLooper());
    private Handler worker;
    private CancellationSignal session;
    private final LruCache<Long, Bitmap> thumbs = new LruCache<Long, Bitmap>(
            (int) Math.min(16 << 20, Runtime.getRuntime().maxMemory() / 10)) {
        @Override protected int sizeOf(Long id, Bitmap b) { return b.getAllocationByteCount(); }
    };
    private FrameLayout body;
    private GridView grid;
    private TextView title, subtitle, access;
    private Button libraryTab, albumsTab;
    private LinearLayout tabs;
    private static final int LIBRARY=0, COLLECTIONS=1, ALBUM=2, RESULTS=3;
    private int mode, zoom, album;
    private int[] buckets, groups;
    private String query="";
    private volatile int searchId;
    private boolean selectedOnly;
    private Photo[] library;
    private Viewer viewer;
    private Photo[] photos;
    private int first, tile, ink, muted, panel;
    private long reopen = -1;
    private boolean resumed;

    private int dp(int n) {
        return Math.round(n * getResources().getDisplayMetrics().density);
    }

    private TextView label(String text, int size, int color, boolean bold) {
        TextView v = new TextView(this);
        v.setTypeface(getResources().getFont(bold ? R.font.freesans_bold : R.font.freesans));
        v.setTextSize(size);
        v.setTextColor(color);
        v.setGravity(Gravity.CENTER);
        v.setText(text);
        return v;
    }

    private Button button(String text, int fill, Runnable action) {
        Button b = new Button(this);
        b.setTypeface(getResources().getFont(R.font.freesans_bold));
        b.setAllCaps(false);
        b.setStateListAnimator(null);
        b.setIncludeFontPadding(false);
        b.setLetterSpacing(0);
        b.setTextSize(16);
        b.setMinWidth(dp(48));
        b.setMinHeight(dp(48));
        int pad = dp(fill == BLUE ? 28 : 14);
        b.setPadding(pad, dp(6), pad, dp(6));
        b.setText(text);
        b.setTextColor(fill == panel ? ink : Color.WHITE);
        b.setBackground(new RippleDrawable(ColorStateList.valueOf(0x407f8490), rounded(fill, 32), null));
        b.setOnClickListener(v -> action.run());
        return b;
    }

    private GradientDrawable rounded(int color, int radius) {
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(color);
        shape.setCornerRadius(dp(radius));
        if (color == GLASS) shape.setStroke(1, 0x55ffffff);
        return shape;
    }

    private Button arrow(boolean next, int fill, String description, Runnable action) {
        Button b = button(next ? "›" : "‹", fill, action);
        b.setTextSize(30);
        b.setContentDescription(description);
        return b;
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        MiniTask.describe(this);
        Mini.handleBack(this);
        if (state != null) {
            first = state.getInt("first");
            mode=state.getInt("page");
            zoom=state.getInt("zoom");
            album=state.getInt("album");
            query=state.getString("query","");
            reopen = state.getLong("photo", -1);
        }
        thread.start();
        worker = new Handler(thread.getLooper());
        tile = Math.min(384, dp(128));
        ink = Color.WHITE;
        muted = 0xffaeaeb2;
        panel = 0xff1c1c1e;
        getWindow().setBackgroundDrawable(new ColorDrawable(Color.BLACK));
        FrameLayout page = new FrameLayout(this);
        body = new FrameLayout(this);
        page.addView(body, -1, -1);

        LinearLayout bar = new LinearLayout(this);
        bar.setPadding(dp(14), dp(6), dp(14), dp(16));
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[] {0xcb000000, 0x91000000, 0x00000000}));
        LinearLayout titles = Mini.column(this);
        title = label("Library", 34, ink, true);
        title.setGravity(Gravity.START);
        title.setMaxLines(1);
        title.setEllipsize(android.text.TextUtils.TruncateAt.END);
        title.setAutoSizeTextTypeUniformWithConfiguration(18, 34, 1, android.util.TypedValue.COMPLEX_UNIT_SP);
        titles.addView(title, -1, -2);
        subtitle = label("", 14, 0xffeeeeef, false);
        subtitle.setGravity(Gravity.START);
        subtitle.setSingleLine(true);
        titles.addView(subtitle, -1, -2);
        bar.addView(titles, new LinearLayout.LayoutParams(0, -2, 1));
        access = button("•••", GLASS, this::options);
        access.setContentDescription("Library options");
        access.setPadding(0,0,0,0);
        bar.addView(access,dp(46),dp(46));
        bar.addView(new Space(this),dp(8),1);
        bar.addView(arrow(false, GLASS, "Back", this::onBackPressed),dp(46),dp(46));
        page.addView(bar,-1,-2);

        tabs = new LinearLayout(this);
        tabs.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout pair = new LinearLayout(this);
        pair.setBackground(rounded(0xd627272a,32));
        pair.setPadding(dp(4),dp(4),dp(4),dp(4));
        libraryTab = button("Library", 0, () -> browse(LIBRARY));
        albumsTab = button("Collections", 0, () -> browse(COLLECTIONS));
        for (Button b : new Button[]{libraryTab,albumsTab}) {
            b.setPadding(dp(11),0,dp(11),0);
            b.setMaxLines(1);
            b.setAutoSizeTextTypeUniformWithConfiguration(10,15,1,android.util.TypedValue.COMPLEX_UNIT_SP);
            pair.addView(b,new LinearLayout.LayoutParams(-2,dp(44),1));
        }
        tabs.addView(pair,new LinearLayout.LayoutParams(-2,-2,1));
        tabs.addView(new Space(this),dp(12),1);
        ImageButton search = new ImageButton(this);
        search.setContentDescription("Search photos");
        search.setImageResource(R.drawable.search);
        search.setBackground(rounded(GLASS,30));
        search.setOnClickListener(v -> search());
        tabs.addView(search,dp(52),dp(52));
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2,-2,Gravity.BOTTOM|Gravity.CENTER_HORIZONTAL);
        lp.bottomMargin = dp(12);
        page.addView(tabs,lp);
        grid = new GridView(this);
        grid.setStretchMode(GridView.STRETCH_COLUMN_WIDTH);
        grid.setHorizontalSpacing(dp(1));
        grid.setVerticalSpacing(dp(1));
        grid.setClipToPadding(false);
        grid.setRecyclerListener(v -> ((Cell) v).clear());
        grid.setOnItemClickListener((parent, v, position, id) -> open(position));
        grid.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) -> {
            if (r-l != or-ol && r>l) columns(r-l);
        });
        setContentView(page);
        Mini.insets(getWindow(),page,false);
    }

    private void columns(int width) {
        grid.setNumColumns(Mini.columns(width,getResources().getDisplayMetrics().density,zoom));
    }

    private void options() {
        PopupMenu menu = new PopupMenu(this, access);
        if (grid.getParent()!=null) {
            for (int step : new int[]{1,-1})
                menu.getMenu().add(step>0 ? "Zoom In" : "Zoom Out")
                    .setEnabled(Math.abs(zoom+step)<=1).setOnMenuItemClickListener(it -> {
                        int start = grid.getFirstVisiblePosition();
                        zoom += step;
                        columns(grid.getWidth());
                        grid.setSelection(start);
                        return true;
                    });
        }
        menu.getMenu().add("Refresh").setOnMenuItemClickListener(it -> {refresh(); return true;});
        menu.getMenu().add("Manage Photo Access").setOnMenuItemClickListener(it -> {manageAccess(); return true;});
        menu.show();
    }

    private void search() {
        EditText field = new EditText(this);
        field.setSingleLine(true);
        field.setHint("Filename or album");
        field.setText(query);
        field.selectAll();
        android.app.AlertDialog dialog = new android.app.AlertDialog.Builder(this,
            android.app.AlertDialog.THEME_DEVICE_DEFAULT_DARK)
            .setTitle("Search Photos").setView(field)
            .setPositiveButton("Search",(d,which) -> {
                query = field.getText().toString().trim();
                if (library!=null) browse(query.isEmpty()?LIBRARY:RESULTS);
            }).setNegativeButton("Cancel",null).create();
        field.setImeOptions(android.view.inputmethod.EditorInfo.IME_ACTION_SEARCH);
        field.setOnEditorActionListener((v,id,event)->{
            dialog.getButton(DialogInterface.BUTTON_POSITIVE).performClick();
            return true;
        });
        dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_VISIBLE);
        dialog.show();
        field.requestFocus();
    }

    @Override public void onBackPressed() {
        if (mode == LIBRARY || library == null) finish();
        else browse(mode==ALBUM ? COLLECTIONS : LIBRARY);
    }

    private void message(String title, String detail, String action, Runnable click) {
        body.removeAllViews();
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.CENTER);
        // Leave the first and last lines reachable under the floating bars.
        box.setPadding(dp(24), dp(84), dp(24), tabs.getVisibility()==VISIBLE ? dp(82) : dp(44));
        box.addView(label(title, 26, ink, true));
        TextView note = label(detail, 17, muted, false);
        note.setMaxWidth(dp(340));
        note.setLineSpacing(dp(3), 1);
        note.setPadding(0, dp(10), 0, dp(24));
        box.addView(note, -2, -2);
        box.addView(button(action, BLUE, click), -2, -2);
        scroll.addView(box);
        body.addView(scroll);
    }

    private void settings() {
        try {
            startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                Uri.fromParts("package", getPackageName(), null)));
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "Open GlassyAss permissions in Settings", Toast.LENGTH_LONG).show();
        }
    }

    private boolean granted(String permission) {
        return checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED;
    }

    private void manageAccess() {
        if (SDK_INT < 34 || granted(PHOTOS) || !granted(READ_MEDIA_VISUAL_USER_SELECTED)) {
            settings();
            return;
        }
        PopupMenu menu = new PopupMenu(this, access);
        menu.getMenu().add("Change selected photos").setOnMenuItemClickListener(item -> {
            requestAccess();
            return true;
        });
        menu.getMenu().add("App settings").setOnMenuItemClickListener(item -> {
            settings();
            return true;
        });
        menu.show();
    }

    private void requestAccess() {
        requestPermissions(SDK_INT >= 34
            ? new String[] {READ_MEDIA_IMAGES, READ_MEDIA_VISUAL_USER_SELECTED}
            : new String[] {PHOTOS}, READ);
    }

    @Override public void onRequestPermissionsResult(int code, String[] names, int[] results) {
        super.onRequestPermissionsResult(code, names, results);
        if (code == READ && resumed) refresh();
    }

    @Override protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        // Gallery is singleTask. The next resume must use the newly tapped
        // widget (or the regular library when launched from its icon).
        setIntent(intent);
    }

    @Override protected void onResume() {
        super.onResume();
        resumed = true;
        refresh();
    }

    @Override protected void onPause() {
        resumed = false;
        super.onPause();
    }

    private void remember() {
        View child = body.getChildAt(0);
        if (child instanceof AbsListView && ((AbsListView) child).getChildCount() > 0)
            first = ((AbsListView) child).getFirstVisiblePosition();
        if (viewer != null) reopen = viewer.dialog.isShowing() && viewer.index >= 0 ? photos[viewer.index].id : -1;
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        remember();
        state.putInt("first", first);
        state.putInt("page", mode);
        state.putInt("zoom", zoom);
        state.putInt("album", album);
        state.putString("query", query);
        state.putLong("photo", reopen);
        super.onSaveInstanceState(state);
    }

    private void clear() {
        remember();
        if (viewer != null) viewer.dialog.dismiss();
        viewer = null;
        if (session != null) session.cancel();
        worker.removeCallbacksAndMessages(null);
        main.removeCallbacksAndMessages(null);
        grid.setAdapter(null);
        ++searchId;
        library = photos = null;
        buckets = groups = null;
        tabs.setVisibility(GONE);
        title.setText("Library");
        thumbs.evictAll();
        body.removeAllViews();
    }

    @Override protected void onStop() {
        clear();
        super.onStop();
    }

    @Override protected void onDestroy() {
        thread.quit();
        super.onDestroy();
    }

    private void refresh() {
        clear();
        // A Home picture is independent of library access. Do not request
        // media permissions or query other pictures when opening the widget.
        int widget = getIntent().getIntExtra(PhotoWidget.EXTRA, -1);
        if (widget == 0 || widget == 1) {
            if (getSharedPreferences("home", MODE_PRIVATE).getInt("slot" + widget, -1) != PhotoWidget.ID) {
                finish();
                return;
            }
            reopen = -1;
            session = new CancellationSignal();
            photos = new Photo[]{new Photo(widget)};
            open(0);
            return;
        }
        boolean optedIn = getPreferences(MODE_PRIVATE).getBoolean("optIn", false);
        boolean full = granted(PHOTOS);
        boolean partial = !full && SDK_INT >= 34 && granted(READ_MEDIA_VISUAL_USER_SELECTED);
        access.setVisibility(optedIn && (full || partial) ? VISIBLE : GONE);
        subtitle.setText("On this device");
        if (!optedIn) {
            message("Your photos stay here",
                "View photos on this device without uploading them or changing the originals.",
                full || partial ? "View photos" : "Allow photo access", () -> {
                    // Remember the user's opt-in, never the Android grant or a photo list.
                    getPreferences(MODE_PRIVATE).edit().putBoolean("optIn", true).apply();
                    if (full || partial) refresh();
                    else requestAccess();
                });
            return;
        }
        if (!full && !partial) {
            reopen = -1;
            boolean retry = shouldShowRequestPermissionRationale(PHOTOS);
            message("Photo access is off",
                retry ? "Allow GlassyAss to read photos so you can browse them here."
                      : "Open Permissions in the GlassyAss app settings to allow photo access.",
                retry ? "Allow photo access" : "Open settings", retry ? this::requestAccess : this::settings);
            return;
        }
        ProgressBar spinner = new ProgressBar(this);
        spinner.setIndeterminateTintList(ColorStateList.valueOf(muted));
        body.addView(spinner, new FrameLayout.LayoutParams(dp(36), dp(36), Gravity.CENTER));
        CancellationSignal signal = session = new CancellationSignal();
        worker.post(() -> {
            Photo[] found = query(signal);
            if (signal.isCanceled()) return;
            int[] ids=new int[found==null?0:found.length];
            for (int i=0;i<ids.length;i++) ids[i]=found[i].bucket;
            int[] grouped=Mini.albums(ids,false,0);
            main.post(() -> {
                if (!signal.isCanceled() && !isFinishing()) show(found, partial, ids, grouped);
            });
        });
    }

    private static final Uri IMAGES = SDK_INT >= 29
        ? Media.getContentUri(MediaStore.VOLUME_EXTERNAL) : Media.EXTERNAL_CONTENT_URI;

    private static final class Photo {
        final long id, date;
        final int rotation, bucket, widgetSlot;
        final String folder, name;
        Photo(int widget) {
            widgetSlot = widget;
            id = -1;
            date = rotation = bucket = 0;
            folder = name = "Photos";
        }
        Photo(Cursor c) {
            widgetSlot = -1;
            id = c.getLong(0);
            rotation = c.getInt(1);
            bucket=c.getInt(4);
            folder=c.isNull(5) ? "Photos" : c.getString(5);
            name=c.isNull(6) ? "" : c.getString(6);
            long taken = c.getLong(2);
            date = taken > 0 ? taken : c.getLong(3) * 1000L;
        }
    }

    private Photo[] query(CancellationSignal signal) {
        String[] columns = {Media._ID, Media.ORIENTATION, Media.DATE_TAKEN, Media.DATE_ADDED,
            Media.BUCKET_ID, Media.BUCKET_DISPLAY_NAME, Media.DISPLAY_NAME};
        try (Cursor c = getContentResolver().query(IMAGES, columns, null, null,
                Media.DATE_ADDED + " DESC, " + Media._ID + " DESC", signal)) {
            if (c == null) return null;
            Photo[] rows = new Photo[c.getCount()];
            for (int i = 0; i < rows.length; i++) {
                if (signal.isCanceled() || !c.moveToNext()) return null;
                rows[i] = new Photo(c);
            }
            return rows;
        } catch (RuntimeException e) {
            return null; // Volume removed, grant changed or provider unavailable.
        }
    }

    private void show(Photo[] found, boolean partial, int[] ids, int[] grouped) {
        body.removeAllViews();
        if (found == null || grouped==null || (found.length>0 && grouped.length==0)) {
            message("Can’t load photos", "Check photo access and try again.", "Try again", this::refresh);
            return;
        }
        photos = found;
        int count = found.length;
        subtitle.setText(count + (count == 1 ? " photo" : " photos") + (partial ? " · Selected only" : ""));
        if (count == 0) {
            reopen = -1;
            if (partial) message("No photos selected", "Choose which photos Gallery can show.",
                "Select photos", this::requestAccess);
            else message("No photos yet", "Photos you take or save on this device will appear here.",
                "Refresh", this::refresh);
            return;
        }
        library = found;
        buckets = ids;
        groups = grouped;
        selectedOnly = partial;
        tabs.setVisibility(VISIBLE);
        browse(mode);
    }

    private static String countText(int n) {
        return n + (n == 1 ? " photo" : " photos");
    }

    private void tab(Button button,boolean active) {
        button.setBackground(rounded(active ? 0xff434347 : Color.TRANSPARENT,26));
        button.setTextColor(active ? 0xff69b5ff : Color.WHITE);
        button.setSelected(active);
    }

    private void browse(int page) {
        if (library==null) return;
        int request=++searchId;
        if (page!=mode) first=0;
        grid.setAdapter(null);
        body.removeAllViews();
        mode = page;
        if (mode!=RESULTS) query="";
        boolean collections = mode==COLLECTIONS || mode==ALBUM;
        tab(libraryTab,!collections);
        tab(albumsTab,collections);
        if (mode==COLLECTIONS) {
            photos=null;
            title.setText("Collections");
            int count = groups.length/2;
            subtitle.setText(count+(count==1?" album":" albums"));
            ListView list=new ListView(this);
            list.setDivider(null);
            list.setPadding(dp(16),dp(84),dp(16),dp(82));
            list.setClipToPadding(false);
            list.setRecyclerListener(v->((AlbumRow)v).cover.clear());
            list.setAdapter(new BaseAdapter() {
                public int getCount(){return count;}
                public Photo getItem(int i){return library[groups[i]];}
                public long getItemId(int i){return getItem(i).id;}
                public View getView(int i,View old,ViewGroup parent) {
                    AlbumRow row=old==null?new AlbumRow():(AlbumRow)old;
                    row.cover.bind(getItem(i),i);
                    row.name.setText(getItem(i).folder);
                    row.size.setText(countText(groups[i+count]));
                    return row;
                }
            });
            list.setOnItemClickListener((p,v,i,id)->{
                album=library[groups[i]].bucket;
                browse(ALBUM);
            });
            body.addView(list);
            if (count>0) list.setSelection(Math.min(first,count-1));
            return;
        }
        if (mode==ALBUM) {
            int[] subset=Mini.albums(buckets,true,album);
            if (subset==null || subset.length==0) {browse(COLLECTIONS); return;}
            photos=new Photo[subset.length];
            for (int i=0;i<subset.length;i++) photos[i]=library[subset[i]];
            title.setText(photos[0].folder);
        } else if (mode==RESULTS) {
            title.setText("Search");
            photos=null;
            subtitle.setText("Searching…");
            Photo[] source=library;
            String needle=query.toLowerCase(java.util.Locale.ROOT);
            worker.post(() -> searchPhotos(request,source,needle));
            return;
        } else {
            title.setText("Library");
            photos=library;
        }
        showPhotos();
    }

    // Keep ROOT case folding (including expansions) on Android. Bound temporary
    // UTF-16 storage and check for a newer search between batches.
    private void searchPhotos(int request,Photo[] source,String needle) {
        final int batch=512;
        int[] ends=new int[batch*2];
        StringBuilder names=new StringBuilder();
        java.util.ArrayList<Photo> matches=new java.util.ArrayList<>();
        for (int start=0;start<source.length;start+=batch) {
            if (request!=searchId) return;
            int rows=Math.min(batch,source.length-start);
            names.setLength(0);
            for (int i=0;i<rows;i++) {
                Photo item=source[start+i];
                names.append(item.name.toLowerCase(java.util.Locale.ROOT));
                ends[2*i]=names.length();
                names.append(item.folder.toLowerCase(java.util.Locale.ROOT));
                ends[2*i+1]=names.length();
            }
            int count=Mini.photoMatches(names.toString(),ends,rows,needle);
            if (count<0) {
                main.post(() -> {
                    if (request==searchId) message("Can’t load photos","Try again.","Search",this::search);
                });
                return;
            }
            for (int i=0;i<count;i++) matches.add(source[start+ends[i]]);
        }
        Photo[] result=matches.toArray(new Photo[0]);
        main.post(() -> {
            if (request!=searchId || isFinishing()) return;
            photos=result;
            showPhotos();
        });
    }

    private void showPhotos() {
        final Photo[] found=photos;
        int count=photos.length;
        subtitle.setText(countText(count)+(selectedOnly?" · Selected only":""));
        if (count==0) {
            message("No Results","Try another filename or album.","Search",this::search);
            return;
        }
        columns(body.getWidth());
        grid.setPadding(0,dp(82),0,dp(82));
        grid.setAdapter(new BaseAdapter() {
            public int getCount() { return count; }
            public Photo getItem(int i) { return found[i]; }
            public long getItemId(int i) { return found[i].id; }
            public View getView(int i, View recycled, ViewGroup parent) {
                Cell cell = recycled == null ? new Cell() : (Cell) recycled;
                cell.bind(found[i], i);
                return cell;
            }
        });
        body.addView(grid);
        grid.setSelection(Math.min(first, count - 1));
        long id = reopen;
        reopen = -1;
        if (id != -1) {
            for (int i = 0; i < count; i++) {
                if (found[i].id == id) {
                    open(i);
                    break;
                }
            }
        }
    }

    private final class AlbumRow extends LinearLayout {
        final Cell cover=new Cell();
        final TextView name=label("",19,Color.WHITE,true);
        final TextView size=label("",15,muted,false);
        AlbumRow() {
            super(Gallery.this);
            setGravity(Gravity.CENTER_VERTICAL);
            setPadding(0,dp(7),0,dp(7));
            cover.setBackground(rounded(panel,15));
            cover.setClipToOutline(true);
            addView(cover,dp(82),dp(82));
            LinearLayout labels=Mini.column(Gallery.this);
            labels.setPadding(dp(16),0,dp(8),0);
            for (TextView v:new TextView[]{name,size}) {
                v.setGravity(Gravity.START);
                v.setMaxLines(1);
                v.setEllipsize(android.text.TextUtils.TruncateAt.END);
                labels.addView(v,-1,-2);
            }
            addView(labels,new LinearLayout.LayoutParams(0,-2,1));
            addView(label("›",26,muted,false));
        }
    }

    private final class Cell extends ImageView {
        Photo photo;
        Runnable pending;
        Cell() {
            super(Gallery.this);
            setScaleType(ScaleType.CENTER_CROP);
            setBackgroundColor(panel);
        }
        @Override protected void onMeasure(int width, int height) {
            int side = MeasureSpec.getSize(width);
            setMeasuredDimension(side, side);
        }
        void clear() {
            if (pending != null) worker.removeCallbacks(pending);
            pending = null;
            photo = null;
            setImageDrawable(null);
        }
        void bind(Photo item, int position) {
            if (photo == item) return;
            clear();
            photo = item;
            setContentDescription("Photo " + (position + 1));
            Bitmap cached = thumbs.get(item.id);
            if (cached != null) setImageBitmap(cached);
            else pending = load(item, true, b -> {
                if (photo != item) return;
                if (b == null) setImageResource(android.R.drawable.ic_menu_gallery);
                else {
                    thumbs.put(item.id, b);
                    setImageBitmap(b);
                }
            });
        }
    }

    // One queued job per cell. The current full-size preview jumps ahead of the grid.
    private Runnable load(Photo photo, boolean small, Consumer<Bitmap> ready) {
        CancellationSignal signal = session;
        Runnable job = () -> {
            Bitmap bitmap = decode(photo, small, signal);
            main.post(() -> {
                if (!signal.isCanceled()) ready.accept(bitmap);
            });
        };
        if (small) worker.post(job);
        else worker.postAtFrontOfQueue(job);
        return job;
    }

    private Bitmap decode(Photo photo, boolean small, CancellationSignal signal) {
        if (photo.widgetSlot >= 0) return PhotoWidget.read(this, photo.widgetSlot);
        Uri uri = ContentUris.withAppendedId(IMAGES, photo.id);
        ContentResolver resolver = getContentResolver();
        int edge = small ? tile : 2048;
        try {
            if (small && SDK_INT >= 29) {
                try {
                    return resolver.loadThumbnail(uri, new Size(edge, edge), signal);
                } catch (IOException unavailable) {
                    if (signal.isCanceled()) return null;
                    // A readable image may have no provider thumbnail. Sample it below.
                }
            }
            if (SDK_INT >= 28) {
                return ImageDecoder.decodeBitmap(ImageDecoder.createSource(resolver, uri), (d, info, src) -> {
                    Size s = info.getSize();
                    int[] target = Mini.photoDecode(s.getWidth(),s.getHeight(),edge,false);
                    if (target != null) d.setTargetSize(target[0],target[1]);
                });
            }
            BitmapFactory.Options opts = new BitmapFactory.Options();
            opts.inJustDecodeBounds = true;
            try (InputStream in = resolver.openInputStream(uri)) {
                BitmapFactory.decodeStream(in, null, opts);
            }
            if (opts.outWidth <= 0 || opts.outHeight <= 0 || signal.isCanceled()) return null;
            opts.inJustDecodeBounds = false;
            opts.inSampleSize = Mini.photoDecode(opts.outWidth,opts.outHeight,edge,true)[0];
            try (InputStream in = resolver.openInputStream(uri)) {
                Bitmap b = BitmapFactory.decodeStream(in, null, opts);
                if (b == null || photo.rotation == 0) return b;
                Matrix m = new Matrix();
                m.setRotate(photo.rotation);
                return Bitmap.createBitmap(b, 0, 0, b.getWidth(), b.getHeight(), m, true);
            }
        } catch (IOException | RuntimeException | OutOfMemoryError e) {
            return null;
        }
    }

    private void open(int position) {
        if (viewer != null || photos == null) return;
        viewer = new Viewer();
        viewer.dialog.show();
        viewer.dialog.getWindow().setLayout(-1,-1);
        viewer.go(position);
    }

    private final class Viewer extends View {
        final Dialog dialog = new Dialog(Gallery.this, android.R.style.Theme_Material_NoActionBar);
        final FrameLayout controls = new FrameLayout(Gallery.this);
        final TextView date = label("", 15, Color.WHITE, true);
        final TextView count = label("", 13, Color.WHITE, false);
        final TextView status = label("", 16, Color.LTGRAY, false);
        final Cell[] strip = new Cell[photos.length == 1 ? 0 :
            Math.min(getResources().getConfiguration().screenWidthDp < 320 ? 3 : 5, photos.length)];
        final Button previous, next, zoom;
        final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
        final RectF bounds = new RectF();
        final ScaleGestureDetector scale;
        final GestureDetector taps;
        Bitmap bitmap;
        Runnable pending;
        int index = -1, start;
        // Same event and state order as gallery.h. No allocations on MOVE or DRAW.
        static final int RESET=0, DOWN=1, CANCEL=2, UP=3, PAN=4, SCALE=5, TOGGLE=6, DRAW=7;
        final float[] viewport=new float[10];

        Viewer() {
            super(Gallery.this);
            FrameLayout frame = new FrameLayout(Gallery.this);
            frame.setBackgroundColor(Color.BLACK);
            frame.addView(this);
            frame.addView(status);
            frame.addView(controls);
            Mini.insets(dialog.getWindow(), controls, false);
            addControl(arrow(false, GLASS, photos[0].widgetSlot >= 0 ? "Back to Home" : "Back to Gallery",
                dialog::dismiss), Gravity.TOP | Gravity.START);
            zoom = button("2×", GLASS, () -> toggleZoom(getWidth() / 2f, getHeight() / 2f));
            addControl(zoom, Gravity.TOP | Gravity.END);
            LinearLayout heading = new LinearLayout(Gallery.this);
            heading.setOrientation(LinearLayout.VERTICAL);
            heading.setBackground(rounded(GLASS, 28));
            heading.setPadding(dp(18), dp(6), dp(18), dp(6));
            heading.setMinimumHeight(dp(48));
            heading.setGravity(Gravity.CENTER);
            date.setMaxLines(1);
            date.setEllipsize(android.text.TextUtils.TruncateAt.END);
            count.setAccessibilityLiveRegion(ACCESSIBILITY_LIVE_REGION_POLITE);
            heading.addView(date);
            heading.addView(count);
            addControl(heading, Gravity.TOP | Gravity.CENTER_HORIZONTAL);
            LinearLayout nav = new LinearLayout(Gallery.this);
            nav.setGravity(Gravity.CENTER);
            nav.setBackground(rounded(GLASS, 32));
            nav.setMinimumHeight(dp(54));
            previous = arrow(false, Color.TRANSPARENT, "Previous photo", () -> go(index - 1));
            next = arrow(true, Color.TRANSPARENT, "Next photo", () -> go(index + 1));
            nav.addView(previous,dp(48),dp(48));
            for (int i = 0; i < strip.length; i++) {
                final int slot = i;
                Cell cell = strip[i] = new Cell();
                cell.setBackground(rounded(0xff333336, 5));
                cell.setClipToOutline(true);
                cell.setOnClickListener(v -> go(start + slot));
                // Shrink thumbnails inside the inset-safe width before clipping either arrow.
                nav.addView(cell, new LinearLayout.LayoutParams(dp(36),dp(36),1));
            }
            nav.addView(next,dp(48),dp(48));
            if (photos.length > 1) addControl(nav, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
            dialog.setContentView(frame);
            dialog.setOnDismissListener(d -> {
                if (pending != null) worker.removeCallbacks(pending);
                for (Cell cell : strip) cell.clear();
                if (viewer != this) return;
                viewer = null;
                if (photos[0].widgetSlot >= 0) {
                    finish();
                    return;
                }
                if (index < grid.getFirstVisiblePosition() || index > grid.getLastVisiblePosition())
                    grid.setSelection(index);
            });
            setContentDescription("Toggle photo controls");
            setOnClickListener(v -> toggleControls());
            scale = new ScaleGestureDetector(Gallery.this, new ScaleGestureDetector.SimpleOnScaleGestureListener() {
                @Override public boolean onScale(ScaleGestureDetector d) {
                    magnify(SCALE,d.getFocusX(),d.getFocusY(),d.getScaleFactor());
                    return true;
                }
            });
            scale.setQuickScaleEnabled(false);
            taps = new GestureDetector(Gallery.this, new GestureDetector.SimpleOnGestureListener() {
                @Override public boolean onDown(MotionEvent e) { return true; }
                @Override public boolean onSingleTapConfirmed(MotionEvent e) { return performClick(); }
                @Override public boolean onDoubleTap(MotionEvent e) {
                    toggleZoom(e.getX(), e.getY());
                    return true;
                }
                @Override public boolean onScroll(MotionEvent a, MotionEvent b, float dx, float dy) {
                    event(PAN,dx,dy,b.getPointerCount());
                    if (viewport[0]>1) invalidate();
                    return true;
                }
            });
        }

        private void addControl(View v, int gravity) {
            FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, gravity);
            int side = dp(gravity == (Gravity.TOP | Gravity.CENTER_HORIZONTAL) ? 74 : 14);
            lp.setMargins(side, dp(12), side, dp(16));
            controls.addView(v, lp);
        }

        @SuppressWarnings("deprecation") // Immersive flags on API 26–29.
        private void toggleControls() {
            if (!dialog.isShowing()) return;
            boolean hide = controls.getVisibility() == VISIBLE;
            controls.setVisibility(hide ? INVISIBLE : VISIBLE);
            Window w = dialog.getWindow();
            if (SDK_INT >= 30) {
                WindowInsetsController bars = w.getInsetsController();
                if (bars == null) return;
                bars.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                if (hide) bars.hide(WindowInsets.Type.systemBars());
                else bars.show(WindowInsets.Type.systemBars());
            } else {
                w.getDecorView().setSystemUiVisibility(hide ? SYSTEM_UI_FLAG_FULLSCREEN
                    | SYSTEM_UI_FLAG_HIDE_NAVIGATION | SYSTEM_UI_FLAG_IMMERSIVE_STICKY : SYSTEM_UI_FLAG_VISIBLE);
            }
        }

        void go(int i) {
            if (viewer != this || i == index || i < 0 || i >= photos.length) return;
            if (pending != null) worker.removeCallbacks(pending);
            index = i;
            Photo item = photos[i];
            date.setText(item.date > 0 ? DateUtils.formatDateTime(Gallery.this, item.date,
                DateUtils.FORMAT_SHOW_DATE | DateUtils.FORMAT_SHOW_YEAR | DateUtils.FORMAT_ABBREV_MONTH) : "");
            date.setVisibility(item.date > 0 ? VISIBLE : GONE);
            count.setText(item.widgetSlot >= 0 ? "Photos" : (i + 1) + " of " + photos.length);
            previous.setVisibility(i == 0 ? INVISIBLE : VISIBLE);
            next.setVisibility(i + 1 == photos.length ? INVISIBLE : VISIBLE);
            zoom.setText("2×");
            event(RESET,0,0,0);
            bitmap = thumbs.get(item.id);
            status.setText(bitmap == null ? "Loading…" : "");
            invalidate();
            pending = load(item, false, b -> {
                if (viewer != this || index != i) return;
                bitmap = b;
                status.setText(b == null ? "Photo unavailable" : "");
                invalidate();
            });
            start = Math.max(0, Math.min(i - strip.length / 2, photos.length - strip.length));
            for (int j = 0; j < strip.length; j++) {
                Cell cell = strip[j];
                cell.bind(photos[start + j], start + j);
                boolean current = start + j == i;
                cell.setSelected(current);
                cell.setAlpha(current ? 1 : .74f);
                cell.setScaleX(current ? 1 : .83f);
                cell.setScaleY(current ? 1 : .83f);
            }
        }

        @Override public boolean onTouchEvent(MotionEvent e) {
            scale.onTouchEvent(e);
            taps.onTouchEvent(e);
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    event(DOWN,e.getX(),e.getY(),0);
                    break;
                case MotionEvent.ACTION_CANCEL:
                case MotionEvent.ACTION_POINTER_DOWN:
                    event(CANCEL,0,0,0);
                    break;
                case MotionEvent.ACTION_UP:
                    int step=event(UP,e.getX(),e.getY(),dp(48));
                    if (step!=0) go(index+step);
                    break;
            }
            return true;
        }

        private int event(int action,float x,float y,float value) {
            return Mini.photoEvent(viewport,action,x,y,value,getWidth(),getHeight());
        }

        private void toggleZoom(float fx, float fy) {
            magnify(TOGGLE,fx,fy,0);
        }

        private void magnify(int action,float fx,float fy,float scale) {
            if (bitmap == null) return;
            boolean enlarged=viewport[0]>1;
            event(action,fx,fy,scale);
            if (enlarged!=(viewport[0]>1)) zoom.setText(enlarged ? "2×" : "Fit");
            invalidate();
        }

        @Override protected void onDraw(Canvas c) {
            if (bitmap == null) return;
            event(DRAW,bitmap.getWidth(),bitmap.getHeight(),0);
            bounds.set(viewport[6],viewport[7],viewport[8],viewport[9]);
            c.drawBitmap(bitmap, null, bounds, paint);
        }
    }
}
