// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import static org.glassyass.launcher.Home.Item;

import android.animation.ValueAnimator;
import android.app.Dialog;
import android.content.ClipData;
import android.graphics.Bitmap;
import android.graphics.PorterDuff;
import android.graphics.RectF;
import android.graphics.drawable.BitmapDrawable;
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
import java.util.concurrent.RejectedExecutionException;

// A bounded set of pages keeps large game folders from constructing an
// Android view for every installed game. The data always lives in Home.
final class FolderPages extends HorizontalScrollView {
    private final Home h;
    private final Item folder;
    private final LinearLayout strip, dots;
    private final int columns, pageSize, pages, width, height, dotCount, cellPad, dotPitch;
    private final boolean editable, darkPanel;
    private final float swipeLeft, swipeRight;
    private int current = -1, pagePixel, pageNumber, firstRank;
    private int dotStart = -1, stableLow, stableHigh = -1;
    private final Swipe pager;
    private final LinearLayout box, panel;
    private final TextView name, exit;
    private EditText editor;
    private static final class DotHistory {
        static final Set<Item> shown = Collections.newSetFromMap(new WeakHashMap<>());
    }
    private int selectedDot = -1;
    private final GlassPane glass;
    private BitmapDrawable backdrop;
    private final Dialog window;
    private final RectF source;
    private ValueAnimator settle;
    private Interpolator curve;
    private int scrollTarget;
    // State and one-shot effects shared with folder_window_step.
    private static final int SHOW = 0, BACK = 1, LEAVE = 2, CANCEL_DRAG = 3,
        RELEASE_DRAG = 4, ANIMATION_END = 5;
    private static final int FINISH_NAME = 1, RESTORE_LABEL = 2, EXIT_LABEL = 3;
    private static final int HIDE_PANEL = 1, SET_ALPHA = 2, EXPAND = 3, SHRINK = 4;
    private int windowState;
    private boolean closing;
    private static native void windowStep(int[] plan, int state, int event, boolean current, boolean attached,
        boolean finishing, boolean editing, boolean dragging, boolean measured, boolean source,
        boolean reduced, boolean transparent, boolean settling);
    // Protocol shared with native/folder.h. At most three 4x4 pages are resident.
    private static final int MOVE = 1, EXIT = 2, ALARM = 3, END = 5;
    private static final int RESET_TIMER = 1, SCROLL = 2, HINT = 3, PREVIEW = 4,
        COLLAPSE = 5, SCHEDULE = 6, COMMIT = 7, ACCEPT = 8;
    private static native int stateBytes();
    private static native void configure(ByteBuffer state, int[] out, int count, boolean wide,
        int room, int available, int cellWidth, int cellHeight, int pad, int minRow,
        int minHeight, int dotMargin, int pitch);
    private static native void openLayout(ByteBuffer state, int[] out, int count, float density,
        int width, int height, int left, int top, int right, int bottom, int cellWidth, int cellHeight,
        int smallestDp, int widthDp, boolean landscape, boolean hinge, boolean dark, int initial);
    private static native int iconSide(ByteBuffer state, int icon, int gutter, int label);
    private static native void position(int[] out, int root, int top, int height,
        int title, int panel, int exit);
    private static native void viewAt(ByteBuffer state, int[] out, int pixel);
    private static native int pagePlan(ByteBuffer state, int[] out, int pixel, int previous,
        int start, int selected, int members, int icon, float density);
    private static native long panelFrame(float small, float large, float initial,
        boolean open, float fraction);
    private static native int scrollPixel(float start, float end, float fraction);
    private static native boolean closeTap(float x, float y, boolean editing,
        int left, int top, int right, int bottom, int panelLeft, int panelTop, int panelRight, int panelBottom);
    private static final int ARM = 1, STOP = 2, CAPTURE = 3, REMOVE = 5;
    private static final int LAUNCH = 0, HOLD = 1, TIMEOUT = 2;
    private static final int IGNORE = 0, OPEN_APP = 1, DRAG = 2, LONG_CLICK = 4;
    private static native int cellTouch(int action, float x, float y, int width, int height, int slop,
        boolean captured, boolean editing, boolean closing, boolean dragging, boolean renaming,
        float left, float top, int icon);
    private static native int cellAction(int request, boolean closing, boolean dragging, boolean renaming,
        boolean current, boolean attached, boolean focused, boolean paging, boolean editing, boolean editable);
    private static native int editFrame(int[] geometry, float[] out, int first, int count,
        int seed, long elapsed);
    private static native void pageFrame(ByteBuffer layout, float[] out, int first, int count,
        int icon, int seed, long elapsed);
    private static native void snap(ByteBuffer state, int[] out, int page, int shown, int duration);
    private static native void motionPlan(int[] geometry, float[] out, int width, int height,
        int gridTop, int homeX, int homeY, int panelX, int panelY, float left, float top,
        float sourceWidth, float sourceHeight, float tx, float ty, float unit, boolean open, int count, boolean reset);
    private static native float radius(float small, float large, float initial,
        boolean open, float fraction);
    private static native void startNativeDrag(ByteBuffer state, int count, int page, int origin);
    private static native int step(ByteBuffer state, int[] out, int event, boolean drop, boolean reduced, float x, float y,
        int boxLeft, int boxTop, int panelLeft, int panelTop, int panelHeight, int titleTop,
        int gridTop, int dotsTop, int dotsBottom, int dotLeft, int pitch, int firstDot,
        int exitLeft, int exitTop, int exitRight, int exitBottom);
    private static native void moves(ByteBuffer state, int[] out, int current, int origin,
        int gap, int target, boolean animate, boolean reduced);
    private static native int gapPlan(ByteBuffer state, int[] out, int current, int origin,
        int gap, int target, boolean animate, boolean reduced, int laidOut);
    private final ByteBuffer state = ByteBuffer.allocateDirect(stateBytes());
    private static final int PAGE_INSERT = 19, PAGE_STRIDE = 2;
    private int[] scratch = new int[PAGE_INSERT + 3 * PAGE_STRIDE];
    private static final int MINIS = 9, CELLS = 16, BADGE = 50;
    private static final int RADIUS = 0, ALPHA_TARGET = 1, DELAY = 2, DURATION = 3,
        POP_START = 4, POP_STEP = 5, POP_DURATION = 6, PANEL = 7, PANEL_TARGET = 11,
        COMMANDS = 15, MOTION_WORDS = COMMANDS + CELLS + 8 * MINIS + 2;
    private static final int LABEL_INSET = 18, LABEL_TOP = 19,
        DOT_SIDE = 20, PANEL_RADIUS = 21, PANEL_COLOR = 22, LABEL_SHADOW = 23, DOT_COLOR = 24,
        STRIP_WIDTH = 25, INITIAL = 26, GAP_WORDS = 27, POSE_WORDS = 28,
        SWIPE_LEFT = 29, SWIPE_RIGHT = 30, TITLE_X = 31, TITLE_Y = 32,
        PANEL_STROKE = 33, PANEL_TOP = 34, EXIT_HEIGHT = 35, SHADOW_RADIUS = 36, SHADOW_DY = 37,
        TITLE_BLUR = 38, TITLE_DY = 39, FOOTER_HEIGHT = 40, FOOTER_MARGIN = 41, GRID = 42;
    private final int[] layout = new int[GRID + 4 * (2 + 4 * 3) + 1];
    private final float[] motion;
    private final int holdSlop;
    private int poseCount, poseSeed;
    private Page activePage;
    private long poseTime = -1;
    private int dragFrom = -1, gap;
    private Item dragged;
    private ArrayList<Item> original;
    private final Runnable alarm = this::onAlarm;

    private void showGap(int target, boolean animate) {
        if (dragFrom < 0)
            return;
        int capacity = layout[GAP_WORDS];
        if (scratch.length < capacity) scratch = new int[capacity];
        int laidOut = 0;
        for (int i = 0; i < strip.getChildCount(); i++)
            if (strip.getChildAt(i).getWidth() != 0) laidOut |= 1 << i;
        int words = gapPlan(state, scratch, current, dragFrom, gap, target, animate, h.reduced, laidOut);
        for (int at = 0; at < words;) {
            int i = scratch[at++], alpha = scratch[at++], delay = scratch[at++];
            FolderCell cell = (FolderCell) ((Page) strip.getChildAt(i / pageSize)).cell(i % pageSize);
            cell.setAlpha(alpha);
            if (delay == -2) continue;
            int dx = scratch[at++], dy = scratch[at++];
            // View.animate() creates a persistent animator even to cancel
            // nothing. Only a previous gap preview can animate the cell itself.
            if (cell.animatedGap) cell.animate().cancel();
            cell.animatedGap = delay >= 0;
            if (cell.animatedGap) {
                cell.animate().translationX(dx).translationY(dy)
                    .setStartDelay(delay).setDuration(230).start();
            } else {
                cell.setTranslationX(dx);
                cell.setTranslationY(dy);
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
        holdSlop = editable ? ViewConfiguration.get(h).getScaledTouchSlop() : 0;
        setHorizontalScrollBarEnabled(false);
        setOverScrollMode(OVER_SCROLL_NEVER);
        setLayoutDirection(LAYOUT_DIRECTION_LTR);
        android.content.res.Configuration config = h.getResources().getConfiguration();
        boolean landscape = config.orientation == android.content.res.Configuration.ORIENTATION_LANDSCAPE;
        boolean hinge = !landscape && config.smallestScreenWidthDp >= 600
            && h.getPackageManager().hasSystemFeature("android.hardware.sensor.hinge_angle");
        Surface surface = h.surface;
        darkPanel = h.look.darkSurface(Look.FOLDERS,
            h.glass.hasLens() ? !surface.lightBackdrop() : h.night);
        openLayout(state, layout, folder.members.size(), h.density, surface.getWidth(), surface.getHeight(),
            surface.left, surface.top, surface.right, surface.bottom, surface.cellWidth, surface.cellHeight,
            config.smallestScreenWidthDp, config.screenWidthDp, landscape, hinge, darkPanel, initial);
        // One buffer serves opening, closing and editing. Never grow it in dispatchDraw.
        motion = editable ? new float[Math.max(MOTION_WORDS, layout[POSE_WORDS])] : null;
        columns = layout[0];
        pageSize = layout[2];
        pages = layout[3];
        width = layout[4];
        height = layout[5];
        dotCount = layout[6];
        cellPad = layout[7];
        dotPitch = layout[8];
        int panelBottom = layout[9];
        swipeLeft = Float.intBitsToFloat(layout[SWIPE_LEFT]);
        swipeRight = Float.intBitsToFloat(layout[SWIPE_RIGHT]);
        box = editable ? new FolderBox() : h.column();
        box.setClipChildren(false);
        box.setGravity(Gravity.CENTER_HORIZONTAL);
        name = h.title(folder.name, 34);
        name.setTypeface(h.art.font);
        name.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 34);
        name.setTextColor(h.look.color(Look.FOLDER));
        name.setShadowLayer(layout[TITLE_BLUR], 0, layout[TITLE_DY], 0x99000000);
        name.setSingleLine();
        name.setEllipsize(TextUtils.TruncateAt.END);
        name.setGravity(Gravity.CENTER);
        name.setPadding(layout[TITLE_X], layout[TITLE_Y], layout[TITLE_X], layout[TITLE_Y]);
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
        glass = GlassPane.folderPanel(h, panel, layout[PANEL_COLOR], layout[PANEL_RADIUS], .2f);
        glass.setStroke(layout[PANEL_STROKE], 0x65ffffff);
        panel.setBackground(glass);
        panel.setClipToOutline(true);
        panel.setPadding(0, layout[PANEL_TOP], 0, panelBottom);
        box.addView(panel, width, -2);
        strip = new LinearLayout(h);
        addView(strip, new FrameLayout.LayoutParams(layout[STRIP_WIDTH], height));
        strip.setClipToPadding(false);
        if (folder.members.isEmpty()) {
            TextView empty = h.title("No games installed", 16);
            empty.setGravity(Gravity.CENTER);
            empty.setTextColor(folderInk());
            panel.addView(empty, width, height);
        } else
            panel.addView(this, width, height);
        dots = dotCount != 0 ? new LinearLayout(h) : null;
        if (dots != null) {
            dots.setGravity(Gravity.CENTER);
            dots.setLayoutDirection(LAYOUT_DIRECTION_LTR);
            LinearLayout.LayoutParams footer = new LinearLayout.LayoutParams(width, layout[FOOTER_HEIGHT]);
            footer.topMargin = layout[FOOTER_MARGIN];
            panel.addView(dots, footer);
        }
        updatePages(layout[INITIAL]);
        exit = editable ? h.title("Drag here to move to Home", 13) : null;
        if (exit != null) {
            exit.setGravity(Gravity.CENTER);
            exit.setVisibility(INVISIBLE);
            box.addView(exit, -1, layout[EXIT_HEIGHT]);
        }
        boolean editFolder = editable && h.panels.editing();
        h.sheet(box, false, null, true);
        if (editFolder)
            h.edit(true);
        window = h.popup;
        ViewGroup root = (ViewGroup) box.getParent();
        if (h.blur()) prepareBackdrop(root);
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
            panel.post(() -> transition(SHOW));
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
    // Window blur is optional on Android and can disappear in power saving
    // mode. Soften the Home artwork once and use the very same field both
    // behind the dialog and as the input to the native refracting lens.
    private void prepareBackdrop(ViewGroup root) {
        int generation = h.surface.generation;
        try {
            Bitmap scene = h.surface.folderScene();
            if (scene != null) {
                float density = h.density * scene.getWidth() / h.surface.getWidth();
                h.optics.execute(() -> {
                    boolean ok = Home.blurBitmap(scene, density);
                    if (ok && !h.powerBudget.direct) scene.prepareToDraw();
                    h.ui.post(() -> {
                        boolean visible = h.popup == window && root.isAttachedToWindow() && h.ptr != 0;
                        boolean current = visible && ok && generation == h.surface.generation;
                        if (!current) scene.recycle();
                        if (visible) showBackdrop(root, current ? scene : h.surface.softened);
                    });
                });
                return;
            }
        } catch (OutOfMemoryError | RejectedExecutionException ignored) {
            // The cached, already blurred wallpaper needs no new pixel buffer.
        }
        showBackdrop(root, h.surface.softened);
    }
    private void showBackdrop(ViewGroup root, Bitmap image) {
        if (image != null) {
            backdrop = new BitmapDrawable(getResources(), image);
            backdrop.setGravity(Gravity.FILL);
            backdrop.setFilterBitmap(true);
            // Match the .42 dim behind the dialog. The folder itself has
            // its own material tint and samples the undimmed image.
            backdrop.setColorFilter(0x6b000000, PorterDuff.Mode.SRC_ATOP);
            backdrop.setAlpha(Math.round(255 * name.getAlpha()));
            root.setBackground(backdrop);
        }
        glass.folderReady(image);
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
            position(scratch, getRootView().getHeight(), top, getHeight(), title.getHeight(),
                panel.getHeight(), exit.getHeight());
            int titleY = scratch[0], panelY = scratch[1], exitY = scratch[2];
            title.offsetTopAndBottom(titleY - title.getTop());
            panel.offsetTopAndBottom(panelY - panel.getTop());
            exit.offsetTopAndBottom(exitY - exit.getTop());
        }
        @Override
        public boolean dispatchTouchEvent(MotionEvent event) {
            if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
                View title = editor != null ? editor : name;
                if (closeTap(event.getX(), event.getY(), editor != null,
                        title.getLeft(), title.getTop(), title.getRight(), title.getBottom(),
                        panel.getLeft(), panel.getTop(), panel.getRight(), panel.getBottom())) {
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
        field.setTextColor(h.night ? 0xffffffff : 0xff17181d);
        field.setGravity(Gravity.CENTER);
        field.setBackground(h.rounded(h.night ? 0xb93f3f3f : 0xe8fafafa, 16));
        field.setPadding(layout[TITLE_X], layout[TITLE_Y], layout[TITLE_X], layout[TITLE_Y]);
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
        setContentDescription(value + ", page " + pageNumber + " of " + pages);
        h.save();
    }
    private void closeFolder() {
        transition(BACK);
    }
    private void transition(int event) {
        windowStep(scratch, windowState, event, h.popup == window,
            event == SHOW ? panel.isAttachedToWindow() : isAttachedToWindow(), h.isFinishing(),
            editor != null, dragged != null, panel.getWidth() != 0 && panel.getHeight() != 0,
            source != null && !source.isEmpty(), h.reduced, panel.getAlpha() == 0,
            settle != null && settle.isRunning());
        windowState = scratch[0];
        closing = scratch[1] != 0;
        // showGap and display may both reuse scratch synchronously.
        int action = scratch[3], alpha = scratch[4], title = scratch[5], background = scratch[6];
        boolean dismiss = scratch[7] != 0, snap = scratch[8] != 0, reset = scratch[9] != 0;
        switch (scratch[2]) {
            case FINISH_NAME: finishRename(); break;
            case RESTORE_LABEL: exit.setText("Drag here to move to Home"); break;
            case EXIT_LABEL:
                exit.setText("Release to move to Home");
                showGap(dragFrom, false);
        }
        switch (action) {
            case HIDE_PANEL: panel.setAlpha(alpha); break;
            case SET_ALPHA:
                panel.setAlpha(alpha);
                name.setAlpha(title);
                if (backdrop != null) backdrop.setAlpha(background);
                break;
            case EXPAND: animateFolder(true, reset); break;
            case SHRINK:
                if (snap) {
                    settle.cancel();
                    display(pagePixel);
                }
                animateFolder(false, reset);
        }
        if (dismiss) window.dismiss();
    }
    private void animateFolder(boolean open, boolean reset) {
        Page stack = activePage;
        // Animator setters copy their inputs. Reuse the edit buffer and
        // regenerate the static geometry on the next editing draw.
        poseCount = 0;
        int measurements = MINIS * 6 + CELLS - MINIS;
        if (scratch.length < measurements) scratch = new int[measurements];
        h.surface.getLocationOnScreen(scratch);
        int homeX = scratch[0], homeY = scratch[1];
        panel.getLocationOnScreen(scratch);
        int panelX = scratch[0], panelY = scratch[1];
        // Home miniatures need six coordinates. Later tiles only need width.
        int offset = 0;
        for (int i = 0; i < stack.populated; i++) {
            LinearLayout cell = stack.cell(i);
            View tile = cell.getChildAt(0);
            if (i >= MINIS) {
                scratch[offset++] = tile.getWidth();
                continue;
            }
            scratch[offset++] = cell.getLeft();
            scratch[offset++] = ((View) cell.getParent()).getTop();
            scratch[offset++] = tile.getLeft();
            scratch[offset++] = tile.getTop();
            scratch[offset++] = tile.getWidth();
            scratch[offset++] = tile.getHeight();
        }
        motionPlan(scratch, motion, panel.getWidth(), panel.getHeight(), getTop(), homeX, homeY,
            panelX, panelY, source.left, source.top, source.width(), source.height(),
            panel.getTranslationX(), panel.getTranslationY(), h.surface.folderUnit(1), open, stack.populated, reset);
        float small = motion[RADIUS], large = layout[PANEL_RADIUS];
        panel.animate().cancel();
        panel.setPivotX(0);
        panel.setPivotY(0);
        if (reset) {
            resetTransform(panel, PANEL);
            panel.setAlpha(1);
        }
        float initial = name.getAlpha();
        if (curve == null) curve = new PathInterpolator(.2f, 0, 0, 1);
        int at = COMMANDS;
        while (motion[at] >= 0) {
            LinearLayout cell = stack.cell((int)motion[at++]);
            View tile = cell.getChildAt(0);
            fade(cell.getChildAt(1), reset);
            tile.animate().cancel();
            if (reset) at = resetTransform(tile, at);
            transform(tile, at).start();
            at += 4;
        }
        for (at++; motion[at] >= 0;) {
            LinearLayout cell = stack.cell((int)motion[at++]);
            fade(cell.getChildAt(1), reset);
            fade(cell.getChildAt(0), reset);
        }
        fade(name, reset);
        if (dots != null) {
            fade(dots, reset);
            if (open && DotHistory.shown.add(folder)) {
                // The first multi-page expansion finishes before the dots pop in.
                Interpolator bounce = new OvershootInterpolator(4.9f);
                for (int i = 0; i < dots.getChildCount(); i++) {
                    FrameLayout hit = (FrameLayout) dots.getChildAt(i);
                    View dot = hit.getChildAt(0);
                    dot.setScaleX(0);
                    dot.setScaleY(0);
                    dot.animate().scaleX(1).scaleY(1).setDuration((long)motion[POP_DURATION])
                        .setStartDelay((long)motion[POP_START] + (long)motion[POP_STEP] * i)
                        .setInterpolator(bounce).start();
                }
            }
        }
        if (reset)
            glass.setCornerRadius(small);
        transform(panel, PANEL_TARGET)
            .setUpdateListener(a -> {
                long frame = panelFrame(small, large, initial, open, a.getAnimatedFraction());
                glass.setCornerRadius(Float.intBitsToFloat((int)frame));
                if (backdrop != null) backdrop.setAlpha((int)(frame >>> 32));
                panel.invalidateOutline();
            })
            .withEndAction(() -> {
                if (!open) transition(ANIMATION_END);
            })
            .start();
    }
    private int resetTransform(View view, int offset) {
        view.setTranslationX(motion[offset++]);
        view.setTranslationY(motion[offset++]);
        view.setScaleX(motion[offset++]);
        view.setScaleY(motion[offset++]);
        return offset;
    }
    private ViewPropertyAnimator timing(ViewPropertyAnimator animator) {
        return animator.setStartDelay((long)motion[DELAY]).setDuration((long)motion[DURATION])
            .setInterpolator(curve);
    }
    private ViewPropertyAnimator transform(View view, int offset) {
        return timing(view.animate().translationX(motion[offset++]).translationY(motion[offset++])
            .scaleX(motion[offset++]).scaleY(motion[offset]));
    }
    private void fade(View view, boolean reset) {
        view.animate().cancel();
        if (reset)
            view.setAlpha(0);
        timing(view.animate().alpha(motion[ALPHA_TARGET])).start();
    }
    private static final int STALE = 1, MENU = 2, REORDER = 3, REPLACE = 4, SPLIT = 5, EXTRACT = 6;
    private static native long memberEdit(int slot, int slots, int pins, int members,
        int from, int target, boolean stale, int pageSize, int width);

    static void takeOut(Home h, Item folder, Item item) {
        editMember(h, folder, item, -1, null, null);
    }
    private static void editMember(Home h, Item folder, Item item, int target,
            ArrayList<Item> order, FolderPages pages) {
        int slot = h.items.indexOf(folder);
        boolean stale = order != null && (slot < 0 || !folder.members.equals(order));
        int from = slot < 0 ? -1 : folder.members.indexOf(item);
        long plan = memberEdit(slot, h.items.size(), h.pinnedCount, slot < 0 ? 0 : folder.members.size(),
            from, target, stale, pages == null ? 0 : pages.pageSize, pages == null ? 0 : pages.width);
        int kind = (int)(plan >>> 32), position = (int)plan;
        switch (kind) {
            case STALE:
                pages.window.dismiss();
                return;
            case MENU:
                h.menu(item);
                return;
            case REORDER:
                folder.members.remove(from);
                folder.members.add(target, item);
                h.save();
                pages.refreshOrder(position);
                return;
            case REPLACE:
            case SPLIT:
            case EXTRACT:
                folder.members.remove(from);
                if (kind == REPLACE) {
                    h.items.set(slot, item);
                } else {
                    if (kind == SPLIT) h.items.set(slot, folder.members.get(0));
                    h.items.add(position, item);
                }
                h.save();
                h.close();
                h.surface.locate(h.items.indexOf(item));
                return;
        }
    }
    private int actionFor(View cell, int request) {
        return cellAction(request, closing, dragged != null, editor != null, h.popup == window,
            cell.isAttachedToWindow(), request == TIMEOUT && cell.hasWindowFocus(),
            pager.active, h.panels.editing(), editable);
    }
    private void startDrag(View cell, View tile, Item item) {
        int action = actionFor(cell, HOLD);
        if (action == IGNORE) return;
        if (action == DRAG && h.items.contains(folder) && folder.members.contains(item)) {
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
                boolean drop = event.getAction() == DragEvent.ACTION_DROP;
                return advance(MOVE, drop, event.getX(), event.getY());
            case DragEvent.ACTION_DRAG_EXITED:
                advance(EXIT, false, 0, 0);
                break;
            case DragEvent.ACTION_DRAG_ENDED:
                endDrag(!event.getResult());
                break;
        }
        return true;
    }
    private void onAlarm() {
        if (dragged != null && h.popup == window && isAttachedToWindow())
            advance(ALARM, false, 0, 0);
    }
    private boolean advance(int event, boolean drop, float x, float y) {
        View first = dots == null ? null : dots.getChildAt(0);
        int ops = step(state, scratch, event, drop, h.reduced, x, y, box.getLeft(), box.getTop(),
            panel.getLeft(), panel.getTop(), panel.getHeight(), name.getTop(), getTop(),
            dots == null ? 0 : dots.getTop(), dots == null ? 0 : dots.getBottom(),
            first == null ? 0 : first.getLeft(),
            first == null ? 0 : first.getWidth(), dotStart, exit.getLeft(), exit.getTop(),
            exit.getRight(), exit.getBottom());
        // Scrolling can synchronously change the visible pages and reuse scratch.
        int delay = scratch[0], pixel = scratch[1], rank = scratch[2];
        for (; ops != 0; ops >>>= 4) {
            switch (ops & 15) {
                case RESET_TIMER: removeCallbacks(alarm); break;
                case SCROLL: scrollToTarget(pixel, 750, 2.5f); break;
                case HINT: scrollToTarget(pixel, delay, 1); break;
                case PREVIEW: showGap(rank, true); break;
                case COLLAPSE: transition(LEAVE); break;
                case SCHEDULE: postDelayed(alarm, delay); break;
                case COMMIT: postDrop(rank); break;
                case ACCEPT: return true;
            }
        }
        return false;
    }
    private void endDrag(boolean restore) {
        advance(END, false, 0, 0);
        showGap(-1, false);
        dragFrom = -1;
        dragged = null;
        original = null;
        exit.setVisibility(INVISIBLE);
        transition(restore ? CANCEL_DRAG : RELEASE_DRAG);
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
            editMember(h, folder, item, index, order, this);
        });
    }
    private void refreshOrder(int pixel) {
        if (settle != null)
            settle.cancel();
        strip.removeAllViews();
        current = -1;
        updatePages(pixel);
        display(pagePixel);
    }
    private final class Page extends LinearLayout {
        final int populated, side;
        Page(int count, int icon) {
            super(FolderPages.this.h);
            setOrientation(VERTICAL);
            populated = count;
            side = icon;
        }
        LinearLayout cell(int i) {
            return (LinearLayout) ((ViewGroup) getChildAt(i / columns)).getChildAt(i % columns);
        }
    }
    private void fill(int child, int index, int populated, int side) {
        Page stack = new Page(populated, side);
        strip.addView(stack, child, new LinearLayout.LayoutParams(width, height));
        // During reorder a preview can move to a different row. Clip only
        // at the scrolling viewport so a cell cannot hide a displaced tile.
        stack.setClipChildren(false);
        int inset = layout[LABEL_INSET], top = layout[LABEL_TOP], ink = folderInk();
        boolean shadow = h.glass.hasLens();
        float radius = Float.intBitsToFloat(layout[SHADOW_RADIUS]);
        float dy = Float.intBitsToFloat(layout[SHADOW_DY]);
        int at = GRID;
        while (layout[at] >= 0) {
            LinearLayout row = new LinearLayout(h);
            row.setClipChildren(false);
            row.setClipToPadding(false);
            row.setPadding(cellPad, 0, cellPad, 0);
            row.setLayoutDirection(LAYOUT_DIRECTION_LTR);
            // Native shares match the old weighted measurements. Fixed sizes
            // avoid remeasuring every label and icon in the weight pass.
            stack.addView(row, new LinearLayout.LayoutParams(-1, layout[at++]));
            while (layout[at] >= 0) {
                int w = layout[at++], pose = layout[at++], pivot = layout[at++];
                int rank = index++;
                LinearLayout cell = editable
                    ? new FolderCell(rank, populated > 0 ? stack : null, pose, pivot) : h.column();
                cell.setClipChildren(false);
                row.addView(cell, new LinearLayout.LayoutParams(w, -1));
                if (populated-- <= 0)
                    continue;
                Item item = folder.members.get(rank);
                cell.setGravity(Gravity.CENTER);
                Home.Tile tile = h.new Tile();
                tile.item = item;
                cell.addView(tile, side, side);
                TextView text = h.title(item.name, 13);
                text.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 13);
                text.setIncludeFontPadding(false);
                text.setTextColor(ink);
                if (shadow)
                    text.setShadowLayer(radius, 0, dy, layout[LABEL_SHADOW]);
                if (!h.labels) {
                    text.setVisibility(INVISIBLE);
                    cell.setContentDescription(item.name);
                }
                text.setSingleLine();
                text.setEllipsize(TextUtils.TruncateAt.END);
                text.setGravity(Gravity.CENTER);
                text.setPadding(inset, top, inset, 0);
                cell.addView(text, -1, -2);
                cell.setOnClickListener(launchCell);
                if (editable) {
                    cell.setHapticFeedbackEnabled(false);
                    cell.setOnTouchListener((FolderCell)cell);
                }
                cell.setOnLongClickListener(holdCell);
            }
            at++;
        }
    }
    private final OnClickListener launchCell = this::launchCell;
    private void launchCell(View cell) {
        if (actionFor(cell, LAUNCH) != OPEN_APP)
            return;
        Home.Tile tile = (Home.Tile)((ViewGroup)cell).getChildAt(0);
        h.launchFrom(tile.item, tile);
    }
    private final OnLongClickListener holdCell = v -> {
        Home.Tile tile = (Home.Tile)((ViewGroup)v).getChildAt(0);
        startDrag(v, tile, tile.item);
        return true;
    };
    // Cells can draw on either side of a millisecond boundary. Reuse poses
    // only for the exact sample, seed and measured page that produced them.
    private void preparePoses(long elapsed) {
        int seed = EditMotion.seed();
        boolean layoutChanged = poseCount == 0;
        if (!layoutChanged && poseTime == elapsed && poseSeed == seed) return;
        poseCount = activePage.populated;
        pageFrame(layoutChanged ? state : null, motion, firstRank,
            poseCount, activePage.side, seed, elapsed);
        poseTime = elapsed;
        poseSeed = seed;
    }
    private final class FolderCell extends LinearLayout implements OnTouchListener, Runnable {
        private final int index, pose, pivot;
        private final Page owner;
        private boolean animatedGap;
        private int touch;
        @Override public boolean dispatchTouchEvent(MotionEvent e) {
            int action = e.getActionMasked();
            boolean captured = touch == CAPTURE;
            View icon = action == MotionEvent.ACTION_DOWN || (captured && action == MotionEvent.ACTION_UP)
                ? getChildAt(0) : null;
            touch = cellTouch(action, e.getX(), e.getY(), getWidth(), getHeight(), holdSlop,
                captured, icon != null && h.panels.editing(), closing, dragged != null, editor != null,
                icon == null ? 0 : icon.getX(), icon == null ? 0 : icon.getY(), icon == null ? 0 : icon.getWidth());
            if (touch < CAPTURE)
                return super.dispatchTouchEvent(e);
            if (touch == REMOVE && h.popup == window && h.items.contains(folder)
                    && index < folder.members.size())
                h.catalog.removeFromHome(folder.members.get(index));
            return true;
        }
        FolderCell(int index, Page owner, int pose, int pivot) {
            super(FolderPages.this.h);
            this.index = index;
            this.owner = owner;
            this.pose = pose;
            this.pivot = pivot;
            setOrientation(VERTICAL);
        }
        @Override
        protected void dispatchDraw(android.graphics.Canvas canvas) {
            long elapsed = h.panels.editElapsed();
            boolean moving = elapsed >= 0 && owner != null && owner == activePage
                && index != dragFrom && windowState == 0;
            if (moving) {
                preparePoses(elapsed);
                EditMotion.begin(canvas, motion, pose, pivot);
            }
            super.dispatchDraw(canvas);
            if (moving) {
                View icon = getChildAt(0);
                // The live opening translation can change after layout.
                float x = icon.getX(), y = Math.max(motion[BADGE], icon.getY());
                Surface s = h.surface;
                s.paint.setColor(0xffeeedef);
                s.paint.setAlpha((int)motion[0]);
                canvas.drawCircle(x, y, motion[BADGE + 1], s.paint);
                s.line.setColor(0xff171719);
                s.line.setAlpha((int)motion[1]);
                s.line.setStrokeWidth(motion[BADGE + 2]);
                canvas.drawLine(x - motion[BADGE + 3], y, x + motion[BADGE + 3], y, s.line);
                canvas.restore();
                postInvalidateOnAnimation();
            }
        }
        private boolean holding;
        @Override
        public boolean onTouch(View v, MotionEvent event) {
            if (touch == ARM) {
                holding = true;
                v.postDelayed(this, 300);
            } else if (touch == STOP) {
                holding = false;
                v.removeCallbacks(this);
            }
            return false;
        }
        @Override
        public void run() {
            if (!holding) return;
            holding = false;
            if (actionFor(this, TIMEOUT) != LONG_CLICK)
                return;
            // Cancel Android's pending click and second long press before
            // starting the private drag, including when drag startup fails.
            long now = android.os.SystemClock.uptimeMillis();
            MotionEvent cancel = MotionEvent.obtain(now, now, MotionEvent.ACTION_CANCEL, 0, 0, 0);
            onTouchEvent(cancel);
            cancel.recycle();
            performLongClick();
        }
    }
    private int folderInk() {
        return h.look.color(Look.INK,darkPanel ? Home.INK : 0xff17181d);
    }
    private void updatePages(int pixel) {
        if (current >= 0 && pixel >= stableLow && pixel <= stableHigh)
            return;
        // FP_LOW through FP_REBUILD are returned even for dot-only changes.
        int words = pagePlan(state, scratch, pixel, current, dotStart, selectedDot,
            folder.members.size(), h.surface.iconSize, h.density);
        stableLow = scratch[0];
        stableHigh = scratch[1];
        dotStart = scratch[5];
        selectedDot = scratch[6];
        int clear = scratch[7], light = scratch[8];
        boolean rebuild = scratch[9] != 0;
        if (words > 10) {
            current = scratch[2];
            int pageChild = scratch[15];
            pagePixel = scratch[16];
            pageNumber = scratch[17];
            firstRank = scratch[18];
            poseCount = 0;
            // Padding replaces the empty stacks without changing scroll range
            // or the screen position of any retained page.
            int front = scratch[10], back = scratch[11];
            if (back > 0) strip.removeViews(strip.getChildCount() - back, back);
            if (front > 0) strip.removeViews(0, front);
            strip.setPadding(scratch[12], 0, scratch[13], 0);
            for (int i = PAGE_INSERT; i < words;) {
                int command = scratch[i++];
                fill(command & 3, scratch[i++], command >>> 2, scratch[14]);
            }
            activePage = (Page) strip.getChildAt(pageChild);
            if (dragFrom >= 0)
                post(refreshGap);
            setContentDescription(folder.name + ", page " + pageNumber + " of " + pages);
        }
        if (rebuild) buildDots(dotStart);
        if (clear >= 0) setDot(clear, false);
        if (light >= 0) setDot(light, true);
    }
    private final Runnable refreshGap = () -> showGap(gap, false);
    private void buildDots(int start) {
        dots.removeAllViews();
        dots.setClipChildren(false);
        for (int i = start; i < start + dotCount; i++) {
            int target = i;
            FrameLayout hit = new FrameLayout(h);
            View dot = new View(h);
            dot.setBackground(h.rounded(layout[DOT_COLOR], 4));
            hit.setClipChildren(false);
            hit.addView(dot, new FrameLayout.LayoutParams(layout[DOT_SIDE], layout[DOT_SIDE], Gravity.CENTER));
            hit.setContentDescription("Page " + (i + 1));
            hit.setOnClickListener(v -> go(target));
            hit.setAlpha(.5f);
            dots.addView(hit, dotPitch, -1);
        }
    }
    private void setDot(int index, boolean selected) {
        View hit = dots.getChildAt(index);
        hit.setSelected(selected);
        hit.setAlpha(selected ? 1f : .5f);
    }
    // HorizontalScrollView clamps scrollTo at either end. Translate the
    // content by the remaining native rubber-band offset at those edges.
    private int shown() {
        return getScrollX() - Math.round(strip.getTranslationX());
    }
    private void display(int pos) {
        scrollTo(pos, 0);
        strip.setTranslationX(h.reduced || dots == null ? 0 : getScrollX() - pos);
    }
    private void go(int page) {
        go(page, 750);
    }
    private void go(int page, int ms) {
        snap(state, scratch, page, shown(), ms);
        scrollToTarget(scratch[0], scratch[1], 2.5f);
    }
    private void scrollToTarget(int target, int ms, float factor) {
        if (settle != null)
            settle.cancel();
        scrollTarget = target;
        if (h.reduced || ms == 0 || target == shown()) {
            display(target);
            return;
        }
        int start = shown();
        settle = ValueAnimator.ofFloat(0, 1);
        settle.setDuration(ms);
        settle.setInterpolator(new DecelerateInterpolator(factor));
        settle.addUpdateListener(v -> display(scrollPixel(start, target, v.getAnimatedFraction())));
        settle.start();
    }
    @Override
    protected void onScrollChanged(int x, int y, int oldX, int oldY) {
        super.onScrollChanged(x, y, oldX, oldY);
        if (width > 0)
            updatePages(x);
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
                display(pagePixel);
            pager.begin(event, current, shown(), running);
        } else if (action == MotionEvent.ACTION_POINTER_UP) {
            pager.lift(event);
        } else if (action == MotionEvent.ACTION_MOVE) {
            if (!pager.active && (event.getY() < 0 || event.getY() >= getHeight()
                    || event.getX() < swipeLeft || event.getX() >= swipeRight))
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
            if (pager.active && dots != null)
                display(pos);
        } else if (action == MotionEvent.ACTION_CANCEL || action == MotionEvent.ACTION_UP) {
            if (pager.active) {
                if (action == MotionEvent.ACTION_CANCEL) {
                    pager.close();
                    go(current, -1);
                } else {
                    pager.finish(event, width, pages, scratch);
                    go(scratch[0], scratch[1]);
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
        removeCallbacks(refreshGap);
        // A dismissed Dialog can outlive its window. Drop its scene without
        // recycling any bitmap that may still be referenced by RenderThread.
        if (backdrop != null && box.getParent() instanceof View) {
            View root = (View)box.getParent();
            if (root.getBackground() == backdrop) root.setBackground(null);
            backdrop = null;
        }
        if (curve != null) {
            panel.animate().cancel();
            name.animate().cancel();
        }
        poseCount = 0;
        pager.close();
        if (settle != null)
            settle.cancel();
        super.onDetachedFromWindow();
    }
}
