// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import static org.glassyass.launcher.Home.Item;

import android.animation.ValueAnimator;
import android.app.Dialog;
import android.content.ClipData;
import android.graphics.RectF;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.text.InputFilter;
import android.text.InputType;
import android.text.TextUtils;
import android.util.TypedValue;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.view.*;
import android.view.animation.DecelerateInterpolator;
import android.view.animation.Interpolator;
import android.view.animation.PathInterpolator;
import android.view.animation.OvershootInterpolator;
import android.widget.*;
import java.nio.ByteBuffer;
import java.util.*;

// A bounded set of pages keeps large game folders from constructing an
// Android view for every installed game. The data always lives in Home.
final class FolderPages extends HorizontalScrollView {
    private final Home h;
    private final Item folder;
    private final LinearLayout strip, dots;
    private final int columns, rows, pageSize, pages, width, height, dotCount;
    private final boolean editable;
    private int current = -1;
    private final Swipe pager;
    private final LinearLayout box, panel;
    private final TextView name, exit;
    private EditText editor;
    private static final Set<Item> shownDots = Collections.newSetFromMap(new WeakHashMap<>());
    private int selectedDot = -1;
    private final GradientDrawable glass;
    private final Dialog window;
    private final RectF source;
    private ValueAnimator settle;
    private int scrollTarget;
    private boolean closing;
    // Protocol shared with native/folder.h. The reusable output holds one
    // effect or four offsets/timing words for each of three 4x4 pages.
    private static final int MOVE = 1, EXIT = 2, ALARM = 3, DROP = 4, END = 5;
    private static final int RESET_TIMER = 1, SCROLL = 2, HINT = 4, PREVIEW = 8,
        COLLAPSE = 16, ACCEPT = 32, COMMIT = 64;
    private static native int stateBytes();
    private static native void configure(ByteBuffer state, int[] out, int count, boolean wide,
        int room, int available, int cellWidth, int cellHeight, int pad, int minRow,
        int minHeight, int dotMargin, int pitch);
    private static native int firstDot(ByteBuffer state, int page);
    private static native void startNativeDrag(ByteBuffer state, int count, int page, int origin);
    private static native int step(ByteBuffer state, int[] out, int event, float x, float y,
        int dot, boolean inside, boolean strip);
    private static native void moves(ByteBuffer state, int[] out, int current, int origin,
        int gap, int target, boolean animate, boolean reduced);
    private final ByteBuffer state = ByteBuffer.allocateDirect(stateBytes());
    private final int[] scratch = new int[3 * 16 * 4];
    private int dragFrom = -1, gap;
    private float dragX, dragY;
    private boolean collapsed;
    private Item dragged;
    private ArrayList<Item> original;
    private final Runnable alarm = this::onAlarm;

    private void showGap(int target, boolean animate) {
        if (dragFrom < 0)
            return;
        moves(state, scratch, current, dragFrom, gap, target, animate, h.reduced);
        int first = Math.max(0, current - 1), last = Math.min(pages - 1, current + 1);
        for (int page = first; page <= last; page++) {
            LinearLayout stack = (LinearLayout) strip.getChildAt(page);
            for (int y = 0; y < stack.getChildCount(); y++) {
                LinearLayout row = (LinearLayout) stack.getChildAt(y);
                for (int x = 0; x < columns; x++) {
                    View cell = row.getChildAt(x);
                    int rank = page * pageSize + y * columns + x;
                    cell.setAlpha(rank == dragFrom && target >= 0 ? 0 : 1);
                    int offset = (rank - first * pageSize) * 4;
                    int delay = scratch[offset + 3];
                    if (delay == -2)
                        continue;
                    int dx = scratch[offset] * cell.getWidth() + scratch[offset + 2] * width;
                    int dy = scratch[offset + 1] * cell.getHeight();
                    cell.animate().cancel();
                    if (delay >= 0) {
                        cell.animate()
                            .translationX(dx)
                            .translationY(dy)
                            .setStartDelay(delay)
                            .setDuration(230)
                            .start();
                    } else {
                        cell.setTranslationX(dx);
                        cell.setTranslationY(dy);
                    }
                }
            }
        }
        gap = target;
    }

    static void show(Home h, Item folder) {
        new FolderPages(h, folder, 0);
    }
    static void show(Home h, Item folder, Runnable back) {
        new FolderPages(h, folder, 0);
        h.popup.setOnCancelListener(d -> {
            if (!h.isFinishing() && h.popup == d)
                back.run();
        });
    }
    private FolderPages(Home home, Item group, int initial) {
        super(home);
        h = home;
        folder = group;
        pager = new Swipe(home);
        editable = h.items.contains(folder);
        setHorizontalScrollBarEnabled(false);
        setOverScrollMode(OVER_SCROLL_NEVER);
        setLayoutDirection(LAYOUT_DIRECTION_LTR);
        int room = h.surface.getHeight() - h.surface.top - h.surface.bottom - h.dp(122);
        android.content.res.Configuration config = h.getResources().getConfiguration();
        boolean spread = config.orientation == android.content.res.Configuration.ORIENTATION_LANDSCAPE
            || (config.smallestScreenWidthDp >= 600
                && h.getPackageManager().hasSystemFeature("android.hardware.sensor.hinge_angle"));
        boolean wide = !spread && (config.smallestScreenWidthDp >= 500 || config.screenWidthDp >= 600);
        configure(state, scratch, folder.members.size(), wide, room,
            h.surface.getWidth() - h.surface.left - h.surface.right - h.dp(24),
            h.surface.cellWidth, h.surface.cellHeight, h.dp(8), h.dp(56), h.dp(64), h.dp(12), h.dp(9));
        columns = scratch[0];
        rows = scratch[1];
        pageSize = scratch[2];
        pages = scratch[3];
        width = scratch[4];
        height = scratch[5];
        dotCount = scratch[6];
        box = editable ? new FolderBox() : h.column();
        box.setClipChildren(false);
        box.setGravity(Gravity.CENTER_HORIZONTAL);
        name = h.title(folder.name, 34);
        name.setTypeface(h.art.font);
        name.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 34);
        name.setTextColor(0xffffffff);
        name.setSingleLine();
        name.setEllipsize(TextUtils.TruncateAt.END);
        name.setGravity(Gravity.CENTER);
        name.setPadding(h.dp(12), h.dp(4), h.dp(12), h.dp(4));
        if (editable) {
            name.setContentDescription(folder.name + ", rename folder");
            name.setOnClickListener(v -> beginRename());
            name.setOnLongClickListener(v -> {
                if (dragged == null && !closing && v.isAttachedToWindow())
                    h.menu(folder);
                return true;
            });
        }
        box.addView(name, width, -2);
        panel = h.column();
        glass = GlassPane.folderPanel(h, panel, 0xa73a3a41, h.dp(30), .2f);
        glass.setStroke(Math.max(1, h.dp(.5f)), 0x40ffffff);
        panel.setBackground(glass);
        panel.setClipToOutline(true);
        panel.setPadding(0, h.dp(16), 0, h.dp(pages > 1 ? 5 : 10));
        box.addView(panel, width, -2);
        strip = new LinearLayout(h);
        addView(strip, new FrameLayout.LayoutParams(width * pages, height));
        for (int i = 0; i < pages; i++) strip.addView(h.column(), width, height);
        if (folder.members.isEmpty()) {
            TextView empty = h.title("No games installed", 16);
            empty.setGravity(Gravity.CENTER);
            panel.addView(empty, width, height);
        } else
            panel.addView(this, width, height);
        dots = new LinearLayout(h);
        dots.setGravity(Gravity.CENTER);
        dots.setLayoutDirection(LAYOUT_DIRECTION_LTR);
        if (pages > 1) {
            LinearLayout.LayoutParams footer = new LinearLayout.LayoutParams(width, h.dp(12));
            footer.topMargin = h.dp(5);
            panel.addView(dots, footer);
        }
        changePage(Math.min(initial, pages - 1));
        exit = h.title("Drag here to move to Home", 13);
        exit.setGravity(Gravity.CENTER);
        exit.setVisibility(INVISIBLE);
        if (editable)
            box.addView(exit, -1, h.dp(36));
        boolean editFolder = editable && h.panels.editing();
        h.sheet(box, false, null, true);
        if (editFolder)
            h.edit(true);
        window = h.popup;
        ViewGroup root = (ViewGroup) box.getParent();
        // A stable full-window receiver survives page recycling and visual exit.
        if (editable) {
            box.getLayoutParams().height = ViewGroup.LayoutParams.MATCH_PARENT;
            box.requestLayout();
            root.setOnDragListener(this::handleDrag);
        }
        source = h.surface.source(group);
        if (editable && source != null && !source.isEmpty() && !h.reduced && initial == 0) {
            window.getWindow().setWindowAnimations(0);
            panel.setAlpha(0);
            name.setAlpha(0);
            panel.post(() -> {
                if (h.popup == window && panel.isAttachedToWindow() && !closing)
                    animateFolder(true);
            });
        }
        if (editable) {
            if (Build.VERSION.SDK_INT >= 33)
                window.getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                    android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::closeFolder);
            window.setOnKeyListener((dialog, key, event) -> {
                if (key != KeyEvent.KEYCODE_BACK)
                    return false;
                if (event.getAction() == KeyEvent.ACTION_UP && !event.isCanceled())
                    closeFolder();
                return true;
            });
            root.setOnClickListener(v -> closeFolder());
            box.setOnClickListener(v -> closeFolder());
            panel.setClickable(true);
        }
    }
    // The folder itself is centered. The name occupies the space above
    // it, and the drag-out strip must not displace either one.
    private final class FolderBox extends LinearLayout {
        FolderBox() {
            super(FolderPages.this.h);
            setOrientation(VERTICAL);
        }
        @Override
        protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
            super.onLayout(changed, left, top, right, bottom);
            View title = editor != null ? editor : name;
            int available = getHeight() - panel.getHeight() - exit.getHeight();
            int center = (getRootView().getHeight() - panel.getHeight()) / 2 - top;
            int panelY = Math.max(title.getHeight(), Math.min(available, center));
            int titleY = Math.max(0, Math.min(panelY - title.getHeight(), (panelY - top) / 2));
            title.offsetTopAndBottom(titleY - title.getTop());
            panel.offsetTopAndBottom(panelY - panel.getTop());
            exit.offsetTopAndBottom(panel.getBottom() - exit.getTop());
        }
        @Override
        public boolean dispatchTouchEvent(MotionEvent event) {
            if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
                View title = editor != null ? editor : name;
                float x = event.getX(), y = event.getY();
                boolean onTitle = x >= title.getLeft() && x < title.getRight()
                    && y >= title.getTop() && y < title.getBottom();
                if (!onTitle && (editor != null || x < panel.getLeft() || x >= panel.getRight()
                        || y < panel.getTop() || y >= panel.getBottom())) {
                    closeFolder();
                    return true;
                }
            }
            return super.dispatchTouchEvent(event);
        }
    }
    private void beginRename() {
        if (dragged != null || closing || editor != null || h.popup != window)
            return;
        EditText field = new EditText(h) {
            @Override
            public boolean onKeyPreIme(int keyCode, KeyEvent event) {
                if (keyCode == KeyEvent.KEYCODE_BACK && event.getAction() == KeyEvent.ACTION_UP
                    && !event.isCanceled() && editor == this) {
                    finishRename();
                    return true;
                }
                return super.onKeyPreIme(keyCode, event);
            }
            @Override
            public boolean onDragEvent(DragEvent event) {
                return false;
            }
        };
        editor = field;
        field.setSingleLine();
        field.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        field.setImeOptions(EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        field.setTypeface(h.art.font);
        field.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 34);
        field.setTextColor(0xffffffff);
        field.setGravity(Gravity.CENTER);
        field.setBackground(h.rounded(0xb93f3f3f, 16));
        field.setPadding(h.dp(12), h.dp(4), h.dp(12), h.dp(4));
        field.setText(folder.name);
        field.setFilters(new InputFilter[] {new InputFilter.LengthFilter(30)});
        field.setSelectAllOnFocus(true);
        field.setOnEditorActionListener((v, action, key) -> {
            if (action != EditorInfo.IME_ACTION_DONE
                && (key == null || key.getKeyCode() != KeyEvent.KEYCODE_ENTER))
                return false;
            finishRename();
            return true;
        });
        name.setVisibility(GONE);
        box.addView(field, 0, new LinearLayout.LayoutParams(width, name.getHeight()));
        field.requestFocus();
        field.selectAll();
        field.post(() -> {
            if (editor == field && h.popup == window && field.isAttachedToWindow())
                h.getSystemService(InputMethodManager.class)
                    .showSoftInput(field, InputMethodManager.SHOW_IMPLICIT);
        });
    }
    private void finishRename() {
        EditText field = editor;
        if (field == null)
            return;
        editor = null;
        h.getSystemService(InputMethodManager.class).hideSoftInputFromWindow(field.getWindowToken(), 0);
        box.removeView(field);
        name.setVisibility(VISIBLE);
        String value = field.getText().toString().trim();
        if (value.isEmpty() || value.equals(folder.name) || h.popup != window || dragged != null
            || !h.items.contains(folder))
            return;
        folder.name = value;
        folder.filter = Home.fold(value);
        name.setText(value);
        name.setContentDescription(value + ", rename folder");
        setContentDescription(value + ", page " + (current + 1) + " of " + pages);
        h.save();
    }
    private void closeFolder() {
        if (editor != null) {
            finishRename();
            return;
        }
        if (!closing && dragged == null && h.popup == window) {
            closing = true;
            animateFolder(false);
        }
    }
    private void animateFolder(boolean open) {
        if (panel.getWidth() == 0 || panel.getHeight() == 0 || h.reduced || source == null
            || source.isEmpty()) {
            panel.setAlpha(open ? 1 : 0);
            name.setAlpha(open ? 1 : 0);
            if (closing && h.popup == window)
                window.dismiss();
            return;
        }
        if (!open && settle != null && settle.isRunning()) {
            settle.cancel();
            display(current * width);
        }
        int[] pos = new int[2];
        h.surface.getLocationOnScreen(pos);
        float originX = source.left + pos[0], originY = source.top + pos[1];
        panel.getLocationOnScreen(pos);
        float x = originX - pos[0] + panel.getTranslationX();
        float y = originY - pos[1] + panel.getTranslationY();
        float sx = source.width() / panel.getWidth(), sy = source.height() / panel.getHeight();
        // Re-entering during an unfinished exit must keep the current transform.
        boolean reset = open && panel.getAlpha() == 0;
        panel.animate().cancel();
        panel.setPivotX(0);
        panel.setPivotY(0);
        if (reset) {
            panel.setTranslationX(x);
            panel.setTranslationY(y);
            panel.setScaleX(sx);
            panel.setScaleY(sy);
            panel.setAlpha(1);
        }
        // Convert the Home miniature centers to local coordinates before the
        // parent scale is applied. This keeps the miniatures square at rest.
        LinearLayout stack = (LinearLayout) strip.getChildAt(current);
        float unit = h.surface.folderUnit(1), mini = (1 - .2f * unit) / 3, pitch = mini + .025f * unit;
        float initial = name.getAlpha();
        Interpolator curve = new PathInterpolator(.2f, 0, 0, 1);
        for (int row = 0; row < stack.getChildCount(); row++) {
            LinearLayout line = (LinearLayout) stack.getChildAt(row);
            for (int col = 0; col < columns; col++) {
                LinearLayout cell = (LinearLayout) line.getChildAt(col);
                View tile = cell.getChildAt(0);
                if (tile == null || tile.getWidth() == 0)
                    continue;
                fade(cell.getChildAt(1), open, reset, curve);
                int i = row * columns + col;
                if (i >= 9) {
                    fade(tile, open, reset, curve);
                    continue;
                }
                float cx = (.075f * unit + mini / 2 + (i % 3) * pitch) * panel.getWidth();
                float cy = (.075f * unit + mini / 2 + (i / 3) * pitch) * panel.getHeight();
                float dx = cx - cell.getLeft() - tile.getLeft() - tile.getWidth() / 2f;
                float dy = cy - getTop() - line.getTop() - tile.getTop() - tile.getHeight() / 2f;
                float scaleX = mini * panel.getWidth() / tile.getWidth();
                float scaleY = mini * panel.getHeight() / tile.getHeight();
                tile.animate().cancel();
                if (reset) {
                    tile.setTranslationX(dx);
                    tile.setTranslationY(dy);
                    tile.setScaleX(scaleX);
                    tile.setScaleY(scaleY);
                }
                tile.animate()
                    .translationX(open ? 0 : dx)
                    .translationY(open ? 0 : dy)
                    .scaleX(open ? 1 : scaleX)
                    .scaleY(open ? 1 : scaleY)
                    .setStartDelay(30)
                    .setDuration(350)
                    .setInterpolator(curve)
                    .start();
            }
        }
        fade(name, open, reset, curve);
        if (pages > 1) {
            fade(dots, open, reset, curve);
            if (open && shownDots.add(folder)) {
                // The first multi-page expansion finishes before the dots pop in.
                Interpolator bounce = new OvershootInterpolator(4.9f);
                for (int i = 0; i < dots.getChildCount(); i++) {
                    FrameLayout hit = (FrameLayout) dots.getChildAt(i);
                    View dot = hit.getChildAt(0);
                    dot.setScaleX(0);
                    dot.setScaleY(0);
                    dot.animate().scaleX(1).scaleY(1).setDuration(400)
                        .setStartDelay(30 + 350 + 300 + 150L * i).setInterpolator(bounce).start();
                }
            }
        }
        float small = panel.getWidth() * .25f, large = h.dp(30);
        if (reset)
            glass.setCornerRadius(small);
        panel.animate()
            .translationX(open ? 0 : x)
            .translationY(open ? 0 : y)
            .scaleX(open ? 1 : sx)
            .scaleY(open ? 1 : sy)
            .setStartDelay(30)
            .setDuration(350)
            .setInterpolator(curve)
            .setUpdateListener(a -> {
                float t = initial + ((open ? 1 : 0) - initial) * a.getAnimatedFraction();
                glass.setCornerRadius(small + (large - small) * t);
                panel.invalidateOutline();
            })
            .withEndAction(() -> {
                if (!open && closing && h.popup == window && dragged == null)
                    window.dismiss();
                else if (!open && collapsed)
                    panel.setAlpha(0);
            })
            .start();
    }
    private void fade(View view, boolean open, boolean reset, Interpolator curve) {
        view.animate().cancel();
        if (reset)
            view.setAlpha(0);
        view.animate().alpha(open ? 1 : 0).setStartDelay(30).setDuration(350).setInterpolator(curve).start();
    }
    static void takeOut(Home h, Item folder, Item item) {
        int index = h.items.indexOf(folder);
        if (index < 0 || !folder.members.remove(item))
            return;
        if (folder.members.isEmpty()) {
            h.items.set(index, item);
        } else {
            if (folder.members.size() == 1)
                h.items.set(index, folder.members.get(0));
            h.items.add(Math.max(index + 1, Math.min(h.items.size(), h.surface.dockCount)), item);
        }
        h.save();
        h.close();
        h.surface.locate(h.items.indexOf(item));
    }
    private void startDrag(View cell, View tile, Item item) {
        if (closing || editor != null || dragged != null || h.popup != window || !cell.isAttachedToWindow())
            return;
        if (editable && h.items.contains(folder) && folder.members.contains(item)) {
            dragged = item;
            if (cell.startDragAndDrop(ClipData.newPlainText("App", ""), new DragShadowBuilder(tile), item, 0))
                return;
            dragged = null;
        }
        h.menu(item);
    }
    private boolean handleDrag(View root, DragEvent event) {
        if (dragged == null || event.getLocalState() != dragged)
            return false;
        switch (event.getAction()) {
            case DragEvent.ACTION_DRAG_STARTED:
                original = new ArrayList<>(folder.members);
                dragFrom = gap = original.indexOf(dragged);
                startNativeDrag(state, original.size(), current, dragFrom);
                exit.setVisibility(VISIBLE);
                showGap(gap, false);
                break;
            case DragEvent.ACTION_DRAG_LOCATION:
            case DragEvent.ACTION_DROP:
                dragX = event.getX() - box.getLeft() - panel.getLeft();
                dragY = event.getY() - box.getTop() - panel.getTop();
                boolean drop = event.getAction() == DragEvent.ACTION_DROP;
                float x = event.getX() - box.getLeft(), y = event.getY() - box.getTop();
                boolean onStrip = drop && x >= exit.getLeft() && x < exit.getRight()
                    && y >= exit.getTop() && y < exit.getBottom();
                int actions = advance(drop ? DROP : MOVE, onStrip);
                return !drop || (actions & ACCEPT) != 0;
            case DragEvent.ACTION_DRAG_EXITED:
                advance(EXIT, false);
                break;
            case DragEvent.ACTION_DRAG_ENDED:
                endDrag(!event.getResult());
                break;
        }
        return true;
    }
    private int dotAt() {
        if (pages < 2 || dragY < dots.getTop() || dragY >= dots.getBottom())
            return -1;
        for (int i = 0; i < dots.getChildCount(); i++) {
            View dot = dots.getChildAt(i);
            if (dragX >= dot.getLeft() && dragX < dot.getRight())
                return (Integer) dot.getTag();
        }
        return -1;
    }
    private void onAlarm() {
        if (dragged != null && h.popup == window && isAttachedToWindow())
            advance(ALARM, false);
    }
    private int advance(int event, boolean onStrip) {
        boolean inside = dragX >= 0 && dragX < width && dragY >= name.getTop() - panel.getTop()
            && dragY < panel.getHeight();
        int actions = step(state, scratch, event, dragX, dragY - getTop(),
            inside ? dotAt() : -1, inside, onStrip);
        if (actions == 0)
            return 0;
        // Copy before scrolling, which may synchronously change the visible pages.
        int delay = scratch[0], pixel = scratch[1], rank = scratch[2];
        if ((actions & RESET_TIMER) != 0)
            removeCallbacks(alarm);
        if ((actions & SCROLL) != 0)
            scrollToTarget(pixel, 750, 2.5f);
        if ((actions & HINT) != 0 && !h.reduced)
            scrollToTarget(pixel, delay, 1);
        if ((actions & PREVIEW) != 0)
            showGap(rank, true);
        if ((actions & COLLAPSE) != 0) {
            collapsed = true;
            exit.setText("Release to move to Home");
            showGap(dragFrom, false);
            animateFolder(false);
        }
        if (delay > 0)
            postDelayed(alarm, delay);
        if ((actions & COMMIT) != 0)
            postDrop(rank);
        return actions;
    }
    private void endDrag(boolean restore) {
        advance(END, false);
        showGap(-1, false);
        dragFrom = -1;
        dragged = null;
        original = null;
        exit.setVisibility(INVISIBLE);
        if (collapsed) {
            collapsed = false;
            exit.setText("Drag here to move to Home");
            if (restore && isAttachedToWindow() && h.popup == window && !h.isFinishing())
                animateFolder(true);
        }
    }
    private void postDrop(int index) {
        // WindowManager must receive the result before the target can be
        // dismissed. Capture the order now, since DRAG_ENDED may run first.
        Item item = dragged;
        ArrayList<Item> order = original;
        post(() -> {
            if (!isAttachedToWindow() || h.isFinishing() || h.popup != window)
                return;
            if (dragged == item)
                endDrag(false);
            if (!h.items.contains(folder) || !folder.members.equals(order)) {
                window.dismiss();
                return;
            }
            finishDrop(item, index);
        });
    }
    private void finishDrop(Item item, int index) {
        if (!h.items.contains(folder) || !folder.members.contains(item))
            return;
        if (index < 0) {
            takeOut(h, folder, item);
            return;
        }
        if (index >= folder.members.size())
            return;
        if (index == folder.members.indexOf(item)) {
            h.menu(item);
            return;
        }
        folder.members.remove(item);
        folder.members.add(index, item);
        h.save();
        if (settle != null)
            settle.cancel();
        for (int i = 0; i < pages; i++) ((LinearLayout) strip.getChildAt(i)).removeAllViews();
        current = -1;
        changePage(index / pageSize);
        display(current * width);
    }
    private void fill(int page) {
        LinearLayout stack = (LinearLayout) strip.getChildAt(page);
        if (stack.getChildCount() != 0)
            return;
        // During reorder a preview can move to a different row. Clip only
        // at the scrolling viewport so a cell cannot hide a displaced tile.
        stack.setClipChildren(false);
        int side = Math.max(1,
            Math.min(h.surface.iconSize,
                Math.min((width - 2 * h.dp(8)) / columns - h.dp(4), height / rows - h.dp(22))));
        for (int y = 0; y < rows; y++) {
            LinearLayout row = new LinearLayout(h);
            row.setClipChildren(false);
            row.setClipToPadding(false);
            row.setPadding(h.dp(8), 0, h.dp(8), 0);
            row.setLayoutDirection(LAYOUT_DIRECTION_LTR);
            stack.addView(row, new LinearLayout.LayoutParams(-1, 0, 1));
            for (int x = 0; x < columns; x++) {
                int index = page * pageSize + y * columns + x;
                LinearLayout cell = editable ? new FolderCell(index) : h.column();
                cell.setClipChildren(false);
                row.addView(cell, new LinearLayout.LayoutParams(0, -1, 1));
                if (index >= folder.members.size())
                    continue;
                Item item = folder.members.get(index);
                cell.setGravity(Gravity.CENTER);
                Home.Tile tile = h.new Tile();
                tile.item = item;
                cell.addView(tile, side, side);
                TextView text = h.title(item.name, 13);
                text.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 13);
                text.setIncludeFontPadding(false);
                if (!h.labels) {
                    text.setVisibility(INVISIBLE);
                    cell.setContentDescription(item.name);
                }
                text.setSingleLine();
                text.setEllipsize(TextUtils.TruncateAt.END);
                text.setGravity(Gravity.CENTER);
                text.setPadding(h.dp(1), h.dp(5), h.dp(1), 0);
                cell.addView(text, -1, -2);
                cell.setOnClickListener(v -> {
                    if (dragged != null || closing || editor != null || h.popup != window
                        || (editable && h.panels.editing()))
                        return;
                    h.close();
                    h.launch(item);
                });
                if (editable) {
                    cell.setHapticFeedbackEnabled(false);
                    cell.setOnTouchListener(new Hold());
                }
                cell.setOnLongClickListener(v -> {
                    startDrag(v, tile, item);
                    return true;
                });
            }
        }
    }
    private final class FolderCell extends LinearLayout {
        private final int index;
        private boolean badgeDown;
        private float badgeY(View icon) {
            // Keep the first row inside the folder's scrolling clip.
            return Math.max(.23f * icon.getWidth(), icon.getY());
        }
        private boolean overBadge(MotionEvent e) {
            View icon = getChildAt(0);
            if (icon == null || !h.panels.editing() || closing || dragged != null || editor != null)
                return false;
            float dx = e.getX() - icon.getX(), dy = e.getY() - badgeY(icon);
            float reach = .235f * icon.getWidth();
            return dx * dx + dy * dy <= reach * reach;
        }
        @Override public boolean dispatchTouchEvent(MotionEvent e) {
            int action = e.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN)
                badgeDown = overBadge(e);
            if (!badgeDown)
                return super.dispatchTouchEvent(e);
            if (action == MotionEvent.ACTION_UP && overBadge(e) && h.popup == window
                    && h.items.contains(folder) && index < folder.members.size()) {
                badgeDown = false;
                h.catalog.removeFromHome(folder.members.get(index));
            }
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL)
                badgeDown = false;
            return true;
        }
        FolderCell(int index) {
            super(FolderPages.this.h);
            this.index = index;
            setOrientation(VERTICAL);
        }
        @Override
        protected void dispatchDraw(android.graphics.Canvas canvas) {
            long elapsed = h.panels.editElapsed();
            boolean moving = elapsed >= 0 && index != dragFrom && !closing && !collapsed
                && index / pageSize == current && getChildCount() != 0;
            if (moving)
                EditMotion.begin(canvas, index, 0, 0, getWidth(), getHeight(), false, elapsed);
            super.dispatchDraw(canvas);
            if (moving) {
                View icon = getChildAt(0);
                h.surface.removeBadge(canvas, icon.getX(), badgeY(icon), icon.getWidth(), elapsed);
                canvas.restore();
                postInvalidateOnAnimation();
            }
        }
    }
    private final class Hold implements OnTouchListener, Runnable {
        private final int slop = ViewConfiguration.get(h).getScaledTouchSlop();
        private View pressed;
        @Override
        public boolean onTouch(View v, MotionEvent event) {
            int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN) {
                pressed = v;
                v.postDelayed(this, 300);
            } else if (action != MotionEvent.ACTION_MOVE || event.getX() < -slop || event.getY() < -slop
                || event.getX() >= v.getWidth() + slop || event.getY() >= v.getHeight() + slop) {
                pressed = null;
                v.removeCallbacks(this);
            }
            return false;
        }
        @Override
        public void run() {
            View v = pressed;
            pressed = null;
            if (v == null || !v.isAttachedToWindow() || !v.hasWindowFocus() || pager.active || dragged != null
                || closing)
                return;
            // Cancel Android's pending click and second long press before
            // starting the private drag, including when drag startup fails.
            long now = android.os.SystemClock.uptimeMillis();
            MotionEvent cancel = MotionEvent.obtain(now, now, MotionEvent.ACTION_CANCEL, 0, 0, 0);
            v.onTouchEvent(cancel);
            cancel.recycle();
            v.performLongClick();
        }
    }
    private void changePage(int page) {
        if (page == current)
            return;
        current = page;
        for (int n = 0; n < pages; n++) {
            if (Math.abs(n - page) <= 1)
                fill(n);
            else
                ((LinearLayout) strip.getChildAt(n)).removeAllViews();
        }
        if (dragFrom >= 0)
            post(() -> showGap(gap, false));
        setContentDescription(folder.name + ", page " + (current + 1) + " of " + pages);
        if (pages <= 1)
            return;
        int pitch = Math.max(1, h.dp(9));
        int count = dotCount;
        int start = firstDot(state, page);
        if (dots.getChildCount() == count && ((Integer) dots.getChildAt(0).getTag()) == start) {
            selectDot(page);
            return;
        }
        dots.removeAllViews();
        dots.setClipChildren(false);
        selectedDot = -1;
        boolean night = (getResources().getConfiguration().uiMode
            & android.content.res.Configuration.UI_MODE_NIGHT_MASK)
            == android.content.res.Configuration.UI_MODE_NIGHT_YES;
        for (int i = start; i < start + count; i++) {
            int target = i;
            FrameLayout hit = new FrameLayout(h);
            View dot = new View(h);
            dot.setBackground(h.rounded(night ? 0xffffffff : 0xff000000, 4));
            hit.setClipChildren(false);
            hit.addView(dot, new FrameLayout.LayoutParams(h.dp(6), h.dp(6), Gravity.CENTER));
            hit.setContentDescription("Page " + (i + 1));
            hit.setOnClickListener(v -> go(target));
            hit.setTag(target);
            dots.addView(hit, pitch, -1);
        }
        selectDot(page);
    }
    private void selectDot(int page) {
        if (page == selectedDot)
            return;
        selectedDot = page;
        for (int i = 0; i < dots.getChildCount(); i++) {
            View hit = dots.getChildAt(i);
            boolean selected = ((Integer) hit.getTag()) == page;
            hit.setSelected(selected);
            hit.setAlpha(selected ? 1f : .5f);
        }
    }
    // HorizontalScrollView clamps scrollTo at either end. Translate the
    // content by the remaining native rubber-band offset at those edges.
    private int shown() {
        return getScrollX() - Math.round(strip.getTranslationX());
    }
    private void display(int pos) {
        scrollTo(pos, 0);
        strip.setTranslationX(h.reduced || pages == 1 ? 0 : getScrollX() - pos);
    }
    private void go(int page) {
        go(page, 750);
    }
    private void go(int page, int ms) {
        scrollToTarget(Math.max(0, Math.min(pages - 1, page)) * width, ms, 2.5f);
    }
    private void scrollToTarget(int target, int ms, float factor) {
        if (settle != null)
            settle.cancel();
        scrollTarget = target;
        if (h.reduced || ms == 0 || target == shown()) {
            display(target);
            return;
        }
        settle = ValueAnimator.ofFloat(shown(), target);
        settle.setDuration(ms);
        settle.setInterpolator(new DecelerateInterpolator(factor));
        settle.addUpdateListener(v -> display(Math.round((Float) v.getAnimatedValue())));
        settle.start();
    }
    @Override
    protected void onScrollChanged(int x, int y, int oldX, int oldY) {
        super.onScrollChanged(x, y, oldX, oldY);
        if (width > 0) {
            changePage(Math.max(0, Math.min(pages - 1, (x + (width - 1) / 2) / width)));
            // PageIndicatorDots uses the integer part of its half-step target.
            if (pages > 1)
                selectDot(Math.min(pages - 1, x / width + (x % width > .9f * width ? 1 : 0)));
        }
    }
    @Override
    public boolean onInterceptTouchEvent(MotionEvent e) {
        return false;
    }
    @Override
    public boolean onTouchEvent(MotionEvent e) {
        return true;
    }
    @Override
    public boolean dispatchTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        if (closing)
            return true;
        if (action == MotionEvent.ACTION_DOWN) {
            boolean running = settle != null && settle.isRunning()
                && Math.abs(shown() - scrollTarget)
                    >= ViewConfiguration.get(h).getScaledPagingTouchSlop() / 3;
            if (settle != null)
                settle.cancel();
            if (!running)
                display(current * width);
            pager.begin(event, current, shown(), running);
        } else if (action == MotionEvent.ACTION_MOVE) {
            if (!pager.active && (event.getY() < 0 || event.getY() >= getHeight()
                    || event.getX() < -width / 2f || event.getX() >= 1.5f * width))
                return super.dispatchTouchEvent(event);
            boolean captured = pager.active;
            int pos = pager.move(event, width, pages, false);
            if (!captured && pager.active) {
                requestDisallowInterceptTouchEvent(true);
                MotionEvent cancel = MotionEvent.obtain(event);
                cancel.setAction(MotionEvent.ACTION_CANCEL);
                super.dispatchTouchEvent(cancel);
                cancel.recycle();
            }
            if (pager.active && pages > 1)
                display(pos);
        } else if (action == MotionEvent.ACTION_CANCEL || action == MotionEvent.ACTION_UP) {
            if (pager.active) {
                if (action == MotionEvent.ACTION_CANCEL) {
                    pager.close();
                    go(current, shown() < 0 || shown() > (pages - 1) * width ? 270 : 750);
                } else {
                    int[] release = pager.finish(event, width, pages);
                    go(release[0], release[1]);
                }
                return true;
            }
            pager.close();
        }
        return pager.active || super.dispatchTouchEvent(event);
    }
    @Override
    protected void onDetachedFromWindow() {
        removeCallbacks(alarm);
        panel.animate().cancel();
        name.animate().cancel();
        pager.close();
        if (settle != null)
            settle.cancel();
        super.onDetachedFromWindow();
    }
}
