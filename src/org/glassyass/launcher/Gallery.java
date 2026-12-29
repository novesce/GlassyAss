// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Activity;
import android.app.Dialog;
import android.content.*;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.database.CharArrayBuffer;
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

public final class Gallery extends LauncherActivity {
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
    private static final int LIBRARY=0, COLLECTIONS=1, ALBUM=2, RESULTS=3, BACK=4, SEARCH=5;
    private static native int pageFor(int current,int request,boolean loaded,boolean empty,
                                      int first,int groups,int[] fields);
    private final int[] navigation=new int[6];
    private static native int findPhoto(long[] ids,int[] subset,int count,long id);
    static native String selectPhoto(int count,int widthDp,int current,int target,boolean widget,
                                     int[] strip,float[] style,float[] viewport);
    private static native int[] rootFields(String text,int[] ends);
    private static native int searchFields(String text,int[] ends,String needle,int base,boolean folded,
                                           int[] matches,String patch,int[] offsets);
    private static native int[] scanFields(String text,int[] ends,String needle,int total,boolean folded,
                                           int[] matches,int[] cursor,String patch,int[] offsets);
    static int searchBlock(String text,int[] ends,String needle,int base,boolean folded,int[] matches) {
        return searchFields(text,ends,needle,base,folded,matches,null,null);
    }
    static int[] scanBlock(String text,int[] ends,String needle,int total,boolean folded,int[] matches,int[] cursor) {
        return scanFields(text,ends,needle,total,folded,matches,cursor,null,null);
    }
    private int mode, zoom, album;
    private int[] groups, subset;
    private String query="";
    private volatile int searchId;
    private boolean selectedOnly;
    private Library library;
    private Uri[] linked;
    private Viewer viewer;
    private boolean motionEnabled, lowMemory;
    private static native int releasePhoto(float[] state,float x,float y,float threshold,
        int width,int height,int index,int count,int axis,boolean dragging,boolean widget);
    private static native void fitNeighbor(float[] data,int bw,int bh,int width,int height);
    static native int beginPhoto(float[] data,int mode,int direction);
    static native int dragPhoto(float[] data,float dx,float dy,int w,int h,int index,int count,int axis);
    static native int photoFrame(float[] data,int mode,float progress,int width,int height);
    private int photoCount, widgetSlot = -1;

    private int row(int position) { return subset == null ? position : subset[position]; }
    private int first;
    private long reopen = -1;
    private boolean resumed;

    // gallery_layout reserves slots 0..84 for whole dp, then the notice
    // width, thumbnail and preview edges, and the available decoder paths.
    private static final int NOTE_WIDTH=85, TILE=86, PREVIEW=87, PROVIDER_THUMBS=88, IMAGE_DECODER=89;
    private static final int SELECTABLE=90, INSETS=91, HIDDEN=92, SHOWN=93, IMMERSIVE=94, BARS=95;
    // Each shape holds fill, pixel radius, stroke width and stroke color.
    private static final int GLASS=96, ACTION=100, CLEAR_SHAPE=104, PAIR=108, SEARCH_SHAPE=112,
        ACTIVE=116, INACTIVE=120, COVER=124, HEADING=128, THUMB=132;
    private static final int BUTTON_SIZE=136, PAD=137, ACTION_PAD=138, PAD_Y=139, BUTTON_SP=140,
        ARROW_SP=141, RIPPLE=142, INK=143, ACTIVE_INK=144, MUTED=145, SUBTITLE=146,
        BAR_TOP=147, BAR_MID=148, BAR_END=149;
    private final int[] layout=new int[BAR_END+1];
    // Decodes are serialized on the Gallery worker.
    private final int[] target=new int[2];
    private Size tileSize;
    static native void layoutPlan(float density,int sdk,int[] layout);
    private int dp(int n) { return layout[n]; }

    private Button button(String text, int shape, Runnable action) {
        Button b = new Button(this);
        b.setTypeface(LauncherFonts.face(this,true));
        b.setAllCaps(false);
        b.setStateListAnimator(null);
        b.setIncludeFontPadding(false);
        b.setLetterSpacing(0);
        b.setTextSize(layout[BUTTON_SP]);
        b.setMinWidth(layout[BUTTON_SIZE]);
        b.setMinHeight(layout[BUTTON_SIZE]);
        int pad=layout[shape==ACTION ? ACTION_PAD : PAD];
        b.setPadding(pad,layout[PAD_Y],pad,layout[PAD_Y]);
        b.setText(text);
        b.setTextColor(layout[INK]);
        b.setBackground(new RippleDrawable(ColorStateList.valueOf(layout[RIPPLE]),rounded(shape),null));
        b.setOnClickListener(v -> action.run());
        return b;
    }

    private GradientDrawable rounded(int at) {
        return Mini.rounded(layout[at],layout[at+1],layout[at+2],layout[at+3]);
    }

    private Button arrow(boolean next, int shape, String description, Runnable action) {
        Button b = button("", shape, action);
        Mini.symbol(b, next ? R.drawable.mark_next : R.drawable.mark_back);
        b.setContentDescription(description);
        return b;
    }

    private final int fonts = LauncherFonts.generation();
    @Override protected void onRestart() {
        super.onRestart();
        if (fonts!=LauncherFonts.generation()) recreate();
    }
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        MiniTask.begin(this);
        Mini.handleBack(this);
        if (state != null) {
            first = state.getInt("first");
            mode=state.getInt("page");
            zoom=state.getInt("zoom");
            album=state.getInt("album");
            query=state.getString("query","");
            reopen = state.getLong("photo", -1);
            if (state.getBoolean("linked")) linked = SharedPhotos.saved(this);
        }
        thread.start();
        worker = new Handler(thread.getLooper());
        layoutPlan(getResources().getDisplayMetrics().density,SDK_INT,layout);
        tileSize=new Size(layout[TILE],layout[TILE]);
        getWindow().setBackgroundDrawable(new ColorDrawable(Color.BLACK));
        FrameLayout page = new FrameLayout(this);
        body = new FrameLayout(this);
        page.addView(body, -1, -1);

        LinearLayout bar = new LinearLayout(this);
        bar.setPadding(dp(14), dp(6), dp(14), dp(16));
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[] {layout[BAR_TOP],layout[BAR_MID],layout[BAR_END]}));
        LinearLayout titles = Mini.column(this);
        title = Mini.label(this,"Library", 34, layout[INK], true);
        title.setGravity(Gravity.START);
        title.setMaxLines(1);
        title.setEllipsize(android.text.TextUtils.TruncateAt.END);
        title.setAutoSizeTextTypeUniformWithConfiguration(18, 34, 1, android.util.TypedValue.COMPLEX_UNIT_SP);
        titles.addView(title, -1, -2);
        subtitle = Mini.label(this,"", 14, layout[SUBTITLE], false);
        subtitle.setGravity(Gravity.START);
        subtitle.setSingleLine(true);
        titles.addView(subtitle, -1, -2);
        bar.addView(titles, new LinearLayout.LayoutParams(0, -2, 1));
        access = button("•••", GLASS, () -> menu(OPTIONS));
        access.setContentDescription("Library options");
        access.setPadding(0,0,0,0);
        bar.addView(access,dp(46),dp(46));
        bar.addView(new Space(this),dp(8),1);
        bar.addView(arrow(false, GLASS, "Back", this::onBackPressed),dp(46),dp(46));
        page.addView(bar,-1,-2);

        tabs = new LinearLayout(this);
        tabs.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout pair = new LinearLayout(this);
        pair.setBackground(rounded(PAIR));
        pair.setPadding(dp(4),dp(4),dp(4),dp(4));
        libraryTab = button("Library", CLEAR_SHAPE, () -> browse(LIBRARY));
        albumsTab = button("Collections", CLEAR_SHAPE, () -> browse(COLLECTIONS));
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
        search.setBackground(rounded(SEARCH_SHAPE));
        search.setOnClickListener(v -> search());
        tabs.addView(search,dp(52),dp(52));
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2,-2,Gravity.BOTTOM|Gravity.CENTER_HORIZONTAL);
        lp.bottomMargin = dp(12);
        page.addView(tabs,lp);
        grid = new GridView(this);
        SpringScroll.tune(grid);
        grid.setStretchMode(GridView.STRETCH_COLUMN_WIDTH);
        grid.setHorizontalSpacing(dp(1));
        grid.setVerticalSpacing(dp(1));
        grid.setClipToPadding(false);
        grid.setRecyclerListener(v -> ((Cell) v).clear());
        grid.setOnItemClickListener((parent, v, position, id) -> open(position,true));
        grid.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) -> {
            if (r-l != or-ol && r>l) columns(r-l);
        });
        setContentView(page);
        Mini.insets(getWindow(),page,false);
    }

    private void columns(int width) {
        grid.setNumColumns(Mini.columns(width,getResources().getDisplayMetrics().density,zoom));
    }

    private static final int ACCESS=0, LOAD=1, PHOTOS_PAGE=2, OPTIONS=3, MANAGE=4;
    private static final int REFRESH=1, REQUEST=2, SETTINGS=3, FIND=4, OPT_VIEW=5,
        OPT_REQUEST=6, ZOOM_IN=7, ZOOM_OUT=8, ACCESS_MENU=9;
    static native String[] panel(int stage,int count,int groups,boolean opted,boolean granted,
                                  boolean partial,boolean retry,int[] values);

    private void menu(int stage) {
        int[] actions=new int[4];
        String[] items=panel(stage,zoom,grid.getParent()!=null?1:0,false,false,false,false,actions);
        PopupMenu menu=new PopupMenu(this,access);
        for (int i=0;i<items.length;i++) if (items[i]!=null) {
            int action=actions[i];
            menu.getMenu().add(items[i]).setEnabled(action>0).setOnMenuItemClickListener(it -> {
                act(action);
                return true;
            });
        }
        if (stage==OPTIONS && linked!=null) {
            menu.getMenu().add("Device library").setOnMenuItemClickListener(v->{switchSource(null);return true;});
            menu.getMenu().add("Disconnect selected photos").setOnMenuItemClickListener(v->{
                SharedPhotos.disconnect(this);
                switchSource(null);
                return true;
            });
        }
        if (stage==OPTIONS)
            menu.getMenu().add("Google Photos…").setOnMenuItemClickListener(v -> { cloud(); return true; });
        menu.show();
    }

    private void cloud() {
        Uri[] saved=SharedPhotos.saved(this);
        android.app.AlertDialog.Builder dialog=new android.app.AlertDialog.Builder(this)
            .setTitle("Google Photos")
            .setMessage("Choose up to 50 photos in Android’s picker. Enable Google Photos as your cloud media provider to include backed-up pictures. Only selected links are kept. Choosing again replaces them.")
            .setPositiveButton("Choose photos",(d,i)->SharedPhotos.choose(this))
            .setNegativeButton("Cancel",null);
        if (saved.length>0) dialog.setNeutralButton("View "+saved.length,(d,i)->switchSource(saved));
        dialog.show();
    }

    private void switchSource(Uri[] source) {
        linked=source;
        mode=LIBRARY;
        query="";
        clear();
        first=0;
        reopen=-1;
        if (resumed) refresh();
    }

    @Override protected void onActivityResult(int request,int result,Intent data) {
        super.onActivityResult(request,result,data);
        if (request==SharedPhotos.PICK && result==RESULT_OK && data!=null) {
            Uri[] selection=SharedPhotos.link(this,data);
            if (selection!=null) switchSource(selection);
        }
    }

    private void act(int action) {
        // Persist only explicit opt-in. Android grants are checked on each resume.
        if (action==OPT_VIEW || action==OPT_REQUEST)
            getPreferences(MODE_PRIVATE).edit().putBoolean("optIn",true).apply();
        switch (action) {
            case OPT_VIEW: case REFRESH: refresh(); break;
            case OPT_REQUEST: case REQUEST: requestAccess(); break;
            case SETTINGS: settings(); break;
            case FIND: search(); break;
            case ACCESS_MENU:
                if (layout[SELECTABLE]!=0 && !granted(PHOTOS) && granted(READ_MEDIA_VISUAL_USER_SELECTED))
                    menu(MANAGE);
                else settings();
                break;
            case ZOOM_IN: case ZOOM_OUT:
                int start=grid.getFirstVisiblePosition();
                zoom+=action==ZOOM_IN?1:-1;
                columns(grid.getWidth());
                grid.setSelection(start);
        }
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
                browse(SEARCH);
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
        if (linked!=null && mode==LIBRARY) switchSource(null);
        else browse(BACK);
    }

    private boolean blocked(int stage,int count,int groups) {
        boolean opted=stage==ACCESS && getPreferences(MODE_PRIVATE).getBoolean("optIn",false);
        boolean full=stage==ACCESS && granted(PHOTOS);
        if (stage==ACCESS) selectedOnly=!full && layout[SELECTABLE]!=0 && granted(READ_MEDIA_VISUAL_USER_SELECTED);
        boolean retry=opted && !full && !selectedOnly && shouldShowRequestPermissionRationale(PHOTOS);
        int[] state=new int[4];
        String[] labels=panel(stage,count,groups,opted,full,selectedOnly,retry,state);
        if (stage==ACCESS) access.setVisibility(state[2]!=0?VISIBLE:GONE);
        if (labels[0]!=null) subtitle.setText(labels[0]);
        if (state[1]!=0) reopen=-1;
        int action=state[0];
        if (action==0) return false;
        body.removeAllViews();
        ScrollView scroll = new SpringScroll(this);
        scroll.setFillViewport(true);
        LinearLayout box = Mini.column(this);
        box.setGravity(Gravity.CENTER);
        // Leave the first and last lines reachable under the floating bars.
        box.setPadding(dp(24), dp(84), dp(24), tabs.getVisibility()==VISIBLE ? dp(82) : dp(44));
        box.addView(Mini.label(Gallery.this,labels[1], 26, layout[INK], true));
        TextView note = Mini.label(this,labels[2], 17, layout[MUTED], false);
        note.setMaxWidth(layout[NOTE_WIDTH]);
        note.setLineSpacing(dp(3), 1);
        note.setPadding(0, dp(10), 0, dp(24));
        box.addView(note, -2, -2);
        box.addView(button(labels[3], ACTION, () -> act(action)), -2, -2);
        if (stage==ACCESS || stage==LOAD)
            box.addView(button("Google Photos…",CLEAR_SHAPE,this::cloud),-2,-2);
        scroll.addView(box);
        body.addView(scroll);
        return true;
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

    private void requestAccess() {
        requestPermissions(layout[SELECTABLE]!=0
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
        linked=null;
        setIntent(intent);
    }

    @Override protected void onResume() {
        super.onResume();
        motionEnabled=Mini.motion(this);
        android.app.ActivityManager memory=getSystemService(android.app.ActivityManager.class);
        lowMemory=memory.isLowRamDevice() || memory.getMemoryClass()<=128;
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
        if (viewer != null) reopen = viewer.dialog.isShowing() && viewer.index >= 0 && library != null
            ? library.ids[row(viewer.index)] : -1;
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        remember();
        state.putInt("first", first);
        state.putInt("page", mode);
        state.putInt("zoom", zoom);
        state.putInt("album", album);
        state.putString("query", query);
        state.putLong("photo", reopen);
        state.putBoolean("linked",linked!=null);
        super.onSaveInstanceState(state);
    }

    private void clear() {
        remember();
        if (viewer != null) {
            viewer.stopMotion();
            viewer.dialog.dismiss();
        }
        body.animate().cancel();
        viewer = null;
        if (session != null) session.cancel();
        worker.removeCallbacksAndMessages(null);
        main.removeCallbacksAndMessages(null);
        grid.setAdapter(null);
        ++searchId;
        library = null;
        subset = groups = null;
        photoCount = 0;
        widgetSlot = -1;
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
            widgetSlot = widget;
            photoCount = 1;
            open(0,false);
            return;
        }
        if (linked!=null && linked.length>0) {
            access.setVisibility(VISIBLE);
            session=new CancellationSignal();
            Library selection=new Library(linked.length,false);
            // Picker URIs are opaque. Use selection-local IDs, never parse
            // provider paths or assume cloud media have MediaStore rows.
            selection.sources=linked;
            Names names=selection.names[0]=new Names(linked.length);
            StringBuilder labels=new StringBuilder();
            for (int i=0;i<linked.length;i++) {
                selection.ids[i]=i+1;
                names.ends[2*i]=labels.append("Photo ").append(i+1).length();
                names.ends[2*i+1]=labels.append("Selected photos").length();
            }
            names.text=labels.toString();
            show(selection,Mini.albums(selection.buckets,false,0));
            return;
        }
        linked=null;
        if (blocked(ACCESS,0,0)) return;
        ProgressBar spinner = new ProgressBar(this);
        spinner.setIndeterminateTintList(ColorStateList.valueOf(layout[MUTED]));
        body.addView(spinner, new FrameLayout.LayoutParams(dp(36), dp(36), Gravity.CENTER));
        CancellationSignal signal = session = new CancellationSignal();
        worker.post(() -> {
            Library found = query(signal);
            if (signal.isCanceled()) return;
            int[] grouped=found==null?null:Mini.albums(found.buckets,false,0);
            main.post(() -> {
                if (!signal.isCanceled() && !isFinishing()) show(found, grouped);
            });
        });
    }

    private static final Uri IMAGES = SDK_INT >= 29
        ? Media.getContentUri(MediaStore.VOLUME_EXTERNAL) : Media.EXTERNAL_CONTENT_URI;

    // Retain provider spelling in contiguous blocks. Android folds only blocks
    // with non-ASCII fields, caching just changed fields on the worker. ROOT
    // can expand characters and the final sigma depends on word context.
    static final int BLOCK=512;
    static final class Names {
        final int[] ends;
        String text, folded;
        int[] offsets;
        Names(int rows) { ends=new int[rows*2]; }
        String name(int i) {
            int at=2*(i%BLOCK);
            return text.substring(at==0?0:Math.max(ends[at-1],ends[at-2]),ends[at]);
        }
        // Each block starts with an explicit folder, so a run can never
        // reach into another block. Only album headers need these strings.
        String folder(int i) {
            int end=2*(i%BLOCK)+1;
            while (ends[end]<0) end-=2;
            return text.substring(ends[end-1],ends[end]);
        }
        int search(String needle,int base,int[] matches) {
            if (folded==null) {
                int count=searchBlock(text,ends,needle,base,false,matches);
                if (count!=-2) return count;
                fold();
            }
            if (offsets==ends) return searchBlock(folded,ends,needle,base,true,matches);
            return searchFields(text,ends,needle,base,false,matches,folded,offsets);
        }
        private void fold() {
            int[] spans=rootFields(text,ends);
            StringBuilder out=new StringBuilder();
            int used=0;
            boolean aligned=true;
            for (int i=0;i<spans.length;i+=2) {
                int field=spans[i];
                String original=text.substring(spans[i+1],ends[field]);
                String lower=original.toLowerCase(java.util.Locale.ROOT);
                if (original.equals(lower)) continue;
                aligned &= original.length()==lower.length();
                spans[used++]=field;
                spans[used++]=out.append(lower).length();
            }
            // If the sparse index costs more than the omitted UTF-16 data,
            // keep one contiguous block and reuse the provider's field ends.
            if (aligned && used>0 && text.length()-out.length()<=2*used) {
                if (out.length()!=text.length()) {
                    out.setLength(0);
                    int start=0;
                    for (int end:ends) if (end>=0) {
                        out.append(text.substring(start,end).toLowerCase(java.util.Locale.ROOT));
                        start=end;
                    }
                }
                offsets=ends;
            } else offsets=used==spans.length?spans:java.util.Arrays.copyOf(spans,used);
            folded=out.toString();
        }
        int[] append(String needle,int total,int[] matches,int[] cursor) {
            if (folded==null) {
                matches=scanBlock(text,ends,needle,total,false,matches,cursor);
                if (matches==null || cursor[2]==0) return matches;
                fold();
            }
            if (offsets==ends) return scanBlock(folded,ends,needle,total,true,matches,cursor);
            return scanFields(text,ends,needle,total,false,matches,cursor,folded,offsets);
        }
    }

    // Keep provider order in flat columns. Albums and search results refer to
    // these rows directly. Only BitmapFactory needs explicit EXIF rotation.
    private static final class Library {
        final long[] ids, dates;
        Uri[] sources;
        final int[] buckets, rotations;
        final Names[] names;
        String folder(int i) { return names[i/BLOCK].folder(i); }
        Library(int count,boolean legacy) {
            ids=new long[count];
            dates=new long[count];
            buckets=new int[count];
            rotations=legacy?new int[count]:null;
            names=new Names[(count+BLOCK-1)/BLOCK];
        }
    }

    private Library query(CancellationSignal signal) {
        String[] columns = {Media._ID, Media.ORIENTATION, Media.DATE_TAKEN, Media.DATE_ADDED,
            Media.BUCKET_ID, Media.BUCKET_DISPLAY_NAME, Media.DISPLAY_NAME};
        try (Cursor c = getContentResolver().query(IMAGES, columns, null, null,
                Media.DATE_ADDED + " DESC, " + Media._ID + " DESC", signal)) {
            if (c == null) return null;
            Library rows = new Library(c.getCount(),layout[IMAGE_DECODER]==0);
            String previous=null;
            CharArrayBuffer name=new CharArrayBuffer(128);
            StringBuilder text=new StringBuilder(8192);
            Names block=null;
            int at=0;
            for (int i=0; i<rows.ids.length; i++) {
                if (signal.isCanceled() || !c.moveToNext()) return null;
                rows.ids[i]=c.getLong(0);
                if (rows.rotations!=null) rows.rotations[i]=c.getInt(1);
                long taken=c.getLong(2);
                rows.dates[i]=taken>0?taken:c.getLong(3)*1000L;
                rows.buckets[i]=c.getInt(4);
                String folder=c.isNull(5)?"Photos":c.getString(5);
                if (block==null) {
                    block=rows.names[i/BLOCK]=new Names(Math.min(BLOCK,rows.ids.length-i));
                    text.setLength(0);
                    previous=null;
                }
                if (!c.isNull(6)) {
                    c.copyStringToBuffer(6,name);
                    text.append(name.data,0,name.sizeCopied);
                }
                block.ends[at++]=text.length();
                block.ends[at++]=folder.equals(previous) ? -1 : text.append(folder).length();
                previous=folder;
                if (at==block.ends.length) {
                    block.text=text.toString();
                    block=null;
                    at=0;
                }
            }
            return rows;
        } catch (RuntimeException e) {
            return null; // Volume removed, grant changed or provider unavailable.
        }
    }

    private void show(Library found, int[] grouped) {
        body.removeAllViews();
        if (blocked(LOAD,found==null?-1:found.ids.length,grouped==null?-1:grouped.length)) return;
        library = found;
        groups = grouped;
        tabs.setVisibility(VISIBLE);
        browse(mode);
    }

    private static String countText(int n) {
        return n + (n == 1 ? " photo" : " photos");
    }

    private void tab(Button button,boolean active) {
        button.setBackground(rounded(active ? ACTIVE : INACTIVE));
        button.setTextColor(layout[active ? ACTIVE_INK : INK]);
        button.setSelected(active);
    }

    private void browse(int page) {
        int count=groups==null?0:groups.length/2;
        page=pageFor(mode,page,library!=null,query.isEmpty(),first,count,navigation);
        if (page==-2) return;
        if (page==-1) { finish(); return; }
        boolean animate=motionEnabled && page!=mode && body.getChildCount()!=0;
        int direction=page==COLLECTIONS && mode==ALBUM || page==LIBRARY ? -1 : 1;
        body.animate().cancel();
        body.setAlpha(1);
        body.setTranslationX(0);
        int request=++searchId;
        subset=null;
        photoCount=0;
        first=navigation[0];
        grid.setAdapter(null);
        body.removeAllViews();
        mode = page;
        if (animate) {
            body.setAlpha(.35f);
            body.setTranslationX(direction*dp(26));
            body.animate().translationX(0).alpha(1).setDuration(235)
                .setInterpolator(SpringMotion.TIMING).start();
        }
        if (navigation[1]!=0) query="";
        tab(libraryTab,navigation[2]!=0);
        tab(albumsTab,navigation[3]!=0);
        if (mode==COLLECTIONS) {
            title.setText("Collections");
            subtitle.setText(count+(navigation[4]!=0?" album":" albums"));
            ListView list=new ListView(this);
            SpringScroll.tune(list);
            list.setDivider(null);
            list.setPadding(dp(16),dp(84),dp(16),dp(82));
            list.setClipToPadding(false);
            list.setRecyclerListener(v->((AlbumRow)v).cover.clear());
            list.setAdapter(new BaseAdapter() {
                public int getCount(){return count;}
                public String getItem(int i){return library.folder(groups[i]);}
                public long getItemId(int i){return library.ids[groups[i]];}
                public View getView(int i,View old,ViewGroup parent) {
                    AlbumRow row=old==null?new AlbumRow():(AlbumRow)old;
                    row.cover.bind(groups[i],i);
                    row.name.setText(getItem(i));
                    row.size.setText(countText(groups[i+count]));
                    return row;
                }
            });
            list.setOnItemClickListener((p,v,i,id)->{
                album=library.buckets[groups[i]];
                browse(ALBUM);
            });
            body.addView(list);
            if (count!=0) list.setSelection(navigation[5]);
            return;
        }
        if (mode==ALBUM) {
            subset=Mini.albums(library.buckets,true,album);
            if (subset==null || subset.length==0) {browse(COLLECTIONS); return;}
            photoCount=subset.length;
            title.setText(library.folder(subset[0]));
        } else if (mode==RESULTS) {
            title.setText("Search");
            subtitle.setText("Searching…");
            Library source=library;
            String needle=query.toLowerCase(java.util.Locale.ROOT);
            worker.post(() -> searchPhotos(request,source,needle));
            return;
        } else {
            title.setText(library.sources==null?"Library":"Selected photos");
            photoCount=library.ids.length;
        }
        showPhotos();
    }

    private void searchPhotos(int request,Library source,String needle) {
        int[] cursor=new int[3]; // Next provider row, used slots, ROOT fallback.
        int[] matches=new int[0];
        for (Names block:source.names) {
            if (request!=searchId) return;
            matches=block.append(needle,source.ids.length,matches,cursor);
            if (matches==null) {
                main.post(() -> {
                    if (request==searchId) blocked(PHOTOS_PAGE,-1,0);
                });
                return;
            }
        }
        int[] result=matches;
        int size=cursor[1];
        main.post(() -> {
            if (request!=searchId || isFinishing()) return;
            subset=result;
            photoCount=size;
            showPhotos();
        });
    }

    private void showPhotos() {
        Library found=library;
        int[] indices=subset;
        int count=photoCount;
        if (blocked(PHOTOS_PAGE,count,0)) return;
        columns(body.getWidth());
        grid.setPadding(0,dp(82),0,dp(82));
        grid.setAdapter(new BaseAdapter() {
            public int getCount() { return count; }
            private int index(int i) { return indices==null?i:indices[i]; }
            public String getItem(int i) { int row=index(i); return found.names[row/BLOCK].name(row); }
            public long getItemId(int i) { return found.ids[index(i)]; }
            public View getView(int i, View recycled, ViewGroup parent) {
                Cell cell = recycled == null ? new Cell() : (Cell) recycled;
                cell.bind(index(i), i);
                return cell;
            }
        });
        body.addView(grid);
        grid.setSelection(Math.min(first, count - 1));
        long id = reopen;
        reopen = -1;
        if (id != -1) {
            int position=findPhoto(found.ids,indices,count,id);
            if (position>=0) open(position,false);
        }
    }

    private final class AlbumRow extends LinearLayout {
        final Cell cover=new Cell();
        final TextView name=Mini.label(Gallery.this,"",19,Color.WHITE,true);
        final TextView size=Mini.label(Gallery.this,"",15,layout[MUTED],false);
        AlbumRow() {
            super(Gallery.this);
            setGravity(Gravity.CENTER_VERTICAL);
            setPadding(0,dp(7),0,dp(7));
            cover.setBackground(rounded(COVER));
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
            addView(Mini.indicator(Gallery.this,R.drawable.mark_next,layout[MUTED]),dp(15),dp(18));
        }
    }

    private final class Cell extends ImageView {
        int photo = -1;
        Runnable pending;
        Cell() {
            super(Gallery.this);
            setScaleType(ScaleType.CENTER_CROP);
            setBackgroundColor(layout[COVER]);
        }
        @Override protected void onMeasure(int width, int height) {
            int side = MeasureSpec.getSize(width);
            setMeasuredDimension(side, side);
        }
        void clear() {
            if (pending != null) worker.removeCallbacks(pending);
            pending = null;
            photo = -1;
            setImageDrawable(null);
        }
        void bind(int item, int position) {
            if (photo == item) return;
            clear();
            photo = item;
            setContentDescription("Photo " + (position + 1));
            Long id=library.ids[item];
            Bitmap cached = thumbs.get(id);
            if (cached != null) setImageBitmap(cached);
            else pending = load(item, true, b -> {
                if (photo != item) return;
                if (b == null) setImageResource(android.R.drawable.ic_menu_gallery);
                else {
                    thumbs.put(id, b);
                    setImageBitmap(b);
                }
            });
        }
    }

    // One queued job per cell. The current full-size preview jumps ahead of the grid.
    private Runnable load(int photo, boolean small, Consumer<Bitmap> ready) {
        CancellationSignal signal = session;
        int slot=widgetSlot;
        long id=slot>=0?-1:library.ids[photo];
        Uri source=slot>=0?null:library.sources==null?ContentUris.withAppendedId(IMAGES,id):library.sources[photo];
        int rotation=slot>=0 || library.rotations==null?0:library.rotations[photo];
        Runnable job = () -> {
            Bitmap bitmap = decode(source,rotation,slot,small,signal);
            main.post(() -> {
                if (!signal.isCanceled()) ready.accept(bitmap);
            });
        };
        if (small) worker.post(job);
        else worker.postAtFrontOfQueue(job);
        return job;
    }

    private Bitmap decode(Uri uri,int rotation,int slot,boolean small,CancellationSignal signal) {
        if (slot >= 0) return PhotoWidget.read(this, slot);
        ContentResolver resolver = getContentResolver();
        int edge = layout[small ? TILE : PREVIEW];
        try {
            if (small && layout[PROVIDER_THUMBS]!=0) {
                try {
                    return resolver.loadThumbnail(uri, tileSize, signal);
                } catch (IOException unavailable) {
                    if (signal.isCanceled()) return null;
                    // A readable image may have no provider thumbnail. Sample it below.
                }
            }
            if (layout[IMAGE_DECODER]!=0) {
                return ImageDecoder.decodeBitmap(ImageDecoder.createSource(resolver, uri), (d, info, src) -> {
                    Size s = info.getSize();
                    if (Mini.decodeInto(s.getWidth(),s.getHeight(),edge,false,target))
                        d.setTargetSize(target[0],target[1]);
                });
            }
            BitmapFactory.Options opts = new BitmapFactory.Options();
            opts.inJustDecodeBounds = true;
            try (InputStream in = resolver.openInputStream(uri)) {
                BitmapFactory.decodeStream(in, null, opts);
            }
            if (opts.outWidth <= 0 || opts.outHeight <= 0 || signal.isCanceled()) return null;
            opts.inJustDecodeBounds = false;
            if (!Mini.decodeInto(opts.outWidth,opts.outHeight,edge,true,target)) return null;
            opts.inSampleSize=target[0];
            try (InputStream in = resolver.openInputStream(uri)) {
                Bitmap b = BitmapFactory.decodeStream(in, null, opts);
                if (b == null || rotation == 0) return b;
                Matrix m = new Matrix();
                m.setRotate(rotation);
                Bitmap rotated=Bitmap.createBitmap(b,0,0,b.getWidth(),b.getHeight(),m,true);
                if (rotated!=b) b.recycle(); // Private decoder input, never published.
                return rotated;
            }
        } catch (IOException | RuntimeException | OutOfMemoryError e) {
            return null;
        }
    }

    private void open(int position,boolean tapped) {
        if (viewer != null || position < 0 || position >= photoCount) return;
        viewer = new Viewer(position);
        viewer.opening=tapped && motionEnabled;
        viewer.dialog.show();
        viewer.dialog.getWindow().setLayout(-1,-1);
        viewer.display(position);
    }

    private final class Viewer extends View {
        final Dialog dialog = new Dialog(Gallery.this, android.R.style.Theme_Material_NoActionBar) {
            @Override public void onBackPressed() { closePhoto(); }
        };
        final FrameLayout controls = new FrameLayout(Gallery.this);
        final TextView date = Mini.label(Gallery.this,"", 15, Color.WHITE, true);
        final TextView count = Mini.label(Gallery.this,"", 13, Color.WHITE, false);
        final TextView status = Mini.label(Gallery.this,"", 16, Color.LTGRAY, false);
        final int widthDp = getResources().getConfiguration().screenWidthDp;
        // gallery_view: count, start, arrows, changed mask, selected slot, positions.
        static final int BACK_TARGET=11, NEXT_TARGET=12, NAV=13, END=14, CHANGES=15;
        final int[] window=new int[CHANGES+5];
        final float[] style=new float[5+5]; // Per-cell alpha, then scale.
        String counter;
        final boolean widget=widgetSlot>=0;
        final Cell[] strip;
        final Button previous, next, zoom;
        final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
        final RectF bounds = new RectF();
        final ScaleGestureDetector scale;
        final GestureDetector taps;
        Bitmap bitmap;
        Runnable pending;
        int index = -1;
        boolean dirty=true;
        // Same event and state order as gallery.h. No allocations on MOVE or DRAW.
        static final int DOWN=1, CANCEL=2, PAN=4, SCALE=5, TOGGLE=6, DRAW=7;
        final float[] viewport=new float[10];

        // gallery.h packs the image, anchor, gesture start and output geometry
        // into a single per-view buffer. No bitmap copies or per-frame objects.
        static final int OPEN=0, CLOSE=1, RETURN=2, SLIDE=3, ZOOM=4, DRAG=5, REST=-1;
        static final int TILE_RECT=4, X=12, Y=13, OPEN_AMOUNT=14, CHROME=16,
            CLIP=18, DRAW_RECT=22, DIM_ALPHA=26, FADE=27, SIDE=28, HORIZONTAL=1, VERTICAL=2, NO_SIDE=-2, DISMISS=-3, SNAP_BACK=-4;
        final float[] motion=new float[36];
        final RectF moving=new RectF(), neighborBounds=new RectF();
        final int[] location=new int[2];
        final android.animation.ValueAnimator timeline=android.animation.ValueAnimator.ofFloat(0,1);
        int transition=REST, axis, neighborItem=-1;
        float fraction;
        boolean opening, hiding;
        Cell source;
        Bitmap neighbor;

        private void anchor() {
            java.util.Arrays.fill(motion,TILE_RECT,TILE_RECT+4,0f);
            if (widget || index<0 || library==null) return;
            View v=grid.getChildAt(index-grid.getFirstVisiblePosition());
            if (!(v instanceof Cell) || ((Cell)v).photo!=row(index) || !v.isShown() || v.getWidth()==0) return;
            getLocationOnScreen(location);
            int left=location[0], top=location[1];
            v.getLocationOnScreen(location);
            int x=location[0]-left, y=location[1]-top;
            if (y+v.getHeight()<=0 || y>=getHeight()) return;
            motion[TILE_RECT]=x;
            motion[TILE_RECT+1]=y;
            motion[TILE_RECT+2]=x+v.getWidth();
            motion[TILE_RECT+3]=y+v.getHeight();
            source=(Cell)v;
            source.setAlpha(0);
        }

        private void releaseSource() {
            if (source!=null) source.setAlpha(1);
            source=null;
        }

        private void stopMotion() {
            // Mark an interrupted exit inert before cancel dispatches onAnimationEnd.
            transition=REST;
            if (timeline.isStarted()) timeline.cancel();
            releaseSource();
            neighbor=null;
            neighborItem=-1;
            axis=0;
            motion[X]=motion[Y]=0;
            motion[OPEN_AMOUNT]=1;
            controls.setAlpha(hiding ? 0 : 1);
            invalidate();
        }

        private void animateTo(int mode,int direction) {
            int duration=beginPhoto(motion,mode,direction);
            Bitmap other=neighbor;
            stopMotion();
            if (mode==CLOSE || mode==OPEN) anchor();
            if (mode==SLIDE || mode==RETURN) neighbor=other;
            transition=mode;
            timeline.setDuration(duration);
            timeline.start();
        }

        private void frame(float progress,MotionEvent drag) {
            fraction=progress;
            resolveBounds();
            if (drag==null) photoFrame(motion,transition,progress,getWidth(),getHeight());
            else {
                int target=dragPhoto(motion,drag.getX()-viewport[3],drag.getY()-viewport[4],
                    getWidth(),getHeight(),index,photoCount,axis);
                axis=target==NO_SIDE ? VERTICAL : HORIZONTAL;
                int adjacent=target==NO_SIDE ? -1 : target;
                if (neighborItem!=adjacent) {
                    neighborItem=adjacent;
                    bindNeighbor(thumbnail(adjacent));
                }
            }
            if (!hiding && motion[FADE]!=0)
                controls.setAlpha(motion[CHROME]);
            invalidate();
        }

        // Fit a neighboring image once, then translate its cached bounds as
        // the finger moves. Only the current image needs its own zoom state.
        private void bindNeighbor(Bitmap image) {
            neighbor=image;
            if (image==null) return;
            fitNeighbor(motion,image.getWidth(),image.getHeight(),getWidth(),getHeight());
        }

        private Bitmap thumbnail(int i) {
            return i<0 || i>=photoCount || widget || library==null ? null : thumbs.get(library.ids[row(i)]);
        }

        private void closePhoto() {
            if (viewer!=this || transition==CLOSE) return;
            if (!motionEnabled || widget || bitmap==null || !isLaidOut()) {
                dialog.dismiss();
                return;
            }
            controls.animate().cancel();
            animateTo(CLOSE,0);
        }

        private void drag(MotionEvent e) {
            if (transition!=REST && transition!=DRAG || viewport[5]==0 || viewport[0]!=1) return;
            transition=DRAG;
            frame(0,e);
        }

        private void resolveBounds() {
            if (!dirty || bitmap==null) return;
            event(DRAW,bitmap.getWidth(),bitmap.getHeight(),0);
            System.arraycopy(viewport,6,motion,0,4);
            bounds.set(viewport[6],viewport[7],viewport[8],viewport[9]);
            dirty=false;
        }

        Viewer(int position) {
            super(Gallery.this);
            counter=selectPhoto(photoCount,widthDp,index,position,widget,window,style,viewport);
            strip=new Cell[window[0]];
            FrameLayout frame = new FrameLayout(Gallery.this);
            Window w=dialog.getWindow();
            w.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
            w.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
            w.setWindowAnimations(0);
            timeline.setInterpolator(null); // Native frame math includes the timing curve.
            timeline.addUpdateListener(a -> frame(a.getAnimatedFraction(),null));
            timeline.addListener(new android.animation.AnimatorListenerAdapter() {
                @Override public void onAnimationEnd(android.animation.Animator a) {
                    if (transition==REST) return;
                    boolean close=transition==CLOSE;
                    stopMotion();
                    if (close) dialog.dismiss();
                }
            });
            motion[OPEN_AMOUNT]=1;
            frame.addView(this);
            frame.addView(status);
            frame.addView(controls);
            Mini.insets(dialog.getWindow(), controls, false);
            addControl(arrow(false, GLASS, widget ? "Back to Home" : "Back to Gallery",
                this::closePhoto), Gravity.TOP | Gravity.START);
            zoom = button("2×", GLASS, () -> magnify(TOGGLE,getWidth() / 2f,getHeight() / 2f,0));
            addControl(zoom, Gravity.TOP | Gravity.END);
            LinearLayout heading = Mini.column(Gallery.this);
            heading.setBackground(rounded(HEADING));
            heading.setPadding(dp(18), dp(6), dp(18), dp(6));
            heading.setMinimumHeight(dp(48));
            heading.setGravity(Gravity.CENTER);
            date.setMaxLines(1);
            date.setEllipsize(android.text.TextUtils.TruncateAt.END);
            count.setAccessibilityLiveRegion(ACCESSIBILITY_LIVE_REGION_POLITE);
            heading.addView(date);
            heading.addView(count);
            addControl(heading, Gravity.TOP | Gravity.CENTER_HORIZONTAL);
            if (window[NAV]!=0) {
                LinearLayout nav = new LinearLayout(Gallery.this);
                nav.setGravity(Gravity.CENTER);
                nav.setBackground(rounded(GLASS));
                nav.setMinimumHeight(dp(54));
                previous = arrow(false, CLEAR_SHAPE, "Previous photo", () -> go(window[BACK_TARGET]));
                next = arrow(true, CLEAR_SHAPE, "Next photo", () -> go(window[NEXT_TARGET]));
                nav.addView(previous,dp(48),dp(48));
                for (int i = 0; i < strip.length; i++) {
                    final int slot = i;
                    Cell cell = strip[i] = new Cell();
                    cell.setBackground(rounded(THUMB));
                    cell.setClipToOutline(true);
                    cell.setOnClickListener(v -> go(window[6+slot]));
                    // Shrink thumbnails inside the inset-safe width before clipping either arrow.
                    nav.addView(cell, new LinearLayout.LayoutParams(dp(36),dp(36),1));
                }
                nav.addView(next,dp(48),dp(48));
                addControl(nav, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
            } else previous=next=null;
            dialog.setContentView(frame);
            dialog.setOnDismissListener(d -> {
                stopMotion();
                controls.animate().cancel();
                if (pending != null) worker.removeCallbacks(pending);
                bitmap = null;
                for (Cell cell : strip) cell.clear();
                if (viewer != this) return;
                viewer = null;
                if (widget) {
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
                    magnify(TOGGLE,e.getX(),e.getY(),0);
                    return true;
                }
                @Override public boolean onScroll(MotionEvent a, MotionEvent b, float dx, float dy) {
                    if (viewport[0]>1) {
                        event(PAN,dx,dy,b.getPointerCount());
                        invalidate();
                    } else if (!widget && motionEnabled && b.getPointerCount()==1) drag(b);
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
            if (!dialog.isShowing() || transition==CLOSE) return;
            boolean hide=hiding=!hiding;
            controls.setVisibility(layout[SHOWN]);
            SpringMotion.fade(controls,hide ? 0 : 1,155,() -> {
                if (hiding) controls.setVisibility(layout[HIDDEN]);
            });
            Window w = dialog.getWindow();
            if (layout[INSETS]!=0) {
                WindowInsetsController bars = w.getInsetsController();
                if (bars == null) return;
                bars.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                if (hide) bars.hide(WindowInsets.Type.systemBars());
                else bars.show(WindowInsets.Type.systemBars());
            } else {
                w.getDecorView().setSystemUiVisibility(layout[hide ? IMMERSIVE : BARS]);
            }
        }

        void go(int i) {
            if (viewer!=this || transition==CLOSE) return;
            String title=selectPhoto(photoCount,widthDp,index,i,widget,window,style,viewport);
            if (title==null) return;
            int direction=i>index ? 1 : -1;
            Bitmap outgoing=lowMemory ? thumbnail(index) : bitmap;
            if (transition!=DRAG) stopMotion();
            counter=title;
            display(i);
            if (motionEnabled && outgoing!=null) {
                bindNeighbor(outgoing);
                animateTo(SLIDE,direction);
            } else stopMotion();
            // The opaque viewer covers the grid while it scrolls into position.
            if (!widget && (i<grid.getFirstVisiblePosition() || i>grid.getLastVisiblePosition()))
                grid.setSelection(i);
        }

        void display(int i) {
            if (pending != null) worker.removeCallbacks(pending);
            boolean movingStrip=motionEnabled && index>=0;
            index = i;
            dirty=true;
            int item = row(i);
            long taken = widget ? 0 : library.dates[item];
            date.setText(taken > 0 ? DateUtils.formatDateTime(Gallery.this, taken,
                DateUtils.FORMAT_SHOW_DATE | DateUtils.FORMAT_SHOW_YEAR | DateUtils.FORMAT_ABBREV_MONTH) : "");
            date.setVisibility(taken > 0 ? VISIBLE : GONE);
            count.setText(counter);
            if (window[NAV]!=0) {
                previous.setVisibility(window[2]!=0 ? VISIBLE : INVISIBLE);
                next.setVisibility(window[3]!=0 ? VISIBLE : INVISIBLE);
            }
            zoom.setText("2×");
            bitmap = widget ? null : thumbs.get(library.ids[item]);
            status.setText(bitmap == null ? "Loading…" : "");
            invalidate();
            pending = load(item, false, b -> {
                if (viewer != this || index != i || transition==CLOSE) return;
                bitmap = b;
                dirty=true;
                status.setText(b == null ? "Photo unavailable" : "");
                invalidate();
            });
            for (int at=CHANGES;at<window[END];at++) {
                int j=window[at];
                Cell cell=strip[j];
                int position=window[6+j];
                cell.bind(row(position),position);
                cell.setSelected(window[5]==j);
                if (movingStrip) cell.animate().alpha(style[j]).scaleX(style[5+j]).scaleY(style[5+j])
                    .setDuration(180).setInterpolator(SpringMotion.TIMING).start();
                else {
                    cell.setAlpha(style[j]);
                    cell.setScaleX(style[5+j]);
                    cell.setScaleY(style[5+j]);
                }
            }
        }

        @Override public boolean onTouchEvent(MotionEvent e) {
            if (transition==CLOSE) return true;
            if (e.getActionMasked()==MotionEvent.ACTION_DOWN && transition!=REST) stopMotion();
            scale.onTouchEvent(e);
            taps.onTouchEvent(e);
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    event(DOWN,e.getX(),e.getY(),0);
                    break;
                case MotionEvent.ACTION_CANCEL:
                case MotionEvent.ACTION_POINTER_DOWN:
                    event(CANCEL,0,0,0);
                    if (transition==DRAG) {
                        if (e.getActionMasked()==MotionEvent.ACTION_CANCEL) animateTo(RETURN,0);
                        else stopMotion();
                    }
                    break;
                case MotionEvent.ACTION_UP:
                    int target=releasePhoto(viewport,e.getX(),e.getY(),dp(48),getWidth(),getHeight(),
                        index,photoCount,axis,transition==DRAG,widget);
                    if (target==DISMISS) closePhoto();
                    else if (target>=0) go(target);
                    else if (target==SNAP_BACK) animateTo(RETURN,0);
                    break;
            }
            return true;
        }

        private int event(int action,float x,float y,float value) {
            int result=Mini.photoGesture(viewport,action,x,y,value,getWidth(),getHeight(),index);
            if (result==-2) dirty=true;
            return result;
        }

        private void magnify(int action,float fx,float fy,float scale) {
            if (bitmap == null || transition==CLOSE) return;
            if (transition!=REST) stopMotion();
            boolean animate=motionEnabled && action==TOGGLE && isLaidOut();
            if (animate) {
                resolveBounds();
                System.arraycopy(motion,0,motion,TILE_RECT,4);
            }
            boolean enlarged=viewport[0]>1;
            event(action,fx,fy,scale);
            if (enlarged!=(viewport[0]>1)) zoom.setText(enlarged ? "2×" : "Fit");
            if (animate) animateTo(ZOOM,0);
            else invalidate();
        }

        @Override protected void onSizeChanged(int w,int h,int oldW,int oldH) {
            dirty=true;
            if (neighbor!=null) bindNeighbor(neighbor);
            if (opening && w>0 && h>0) {
                opening=false;
                animateTo(OPEN,0);
            }
        }

        @Override protected void onDraw(Canvas c) {
            if (transition==REST) {
                c.drawColor(Color.BLACK);
                if (bitmap!=null) {
                    resolveBounds();
                    c.drawBitmap(bitmap,null,bounds,paint);
                }
                return;
            }
            if (dirty && bitmap!=null) {
                resolveBounds();
                photoFrame(motion,transition,fraction,getWidth(),getHeight());
            }
            c.drawColor((int)motion[DIM_ALPHA]<<24);
            if (bitmap!=null) {
                int save=c.save();
                c.clipRect(motion[CLIP],motion[CLIP+1],motion[CLIP+2],motion[CLIP+3]);
                moving.set(motion[DRAW_RECT],motion[DRAW_RECT+1],motion[DRAW_RECT+2],motion[DRAW_RECT+3]);
                c.drawBitmap(bitmap,null,moving,paint);
                c.restoreToCount(save);
            }
            if (neighbor!=null && motion[X]!=0) {
                neighborBounds.set(motion[SIDE],motion[SIDE+1],motion[SIDE+2],motion[SIDE+3]);
                c.drawBitmap(neighbor,null,neighborBounds,paint);
            }
        }
    }
}
