// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import static org.glassyass.launcher.Home.Item;

import android.animation.ValueAnimator;
import android.content.res.Configuration;
import android.graphics.*;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.InsetDrawable;
import android.text.*;
import android.util.TypedValue;
import android.view.*;
import android.view.accessibility.AccessibilityNodeInfo;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.*;
import java.nio.ByteBuffer;
import java.util.*;

final class LibraryShelf extends ScrollView {
    // One native profile for the overview, search header and recycled rows.
    private static final int PAD = 0, EDGE = 1, CAPTION = 4, PITCH = 5,
        TOP = 6, FIELD_BOTTOM = 7, SHADE = 8, LIST_TOP = 9, SHELF_TOP = 10, BOTTOM = 11,
        LIST_START = 12, LIST_END = 13, EMPTY_TOP = 14, RESULT_SIZE = 15,
        RESULT_HEIGHT = 16, RESULT_INSET = 17, RESULT_TEXT = 18, CAPTION_TOP = 19,
        HEADING_PAD = 20, HEADING_HEIGHT = 21, INSET = 22, RULE = 23, RAIL_PITCH = 24,
        RAIL_ASCENT = 25, RAIL_INSET = 26, PULL = 27, FIELD_START = 28, FIELD_CLEAR = 29,
        CLEAR_SIZE = 30, EMPTY_SIZE = 31, CATEGORY_BOTTOM = 32, TITLE_START = 33,
        TITLE_TOP = 34, TITLE_BOTTOM = 35, FIELD_HEIGHT = 36, QUADRANTS = 37;
    private static final int GLYPH_CORNER = 0, PAD_START = 1, PAD_TOP = 2, PAD_BOTTOM = 3,
        MINI_X = 4, MINI_Y = 5, MINI_ITEM = 6, QUAD_WORDS = 7;
    private static final int[] CORNERS = {Gravity.START | Gravity.TOP, Gravity.END | Gravity.TOP,
        Gravity.START | Gravity.BOTTOM, Gravity.END | Gravity.BOTTOM};
    private static final int ROW_START = 0, DIRECT = 1, MINIS = 2, CELLS = 3, OFFSETS = 4, GROUP_WORDS = 8;
    private static final int CATEGORY_ROWS = 5;
    private static native int groupPlan(int[] groups, int columns);
    private static native void iconPlan(int[] plan, int first);
    private static native void metrics(int[] out, float density, int width, int top, int bottom,
        int left, int right, int cellWidth, int cellHeight, int icon, int side, int span, int mini);
    private static native int[] categoryLayout(float density, int columns, int root,
        int cellWidth, int cellHeight, int icon, int count);
    private static native void clearGlyph(float[] out, int width, int height, int size, int inset, boolean rtl);
    private static native void captionInsets(float[] widths, int width, float density);
    private static native int categoryTop(int screen, int inset, int available, int height);
    private static int[] profile(Home h) {
        Surface s = h.surface;
        int[] layout = new int[QUADRANTS + 4 * QUAD_WORDS];
        metrics(layout, h.density, s.getWidth(), s.top, s.bottom, s.left, s.right,
            s.cellWidth, s.cellHeight, s.iconSize, s.libraryGrid[1], s.libraryGrid[3], s.libraryGrid[5]);
        return layout;
    }
    private final int[] layout;
    private final Home h;
    private final boolean night;
    final int span;
    private final int side, icon, mini, slop;
    private final LinearLayout stack;
    private final LibraryGlass lenses;
    private final int[] positions;
    private int firstLayer, endLayer;
    private boolean cached, cacheHome;
    private TextView mode, hint;
    private int cancelWidth;
    private ValueAnimator searchAnimation, categoryAnimation;
    private EditText field;
    private FrameLayout body, root, bar;
    private View headerShade;
    private boolean aligned, blurHeader;
    private EdgeFrame overview, category;
    private GridView results;
    private boolean listing, closingCategory;
    private final InputMethodManager keyboard;

    LibraryShelf(Home home, ArrayList<Item> all) {
        super(home);
        h = home;
        night = h.night;
        keyboard = h.getSystemService(InputMethodManager.class);
        slop = ViewConfiguration.get(h).getScaledTouchSlop();
        setVerticalScrollBarEnabled(false);
        setOverScrollMode(OVER_SCROLL_NEVER);
        setClipToPadding(false);
        int[] grid = h.surface.libraryGrid;
        layout = profile(h);
        side = grid[1];
        span = grid[3];
        icon = grid[4];
        mini = grid[5];
        lenses = new LibraryGlass(h, this, side);
        // Keep all static rows in one child display list. A moving shader
        // can then be recorded without dispatching every row again.
        stack = h.column();
        stack.setGravity(Gravity.CENTER_HORIZONTAL);
        lenses.addView(stack, -1, -2);
        addView(lenses, new FrameLayout.LayoutParams(span, -2, Gravity.CENTER_HORIZONTAL));
        List<Item> suggestions = h.prefs.getBoolean("suggest", true)
            ? h.catalog.suggestions(all) : Collections.emptyList();
        Catalog.Sections sections = h.catalog.shelf(suggestions.size());
        positions = sections.positions();
        int count = sections.size();
        ArrayList<List<Item>> groups = new ArrayList<>(count);
        int[] plan = new int[GROUP_WORDS * count];
        for (int i = 0; i < count; ++i) {
            List<Item> apps = sections.items(i, suggestions);
            groups.add(apps);
            plan[GROUP_WORDS * i] = apps.size();
        }
        int words = groupPlan(plan, grid[0]);
        if (words < 0) throw new IllegalStateException("Invalid library group plan");
        icons = new int[words];
        Arrays.fill(icons, CLIPPED);
        LinearLayout row = null;
        for (int i = 0, at = 0; i < count; ++i, at += GROUP_WORDS) {
            boolean start = plan[at + ROW_START] != 0;
            if (start) {
                row = new LinearLayout(h);
                if (h.fast()) row.setBackgroundColor(Surface.FAST_BG);
                stack.addView(row, -1, -2);
            }
            group(row, start ? 0 : grid[2], sections.name(i), groups.get(i), plan, at);
        }
        stack.setOnLongClickListener(v -> {
            h.catalog.manage();
            return true;
        });
    }

    private static TextView label(Home home, String name, int size) {
        TextView t = home.title(name, size);
        t.setTextSize(TypedValue.COMPLEX_UNIT_DIP, size);
        t.setTextColor(home.look.color(Look.LIBRARY));
        t.setLetterSpacing(0);
        t.setSingleLine();
        t.setEllipsize(TextUtils.TruncateAt.END);
        return t;
    }

    static View resultIcon(View row, Item item) {
        if (!(row instanceof Result))
            return null;
        Home.Tile icon = ((Result) row).image;
        return icon.item == item ? icon : null;
    }

    private Home.Tile tile(Item app) {
        Home.Tile tile = h.new Tile();
        tile.item = app;
        tile.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        return tile;
    }

    // Retain the hit targets, but record ready, static icons directly in
    // the card. They never overlap, so all rims can share one texture run.
    // Live clocks and pending artwork still use their own display lists.
    private final Paint tilePaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF[] targets = {new RectF(), new RectF(), new RectF(), new RectF(),
                                     new RectF(), new RectF(), new RectF()};

    // One reusable layout stream for all cards. Keep the actual Android
    // rectangles (including resolved relative margins), never infer them
    // from an assumed grid origin. The first word doubles as a dirty link.
    private static final int RECTS = 6, READY = -2, CLIPPED = -3;
    private final int[] icons;
    private int dirtyCell = -1;

    private final class IconCell extends FrameLayout {
        final int offset;

        IconCell(int offset) {
            super(LibraryShelf.this.h);
            this.offset = offset;
        }

        @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
            super.onLayout(changed, l, t, r, b);
            // A second layout before the shelf finishes replaces this sample.
            if (icons[offset] < -1) {
                icons[offset] = dirtyCell;
                dirtyCell = offset;
            }
            int n = getChildCount();
            icons[offset + 1] = n;
            icons[offset + 2] = l;
            icons[offset + 3] = t;
            icons[offset + 4] = r - l;
            icons[offset + 5] = b - t;
            for (int i = 0, at = offset + RECTS; i < n; ++i, at += 4) {
                View tile = getChildAt(i);
                icons[at] = tile.getLeft();
                icons[at + 1] = tile.getTop();
                icons[at + 2] = tile.getRight();
                icons[at + 3] = tile.getBottom();
            }
        }
    }

    @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
        super.onLayout(changed, l, t, r, b);
        if (dirtyCell >= 0) {
            iconPlan(icons, dirtyCell);
            dirtyCell = -1;
            lenses.prepareCoverage();
        }
    }

    // Reuse the exact same rectangles used by IconCard. Animated tiles,
    // miniatures, clipped cells and artwork still in flight remain uncovered.
    void collectIcons(View card, Bitmap[] images, java.nio.IntBuffer boxes, int start) {
        if (!(card instanceof IconCard)) return;
        IconCard group = (IconCard) card;
        for (int i = 0; i < group.getChildCount() && i < 4; ++i) {
            View child = group.getChildAt(i);
            if (!(child instanceof IconCell)) continue;
            IconCell cell = (IconCell) child;
            if (cell.getChildCount() != 1 || icons[cell.offset] != READY) continue;
            Home.Tile tile = (Home.Tile) cell.getChildAt(0);
            Bitmap b = tile.item.image;
            if (b == null || tile.item.live || b.isRecycled() || b.getConfig() != Bitmap.Config.ARGB_8888)
                continue;
            images[start + i] = b;
            boxes.position(4 * (start + i));
            boxes.put(icons, cell.offset + RECTS, 4);
        }
    }

    boolean stableIcons(View card, Bitmap[] images, int start) {
        if (!(card instanceof IconCard)) return true;
        if (!stable(card)) return false;
        IconCard group = (IconCard) card;
        for (int i = 0; i < 4; ++i) {
            Bitmap b = images[start + i];
            if (b == null) continue;
            View child = group.getChildAt(i);
            if (!(child instanceof IconCell) || !stable(child)) return false;
            IconCell cell = (IconCell) child;
            if (cell.getChildCount() != 1 || icons[cell.offset] != READY) return false;
            Home.Tile tile = (Home.Tile) cell.getChildAt(0);
            if (tile.item.image != b || tile.item.live || !stable(tile)) return false;
        }
        return true;
    }

    private static boolean stable(View v) {
        return v.getVisibility() == VISIBLE && v.getAlpha() == 1 && v.getMatrix().isIdentity()
            && v.getAnimation() == null;
    }

    boolean steady() { return aligned && getAlpha() == 1 && !listing && categoryAnimation == null; }

    private final class IconCard extends FrameLayout {
        private int count;

        IconCard() { super(LibraryShelf.this.h); }

        @Override protected void dispatchDraw(Canvas canvas) {
            count = 0;
            if (h.surface.iconFilter != null) tilePaint.setColorFilter(h.surface.iconFilter);
            super.dispatchDraw(canvas);
            if (h.surface.iconFilter != null) tilePaint.setColorFilter(null);
            Bitmap rim = h.surface.tileRim();
            if (rim != null)
                for (int i = 0; i < count; i++)
                    canvas.drawBitmap(rim, null, targets[i], tilePaint);
        }

        @Override protected boolean drawChild(Canvas canvas, View child, long time) {
            if (!(child instanceof IconCell) || !child.getMatrix().isIdentity() || child.getAlpha() != 1)
                return super.drawChild(canvas, child, time);
            IconCell cell = (IconCell) child;
            int size = cell.getChildCount();
            if (icons[cell.offset] != READY || count + size > targets.length)
                return super.drawChild(canvas, child, time);
            for (int i = 0; i < size; ++i) {
                Home.Tile tile = (Home.Tile) cell.getChildAt(i);
                if (tile.item.live || tile.item.image == null
                        || tile.getVisibility() != VISIBLE || tile.getAlpha() != 1 || !tile.getMatrix().isIdentity())
                    return super.drawChild(canvas, child, time);
            }
            for (int i = 0, at = cell.offset + RECTS; i < size; ++i, at += 4) {
                Home.Tile tile = (Home.Tile) cell.getChildAt(i);
                RectF dst = targets[count++];
                dst.set(icons[at], icons[at + 1], icons[at + 2], icons[at + 3]);
                canvas.drawBitmap(tile.item.image, null, dst, tilePaint);
            }
            return false;
        }
    }

    // Resolve the current binding at dispatch. A recycled cell never needs
    // to allocate listeners or retain an item from its previous row.
    private void openCell(View cell) {
        Home.Tile icon = (Home.Tile) ((FrameLayout) cell).getChildAt(0);
        if (icon.item == null) closeCategory();
        else h.launchFrom(icon.item, icon);
    }

    private boolean holdCell(View cell) {
        Item item = ((Home.Tile) ((FrameLayout) cell).getChildAt(0)).item;
        if (item != null && h.visible(item)) h.menu(item);
        return true;
    }

    private final OnClickListener openApp = this::openCell;
    private final OnLongClickListener holdApp = this::holdCell;

    private void group(LinearLayout row, int margin, String name, List<Item> apps, int[] plan, int at) {
        int cells = plan[at + CELLS];
        boolean hidden = cells == 0; // Only the concealed-app card has no members.
        LinearLayout unit = h.column();
        LinearLayout.LayoutParams slot = new LinearLayout.LayoutParams(side, -2);
        slot.setMarginStart(margin);
        row.addView(unit, slot);
        FrameLayout card = hidden ? new FrameLayout(h) : new IconCard();
        lenses.add(card, LibraryGlass.fill(night));
        unit.addView(card, side, side);
        int pad = layout[PAD], edge = layout[EDGE];
        if (hidden) {
            // Never build tiles, labels or accessibility nodes for concealed apps.
            TextView mask = label(h, "•••", 32);
            mask.setGravity(Gravity.CENTER);
            mask.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
            card.addView(mask);
            card.setContentDescription("Hidden apps");
            card.setOnClickListener(v -> h.catalog.privatePanel());
        }
        for (int i = 0; i < cells; i++) {
            IconCell cell = new IconCell(plan[at + OFFSETS + i]);
            card.addView(cell, new FrameLayout.LayoutParams(edge, edge, CORNERS[i]));
            if (i == plan[at + DIRECT]) {
                for (int j = 0, q = QUADRANTS; j < plan[at + MINIS]; j++, q += QUAD_WORDS) {
                    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(mini, mini, Gravity.START | Gravity.TOP);
                    lp.setMarginStart(layout[q + MINI_X]);
                    lp.topMargin = layout[q + MINI_Y];
                    cell.addView(tile(apps.get(layout[q + MINI_ITEM])), lp);
                }
                cell.setContentDescription("Open " + name + ", " + apps.size() + " apps");
                cell.setOnClickListener(v -> expand(name, apps));
            } else {
                Item app = apps.get(i);
                int q = QUADRANTS + i * QUAD_WORDS;
                FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(icon, icon,
                    CORNERS[layout[q + GLYPH_CORNER]]);
                if (layout[q + PAD_START] != 0)
                    lp.setMarginStart(pad);
                else
                    lp.setMarginEnd(pad);
                lp.topMargin = layout[q + PAD_TOP];
                lp.bottomMargin = layout[q + PAD_BOTTOM];
                Home.Tile iconView = tile(app);
                cell.addView(iconView, lp);
                cell.setContentDescription(app.name);
                cell.setOnClickListener(openApp);
                cell.setOnLongClickListener(holdApp);
            }
        }
        TextView text = label(h, name, 13);
        text.setGravity(Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        text.setLetterSpacing(.06f);
        text.setPadding(0, layout[CAPTION_TOP], 0, 0);
        // Reserve the caption and inter-row gap together. FreeSans' full
        // font bounds otherwise add extra space on every subsequent row.
        unit.addView(text, side, layout[CAPTION]);
    }

    // The expanded category keeps the shelf and its scroll position underneath.
    // Recycle whole rows, including the full-width heading, for large categories.
    private void expand(String name, List<Item> apps) {
        if (category != null || listing || !isAttachedToWindow())
            return;
        overview.resetEdge();
        int[] plan = categoryLayout(h.density, h.surface.gridColumns, root.getWidth(), h.surface.cellWidth,
            h.surface.cellHeight, h.surface.iconSize, apps.size());
        int columns = plan[0], width = plan[1], height = plan[2], edge = plan[3], y = plan[4];
        // Row zero is the title. Starts for rows 1..n follow the row count,
        // with a final exclusive end for the partially occupied last row.
        float[] widths = new float[columns];
        ListView panel = new ListView(h);
        panel.setDivider(null);
        panel.setItemsCanFocus(true);
        panel.setOverScrollMode(OVER_SCROLL_NEVER);
        panel.setVerticalScrollBarEnabled(false);
        panel.setClipToPadding(false);
        panel.setPadding(0, 0, 0, layout[CATEGORY_BOTTOM]);
        panel.setSelector(android.R.color.transparent);
        panel.setAdapter(new BaseAdapter() {
            public int getCount() { return plan[CATEGORY_ROWS]; }
            public Object getItem(int i) { return i == 0 ? name : apps.get(plan[CATEGORY_ROWS + i]); }
            public long getItemId(int i) { return i; }
            public int getViewTypeCount() { return 2; }
            public int getItemViewType(int i) { return i == 0 ? 0 : 1; }
            public View getView(int i, View old, ViewGroup parent) {
                if (i == 0) {
                    if (old != null) return old;
                    TextView title = label(h, name, 32);
                    title.setPaddingRelative(layout[TITLE_START], layout[TITLE_TOP], 0, layout[TITLE_BOTTOM]);
                    title.setContentDescription(name + ", back to App Library");
                    title.setOnClickListener(v -> closeCategory());
                    return title;
                }
                LinearLayout line = (LinearLayout) old;
                if (line == null) {
                    line = new LinearLayout(h);
                    for (int x = 0; x < columns; x++) {
                        FrameLayout app = new FrameLayout(h);
                        FrameLayout.LayoutParams glyph = new FrameLayout.LayoutParams(edge, edge, Gravity.CENTER_HORIZONTAL);
                        glyph.topMargin = y;
                        app.addView(tile(null), glyph);
                        app.setOnClickListener(openApp);
                        TextView caption = label(h, "", 13);
                        caption.setIncludeFontPadding(false);
                        caption.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
                        caption.setGravity(Gravity.CENTER);
                        app.addView(caption, new FrameLayout.LayoutParams(-1, -2, Gravity.BOTTOM));
                        line.addView(app, new LinearLayout.LayoutParams(0, height, 1));
                    }
                }
                // Resolve padding for the complete recycled row in one call.
                int first = plan[CATEGORY_ROWS + i], filled = plan[CATEGORY_ROWS + i + 1] - first;
                for (int x = 0; x < filled; ++x) {
                    FrameLayout cell = (FrameLayout) line.getChildAt(x);
                    TextView caption = (TextView) cell.getChildAt(1);
                    widths[x] = caption.getPaint().measureText(apps.get(first + x).name);
                }
                if (filled < columns) Arrays.fill(widths, filled, columns, 0);
                captionInsets(widths, width, h.density);
                for (int x = 0; x < columns; x++) {
                    FrameLayout cell = (FrameLayout) line.getChildAt(x);
                    Item item = x < filled ? apps.get(first + x) : null;
                    Home.Tile image = (Home.Tile) cell.getChildAt(0);
                    image.item = item;
                    image.invalidate();
                    TextView caption = (TextView) cell.getChildAt(1);
                    String title = item == null ? "" : item.name;
                    int inset = (int) widths[x];
                    caption.setPadding(inset, 0, inset, 0);
                    if (!TextUtils.equals(title, caption.getText())) caption.setText(title);
                    cell.setContentDescription(item == null ? null : item.name);
                    cell.setOnLongClickListener(item == null ? null : holdApp);
                    cell.setLongClickable(item != null);
                    cell.setFocusable(item != null);
                    cell.setImportantForAccessibility(item == null ? IMPORTANT_FOR_ACCESSIBILITY_NO
                                                                   : IMPORTANT_FOR_ACCESSIBILITY_AUTO);
                }
                return line;
            }
        });
        EdgeFrame cover = new EdgeFrame(panel);
        cover.addView(panel, new FrameLayout.LayoutParams(width, -2, Gravity.CENTER));
        cover.setOnClickListener(v -> closeCategory());
        cover.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        if (android.os.Build.VERSION.SDK_INT >= 28)
            cover.setAccessibilityPaneTitle(name);
        GestureDetector blanks = new GestureDetector(h, new GestureDetector.SimpleOnGestureListener() {
            private boolean blank;
            public boolean onDown(MotionEvent e) {
                blank = panel.pointToPosition((int) e.getX(), (int) e.getY()) == AdapterView.INVALID_POSITION;
                return true;
            }
            public boolean onSingleTapUp(MotionEvent e) { return blank && category == cover && closeCategory(); }
            public void onLongPress(MotionEvent e) {
                if (!blank || category != cover || !panel.isAttachedToWindow())
                    return;
                panel.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
                closeCategory();
            }
        });
        panel.setOnTouchListener((v, e) -> {
            blanks.onTouchEvent(e);
            return false;
        });
        category = cover;
        root.addView(cover);
        overview.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        cover.setAlpha(0);
        zoom(cover, h.reduced ? 1 : .8f);
        categoryTransition(true);
    }

    private static void zoom(View view, float factor) {
        view.setScaleX(factor);
        view.setScaleY(factor);
    }

    private void categoryTransition(boolean open) {
        if (categoryAnimation != null)
            categoryAnimation.cancel();
        EdgeFrame cover = category;
        overview.setVisibility(VISIBLE);
        // The header and the grid each have a screen-sized pivot in their
        // local coordinates. The backdrop only fades during this transition.
        float cx = h.surface.getWidth() / 2, cy = h.surface.getHeight() / 2;
        setPivotX(cx);
        setPivotY(cy);
        bar.setPivotX(cx);
        bar.setPivotY(cy);
        float initial = cover.getAlpha();
        categoryAnimation = ValueAnimator.ofFloat(initial, open ? 1 : 0);
        categoryAnimation.setDuration(h.reduced ? 0 : 300);
        categoryAnimation.addUpdateListener(a -> {
            if (category != cover)
                return;
            float t = (float) a.getAnimatedValue();
            cover.setAlpha(t);
            overview.setAlpha(1 - t);
            zoom(cover, h.reduced ? 1 : .8f + .2f * t);
            zoom(LibraryShelf.this, h.reduced ? 1 : 1 - .2f * t);
            zoom(bar, getScaleX());
            if (a.getAnimatedFraction() < 1)
                return;
            categoryAnimation = null;
            if (open) {
                overview.setVisibility(INVISIBLE);
            } else {
                root.removeView(cover);
                category = null;
                closingCategory = false;
                overview.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_AUTO);
            }
        });
        categoryAnimation.start();
    }

    boolean isCategoryOpen() { return category != null; }

    boolean closeCategory() {
        if (category == null)
            return false;
        if (!closingCategory) {
            closingCategory = true;
            categoryTransition(false);
        }
        return true;
    }

    boolean isListing() { return listing; }

    boolean backToGroups() {
        if (!listing)
            return false;
        setList(false, false);
        return true;
    }

    private static native long slideRows(int count, int pitch, int layers, int scroll, int padding,
        float shift, int covered, int height, boolean visible);
    private static native long layerRows(int rows, int pitch, int budget, int top, int bottom);

    // Keep the moving refraction mesh live. Discard temporary layers at
    // both endpoints, including a cancelled swipe or a direct panel reset.
    void sliding(boolean moving, float x) {
        lenses.translation(moving ? x : 0);
        if (!isHardwareAccelerated() || cached == moving) return;
        cached = moving;
        if (moving) {
            int pitch = rowPitch();
            int layers = h.reduced ? 0 : LibraryGlass.slideLayers(h.surface.getWidth(),
                h.surface.getHeight(), span, pitch);
            cacheHome = (layers & 0x10000) != 0;
            // A dismissal may start far down the shelf. Keep the same range
            // until release even if a fling or rebound continues underneath.
            int height = isLaidOut() ? getHeight() : h.surface.getHeight() - h.surface.top;
            long range = layers == 0 ? 0 : slideRows(stack.getChildCount(), pitch, layers,
                getScrollY(), getPaddingTop(), lenses.getTranslationY(), coveredTop(), height,
                getVisibility() == VISIBLE);
            firstLayer = (int) (range >>> 32);
            endLayer = (int) range;
        }
        int layer = moving ? LAYER_TYPE_HARDWARE : LAYER_TYPE_NONE;
        if (cacheHome) h.slots.setLayerType(layer, null);
        for (int i = firstLayer; i < endLayer; ++i)
            stack.getChildAt(i).setLayerType(layer, null);
    }

    int coveredTop() {
        Bitmap soft = h.surface.softened;
        return aligned || (blurHeader && soft != null && !soft.hasAlpha()) ? bar.getBottom() : 0;
    }

    void backdrop(boolean stationary, boolean changed) {
        if (changed)
            headerShade.invalidate();
        if (stationary != aligned) {
            aligned = stationary;
            overview.invalidate();
        }
    }

    // The parent already reserves the system inset. Keep the gradient in
    // screen coordinates, independent of the field width and both scrollers.
    private void addHeaderShade(int fieldBottom) {
        int height = layout[SHADE];
        blurHeader = h.blur() || h.frost();
        headerShade = new View(h) {
            final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);

            Bitmap sample;

            @Override
            protected void onDraw(Canvas canvas) {
                if (h.fast()) return;
                Bitmap source = blurHeader ? h.surface.softened : null;
                if (source != null && source.isRecycled())
                    source = null;
                if (source != sample || paint.getShader() == null) {
                    sample = source;
                    if (source == null) {
                        paint.setColorFilter(null);
                        paint.setShader(new LinearGradient(0, -h.surface.top, 0, height,
                            0xcc0c0c0c, Color.TRANSPARENT, Shader.TileMode.CLAMP));
                    } else {
                        BitmapShader wallpaper = new BitmapShader(source, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP);
                        Matrix transform = new Matrix();
                        transform.setScale((float) h.surface.getWidth() / source.getWidth(),
                            (float) h.surface.getHeight() / source.getHeight());
                        transform.postTranslate(-h.surface.left, -h.surface.top);
                        wallpaper.setLocalMatrix(transform);
                        Shader fade = new LinearGradient(0, fieldBottom, 0, height,
                            Color.WHITE, Color.TRANSPARENT, Shader.TileMode.CLAMP);
                        paint.setShader(new ComposeShader(wallpaper, fade, PorterDuff.Mode.DST_IN));
                        paint.setColorFilter(new PorterDuffColorFilter(0x66000000, PorterDuff.Mode.SRC_ATOP));
                    }
                }
                canvas.drawRect(0, 0, getWidth(), getHeight(), paint);
            }
            @Override
            public boolean onTouchEvent(MotionEvent e) {
                // Covered apps must not launch through the opaque header.
                return e.getY() < fieldBottom;
            }
        };
        headerShade.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        overview.addView(headerShade, -1, height);
    }

    void attach(LinearLayout box, EditText input, FrameLayout results, Home.Library list, GridView grid) {
        body = results;
        field = input;
        this.results = grid;
        root = new FrameLayout(h);
        View.OnKeyListener typeToSearch = (v, code, event) -> {
            if (listing || category != null || event.getAction() != KeyEvent.ACTION_DOWN
                || event.isCtrlPressed() || event.isAltPressed() || event.isMetaPressed())
                return false;
            int cp = event.getUnicodeChar();
            return cp > 0 && !Character.isWhitespace(cp) && !Character.isSpaceChar(cp)
                && !Character.isISOControl(cp) && field.requestFocus() && field.dispatchKeyEvent(event);
        };
        box.setOnKeyListener(typeToSearch);
        root.setOnKeyListener(typeToSearch);
        overview = new EdgeFrame(null);
        root.setFocusableInTouchMode(true);
        box.addView(root, new LinearLayout.LayoutParams(-1, 0, 1));
        root.addView(overview);
        root.requestFocus();
        int top = layout[TOP], fieldBottom = layout[FIELD_BOTTOM];
        // Padding preserves the first row origin but lets later rows scroll
        // underneath the fixed header instead of clipping at its lower edge.
        // Older ScrollViews can omit bottom padding from the scroll range
        // with clipping off. Count it as part of the content on those devices.
        int end = layout[BOTTOM];
        boolean legacy = android.os.Build.VERSION.SDK_INT < 30;
        if (legacy) stack.setPadding(0, 0, 0, end);
        setPadding(0, layout[SHELF_TOP], 0, legacy ? 0 : end);
        overview.addView(this, -1, -1);
        overview.addView(body, -1, -1);
        body.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        body.setAlpha(0);
        body.setVisibility(GONE);

        addHeaderShade(fieldBottom);
        bar = new FrameLayout(h);
        FrameLayout.LayoutParams header = new FrameLayout.LayoutParams(span, layout[FIELD_HEIGHT], Gravity.CENTER_HORIZONTAL);
        header.topMargin = top;
        overview.addView(bar, header);
        mode = label(h, "Cancel", 14);
        mode.setIncludeFontPadding(false);
        mode.setLetterSpacing(.0125f);
        mode.setTranslationY(.35f * h.density);
        mode.setPadding(layout[INSET], 0, layout[INSET], 0);
        mode.setGravity(Gravity.CENTER);
        mode.setOnClickListener(v -> {
            if (mode.getAlpha() == 1)
                backToGroups();
        });
        mode.measure(0, 0);
        cancelWidth = Math.min(span / 2, mode.getMeasuredWidth());
        mode.setAlpha(0);
        mode.setVisibility(INVISIBLE);
        bar.addView(mode, new FrameLayout.LayoutParams(cancelWidth, -1, Gravity.END));
        field.setHint("");
        field.setContentDescription("Search App Library");
        field.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        field.setImeOptions(EditorInfo.IME_ACTION_SEARCH | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        field.setTypeface(h.art.font);
        field.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        field.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 18);
        field.setTextColor(h.look.color(Look.PEBBLE, Color.WHITE));
        field.setLetterSpacing(.045f);
        field.setCursorVisible(false);
        field.setShowSoftInputOnFocus(false);
        field.setMinHeight(0);
        field.setPaddingRelative(layout[FIELD_START], 0, layout[INSET], 0);
        if (h.fast() && h.look.get(Look.SEARCH,Look.MODE)==Look.ORIGINAL) {
            field.setBackground(h.rounded(Surface.FAST_CARD, 16));
        } else {
            int color = night ? 0x80434343 : 0x66ffffff;
            GradientDrawable glass = GlassPane.abovePanel(h, field,
                h.glass.launcher() ? LauncherRim.wallpaper(h) : color, h.dp(24), .3f, 0x66000000);
            glass.setStroke(layout[RULE], 0x5bffffff);
            field.setBackground(glass);
        }
        bar.addView(field, new FrameLayout.LayoutParams(span, -1, Gravity.START));
        hint = label(h, "App Library", 18);
        hint.setIncludeFontPadding(false);
        hint.setLetterSpacing(.045f);
        hint.setTranslationY(-h.density * .35f);
        // The shared search vector includes a transparent border. Expand
        // its artwork while keeping the same layout box and text origin.
        Drawable glyph = h.getDrawable(R.drawable.search).mutate();
        glyph.setTint(Color.WHITE);
        Drawable lens = new InsetDrawable(glyph, -h.dp(2.5f), -h.dp(2), -h.dp(2.25f), -h.dp(2));
        lens.setBounds(0, 0, h.dp(17), h.dp(18));
        hint.setCompoundDrawablesRelative(lens, null, null, null);
        hint.setCompoundDrawablePadding(h.dp(9));
        hint.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        bar.addView(hint, new FrameLayout.LayoutParams(-2, -1, Gravity.START));
        hint.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) ->
            positionHint(listing, 0, mode.getAlpha(), body.getAlpha(), field.getLayoutParams().width));
        // A 16dp clear glyph, inset 12dp, inside a full-height hit area.
        View clear = new View(h) {
            private final Path shape = new Path();
            private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
            private final float[] glyph = new float[8]; // Center, radius, stroke, diagonal bounds.
            @Override
            protected void onSizeChanged(int width, int height, int oldWidth, int oldHeight) {
                clearGlyph(glyph, width, height, layout[CLEAR_SIZE], layout[INSET],
                    getLayoutDirection() == LAYOUT_DIRECTION_RTL);
                shape.rewind();
                shape.addCircle(glyph[0], glyph[1], glyph[2], Path.Direction.CW);
                Path cross = new Path(), outline = new Path();
                cross.moveTo(glyph[4], glyph[5]);
                cross.lineTo(glyph[6], glyph[7]);
                cross.moveTo(glyph[4], glyph[7]);
                cross.lineTo(glyph[6], glyph[5]);
                paint.setStyle(Paint.Style.STROKE);
                paint.setStrokeCap(Paint.Cap.ROUND);
                paint.setStrokeWidth(glyph[3]);
                paint.getFillPath(cross, outline);
                shape.op(outline, Path.Op.DIFFERENCE);
                paint.setStyle(Paint.Style.FILL);
                paint.setColor(Color.WHITE);
            }
            @Override
            protected void onDraw(Canvas canvas) {
                canvas.drawPath(shape, paint);
            }
        };
        clear.setContentDescription("Clear search");
        clear.setOnClickListener(v -> field.getText().clear());
        clear.setVisibility(GONE);
        bar.addView(clear, new FrameLayout.LayoutParams(layout[FIELD_HEIGHT], -1, Gravity.END));
        field.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) ->
            clear.setTranslationX(v.getLayoutDirection() == LAYOUT_DIRECTION_RTL ? l : r - span));
        field.setOnFocusChangeListener((v, on) -> {
            if (on)
                setList(true, true);
            else if (listing && isAttachedToWindow() && hasWindowFocus())
                setList(false, false);
        });
        field.setOnClickListener(v -> {
            if (listing && field.isCursorVisible())
                keyboard.showSoftInput(field, 0);
            else
                setList(true, true);
        });

        list.forceRows = true;
        Index index = new Index(grid, list.source, h.surface.top + fieldBottom);
        grid.setTag(index);
        grid.setVerticalScrollBarEnabled(false);
        grid.setOverScrollMode(OVER_SCROLL_NEVER);
        grid.setPaddingRelative(layout[LIST_START], layout[LIST_TOP], layout[LIST_END], end);
        FrameLayout.LayoutParams railBounds = new FrameLayout.LayoutParams(-2, -1, Gravity.END);
        railBounds.topMargin = fieldBottom;
        body.addView(index, railBounds);
        list.filter("", grid);
        View empty = grid.getEmptyView();
        if (empty instanceof TextView) {
            TextView message = (TextView) empty;
            message.setGravity(Gravity.TOP | Gravity.CENTER_HORIZONTAL);
            message.setPadding(layout[CLEAR_SIZE], layout[EMPTY_TOP], layout[CLEAR_SIZE], 0);
            message.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 20);
            message.setTextColor(0xeeffffff);
            Drawable symbol = h.getDrawable(R.drawable.search).mutate();
            symbol.setBounds(0, 0, layout[EMPTY_SIZE], layout[EMPTY_SIZE]);
            message.setCompoundDrawables(null, symbol, null, null);
        }
        field.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int a, int b, int c) {}
            public void afterTextChanged(Editable t) {}
            public void onTextChanged(CharSequence s, int a, int b, int c) {
                boolean query = s.length() > 0;
                hint.setTextColor(query ? Color.TRANSPARENT : Color.WHITE);
                clear.setVisibility(query ? VISIBLE : GONE);
                field.setPaddingRelative(layout[FIELD_START], 0, layout[query ? FIELD_CLEAR : INSET], 0);
                index.setVisibility(query ? GONE : VISIBLE);
                grid.setSelection(0);
                if (empty instanceof TextView && query && list.getCount() == 0) {
                    SpannableStringBuilder text = new SpannableStringBuilder("No Results for “");
                    text.append(s.toString()).append("”\n");
                    int offset = text.length();
                    text.append("Check the spelling or try a new search");
                    text.setSpan(new android.text.style.RelativeSizeSpan(.75f), offset, text.length(), 0);
                    ((TextView) empty).setText(text);
                }
            }
        });
    }

    private static native int searchFrame(float[] out, boolean list, float progress, float mode,
        float body, int initial, int span, int cancel, int hint, int inset, boolean rtl);
    private final float[] search = new float[3]; // Cancel alpha, results alpha, hint translation.

    private int positionHint(boolean list, float progress, float from, float opacity, int initial) {
        int width = searchFrame(search, list, progress, from, opacity, initial, span, cancelWidth,
            hint.getWidth(), layout[INSET], hint.getLayoutDirection() == LAYOUT_DIRECTION_RTL);
        hint.setTranslationX(search[2]);
        return width;
    }

    private void setList(boolean list, boolean typing) {
        if (category != null || listing == list)
            return;
        listing = list;
        if (searchAnimation != null)
            searchAnimation.cancel();
        if (!list) {
            overview.resetEdge();
            root.requestFocus();
            field.clearFocus();
            // Clearing an already empty field would refilter and rebind
            // the entire alphabetical list during the closing animation.
            if (field.length() != 0) field.setText("");
            else results.setSelection(0);
            keyboard.hideSoftInputFromWindow(field.getWindowToken(), 0);
        }
        field.setCursorVisible(false);
        float from = mode.getAlpha(), opacity = body.getAlpha();
        if (!list && from == 0 && opacity == 0) {
            body.setVisibility(GONE);
            mode.setVisibility(INVISIBLE);
            setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_AUTO);
            setAlpha(1);
            return;
        }
        mode.setVisibility(VISIBLE);
        body.setVisibility(VISIBLE);
        setVisibility(VISIBLE);
        setImportantForAccessibility(list ? IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS
                                          : IMPORTANT_FOR_ACCESSIBILITY_AUTO);
        body.setImportantForAccessibility(list ? IMPORTANT_FOR_ACCESSIBILITY_AUTO
                                              : IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        int initial = field.getLayoutParams().width;
        searchAnimation = ValueAnimator.ofFloat(0, 1);
        searchAnimation.setDuration(h.reduced ? 0 : 300);
        searchAnimation.addUpdateListener(a -> {
            float progress = a.getAnimatedFraction();
            int width = positionHint(list, progress, from, opacity, initial);
            mode.setAlpha(search[0]);
            body.setAlpha(search[1]);
            setAlpha(1 - search[1]);
            if (field.getLayoutParams().width != width) {
                field.getLayoutParams().width = width;
                field.requestLayout();
            }
            if (progress >= 1) {
                searchAnimation = null;
                if (list) {
                    scrollTo(0, 0);
                    setVisibility(INVISIBLE);
                    field.setCursorVisible(true);
                    if (typing && field.isAttachedToWindow() && field.hasFocus())
                        keyboard.showSoftInput(field, 0);
                } else {
                    mode.setVisibility(INVISIBLE);
                    body.setVisibility(GONE);
                    results.setSelection(0);
                }
            }
        });
        searchAnimation.start();
    }

    // Protocol shared with native/shelf.h. Only child scroll queries need
    // a copy of the current anchor on the Java side.
    private static final int NONE = 0, BLOCK = 1, GROUPS = 2, LIST = 3;
    private static final int TRACK = -1, PASS = 0, CANCEL_CHILD = 2, TRANSLATE = 4,
        PREVIEW = 8, RELEASE = 16, SPRING = 32, OPEN = 64;
    private static native int targetAt(float x, float y, boolean closing, boolean category,
        boolean panel, boolean listing, boolean body, boolean results, boolean rail, int barBottom,
        float left, float top, float right, float bottom);
    private static native int edgeBytes();
    private static native void resetPull(ByteBuffer state);
    private static native int edgeTouch(ByteBuffer state, float[] out, int action, int target,
        float x, float y, boolean canScroll, boolean reduced, int slop, int pullDistance, float opacity);
    private static native int handoff(ByteBuffer state, float[] out, float anchor, float y);
    private static native float rebound(ByteBuffer state, boolean attached);

    // The same signed displacement applies to the grouped grid, A–Z and
    // expanded categories. Only the top edge of the grouped grid previews A–Z.
    private final class EdgeFrame extends FrameLayout {
        private final ListView panel;
        private View scroll;
        private float childY;
        private boolean tracking;
        private final ByteBuffer state = ByteBuffer.allocateDirect(edgeBytes());
        private final float[] effect = new float[2]; // Displacement and preview alpha.
        private final int pullDistance = layout[PULL];

        EdgeFrame(ListView panel) {
            super(LibraryShelf.this.h);
            this.panel = panel;
        }

        @Override
        protected boolean drawChild(Canvas c, View child, long time) {
            // The opaque part of the search header repeats the same dimmed
            // wallpaper as the backdrop. Skip both it and the rows behind
            // it, keeping the fade below the bar and the bar itself intact.
            // During a slide the header itself must move. Its fully opaque
            // strip still covers the rows underneath inside the alpha group.
            if (panel != null || child == bar || (child == headerShade ? !aligned : coveredTop() == 0))
                return super.drawChild(c, child, time);
            int save = c.save();
            c.clipRect(0, bar.getBottom(), getWidth(), getHeight());
            boolean more = super.drawChild(c, child, time);
            c.restoreToCount(save);
            return more;
        }

        @Override
        protected void onLayout(boolean changed, int l, int t, int r, int b) {
            super.onLayout(changed, l, t, r, b);
            if (panel != null) {
                // Center short categories on the display. Keep taller ones
                // entirely inside the space available below the system inset.
                int top = categoryTop(h.surface.getHeight(), h.surface.top, getHeight(), panel.getHeight());
                panel.offsetTopAndBottom(top - panel.getTop());
            }
        }

        private int scrollTarget(float x, float y) {
            Index rail = panel == null && listing ? (Index) results.getTag() : null;
            float left = 0, top = 0, right = 0, bottom = 0;
            if (panel != null) {
                left = panel.getX();
                top = panel.getY();
                right = left + panel.getWidth();
                bottom = top + panel.getHeight();
            } else if (rail != null) {
                left = rail.getLeft();
                top = rail.getTop() + rail.origin;
                right = rail.getRight();
                bottom = top + rail.step * positions.length;
            }
            int target = targetAt(x, y, closingCategory, category != null, panel != null,
                listing, body.getVisibility() == VISIBLE, rail != null && results.isShown(),
                rail != null && rail.getVisibility() == VISIBLE, bar.getBottom(), left, top, right, bottom);
            scroll = target == GROUPS ? LibraryShelf.this : target == LIST
                ? (panel != null ? panel : results) : null;
            return target;
        }

        private void translate(float amount) {
            if (h.reduced)
                return;
            if (panel != null) {
                panel.setTranslationY(amount);
            } else {
                lenses.setTranslationY(amount);
                body.setTranslationY(amount);
            }
        }

        private void preview(float opacity) {
            body.setVisibility(opacity > 0 ? VISIBLE : GONE);
            body.setAlpha(opacity);
            LibraryShelf.this.setAlpha(1 - opacity);
        }

        private final Runnable spring = new Runnable() {
            @Override public void run() {
                float value = rebound(state, isAttachedToWindow());
                translate(value);
                if (value != 0)
                    postOnAnimation(this);
            }
        };

        private void resetEdge() {
            removeCallbacks(spring);
            resetPull(state);
            tracking = false;
            translate(0);
            scroll = null;
        }

        private void cancelChild(MotionEvent event) {
            MotionEvent cancel = MotionEvent.obtain(event);
            cancel.setAction(MotionEvent.ACTION_CANCEL);
            super.dispatchTouchEvent(cancel);
            cancel.recycle();
        }

        @Override
        public boolean dispatchTouchEvent(MotionEvent event) {
            int action = event.getActionMasked();
            float y = event.getY();
            boolean canScroll = action == MotionEvent.ACTION_MOVE && scroll != null && y != childY
                && scroll.canScrollVertically(y > childY ? -1 : 1);
            int actions;
            if (tracking && action == MotionEvent.ACTION_MOVE) {
                // A tracked child owns the drag until it runs out of content.
                // Keep just its most recent anchor, including on reversal.
                if (canScroll || y == childY) {
                    childY = y;
                    return super.dispatchTouchEvent(event);
                }
                actions = handoff(state, effect, childY, y);
            } else {
                float x = event.getX();
                int target = action == MotionEvent.ACTION_DOWN ? scrollTarget(x, y) : NONE;
                actions = edgeTouch(state, effect, action, target, x, y, canScroll, h.reduced,
                    slop, pullDistance, action == MotionEvent.ACTION_UP ? body.getAlpha() : 0);
            }
            tracking = actions == TRACK && action == MotionEvent.ACTION_MOVE;
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                // ScrollView can own an empty-space tap from DOWN and
                // never get another intercept callback for this stream.
                if (panel == null) finishContact();
                scroll = null;
            }
            if (actions == TRACK)
                childY = y;
            if (actions <= PASS)
                return super.dispatchTouchEvent(event);
            if ((actions & CANCEL_CHILD) != 0) {
                cancelChild(event);
                scroll = null;
            }
            if ((actions & (CANCEL_CHILD | RELEASE)) != 0)
                removeCallbacks(spring);
            if ((actions & TRANSLATE) != 0)
                translate(effect[0]);
            if ((actions & SPRING) != 0)
                postOnAnimation(spring);
            if ((actions & OPEN) != 0 && field.requestFocus())
                setList(true, true);
            else if ((actions & PREVIEW) != 0)
                preview(effect[1]);
            return true;
        }

        @Override
        protected void onDetachedFromWindow() {
            resetEdge();
            super.onDetachedFromWindow();
        }
    }

    // Keep software layers local to a screenful. A row is redrawn by
    // Android when one of its icons changes, including a live clock.
    private static native long canvasBand(int count, int pitch, int capacity, int top, int height, int previous);
    private static native void canvasRows(int[] out, int count, int pitch, int limit, int scroll,
        int padding, int height, int first, int end);
    private int[] rows;
    private int rowBudget;
    int rowPitch() { return layout[PITCH]; }

    void trimRows(int limit) {
        // Never populate a new band under memory pressure.
        if (rowBudget > limit) cacheRows(0);
    }

    void cacheRows(int limit) {
        if (rowBudget == limit) return;
        if (rows == null) rows = new int[12];
        updateRows(getScrollY(), limit);
    }

    private static final int BEGIN = 0, SAMPLE = 1, INTERCEPT = 2, FINISH = 3, SCROLLED = 4;
    private static final int ACTIVE = 1, FOLLOW = 2, END = 4, SCROLL_TO = 8, SCROLL_BY = 16;
    private static native long contactStep(ByteBuffer state, int event, int x, int y,
        int scroll, int slop, int height, boolean follow);
    // Mirror two bits to skip JNI on ordinary moves and fling frames.
    private int contact;
    private boolean adjusting;
    static native int clockDelay(long down);
    static native boolean clockOverlap(long tick, long down);
    private static native int follow(int dx, int previous, int dy, int slop);
    private static native int takeover(int down, int y, int slop, int height);

    private void finishContact() {
        if (contact != 0) adjustContact(FINISH, null, false);
    }

    private void adjustContact(int event, MotionEvent motion, boolean follow) {
        long effect = contactStep(overview.state, event, motion == null ? 0 : (int) motion.getX(),
            motion == null ? 0 : (int) motion.getY(), getScrollY(), slop, getHeight(), follow);
        int flags = (int)(effect >>> 32);
        contact = flags & (ACTIVE | FOLLOW);
        if ((flags & SCROLL_TO) != 0) {
            adjusting = contact != 0;
            scrollTo(0, (int)effect);
            adjusting = false;
        }
        if ((flags & END) != 0) h.endShelfContact();
        if ((flags & SCROLL_BY) != 0) scrollBy(0, (int)effect);
    }

    @Override public boolean onInterceptTouchEvent(MotionEvent event) {
        boolean intercept = super.onInterceptTouchEvent(event);
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            finishContact();
            if (!intercept) {
                // Android resumes batching on UP or CANCEL. Reduced motion
                // still receives the prompt dispatch, without the preview.
                boolean direct = h.powerBudget.direct && h.beginShelfContact(event.getDownTime())
                    && event.getPointerCount() == 1 && event.isFromSource(InputDevice.SOURCE_TOUCHSCREEN);
                if (direct) requestUnbufferedDispatch(event);
                adjustContact(BEGIN, event, direct && !h.reduced);
            }
        } else if (action != MotionEvent.ACTION_MOVE || event.getPointerCount() != 1) {
            finishContact();
        } else if (contact != 0 && intercept) {
            adjustContact(INTERCEPT, event, false);
        } else if ((contact & FOLLOW) != 0) {
            adjustContact(SAMPLE, event, false);
        }
        return intercept;
    }

    private void updateRows(int y, int limit) {
        canvasRows(rows, stack.getChildCount(), rowPitch(), limit, y, getPaddingTop(),
            h.surface.getHeight(), rows[0], rows[1]);
        rowBudget = rows[1] - rows[0];
        // Two release runs, then two acquisition runs. Never walk retained rows.
        for (int run = 4; run < 12; run += 2) {
            int type = run < 8 ? LAYER_TYPE_NONE : LAYER_TYPE_SOFTWARE;
            for (int i = rows[run]; i < rows[run + 1]; ++i)
                stack.getChildAt(i).setLayerType(type, null);
        }
    }

    @Override
    protected void onScrollChanged(int x, int y, int oldX, int oldY) {
        super.onScrollChanged(x, y, oldX, oldY);
        // The view may own the stream from DOWN on an empty part of the list.
        if (!adjusting && contact != 0)
            adjustContact(SCROLLED, null, false);
        // A partial software damage rectangle can force Android to lock
        // both window buffers and copy the previous frame. This list covers
        // almost the whole window, so redraw the narrow fixed margins too.
        // In Aero only do this while the wallpaper is a single cached blit.
        if (h.powerBudget.direct && (!h.lite() || h.fast() || (h.aero() && h.panels.cachedBackdrop()))
                && getHeight() >= h.panels.getHeight() * 3 / 4)
            h.panels.invalidate();
        if (rowBudget > 0 && (y < rows[2] || y > rows[3])) updateRows(y, rowBudget);
        // A fling can move ScrollView during draw, after the tree's pre-draw.
        if (lenses != null)
            lenses.scrolled();
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        lenses.attach();
    }

    @Override
    protected void onDetachedFromWindow() {
        finishContact();
        cacheRows(0);
        sliding(false, 0);
        lenses.detach();
        if (searchAnimation != null)
            searchAnimation.cancel();
        if (categoryAnimation != null)
            categoryAnimation.cancel();
        super.onDetachedFromWindow();
    }

    private static final int RAIL_REJECT = -1, RAIL_RESET = -3;
    private static native int railLabels(float[] labels, int pitch, int ascent, int gutter);
    private static native void measureRail(float[] out, int count, int available, int full, int pitch, int inset);
    private static native int touchRail(int action, float y, float step, int count, int last, int ascent, int pitch);
    private static native int jumpRail(int[] positions, int current, boolean next);

    // Keep one adapter position per app. A heading belongs to the first row
    // in its bucket, so selection, long press and IME actions still use Item.
    private final class Index extends View {
        final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        final GridView grid;
        final String[] headings;
        final int[] profile = layout;
        final float[] rail = new float[2];
        final float[] labels; // LTR center, RTL center, then unscaled baselines.
        final int ascent, pitch, railWidth, screenTop;
        int last = -1;
        float step, origin, scale;

        Index(GridView grid, List<Item> apps, int screenTop) {
            super(LibraryShelf.this.h);
            this.grid = grid;
            this.screenTop = screenTop;
            headings = new String[positions.length];
            labels = new float[2 + positions.length];
            paint.setTypeface(h.art.font);
            paint.setTextSize(h.density * 10.75f);
            paint.setTextAlign(Paint.Align.CENTER);
            paint.setColor(Color.WHITE);
            pitch = layout[RAIL_PITCH];
            ascent = layout[RAIL_ASCENT];
            for (int i = 0; i < positions.length; ++i) {
                String section = apps.get(positions[i]).section;
                headings[i] = section == null ? "#" : section;
                labels[2 + i] = paint.measureText(headings[i]);
            }
            railWidth = railLabels(labels, pitch, ascent, layout[HEADING_PAD]);
            setContentDescription("Jump to letter");
            setFocusable(positions.length != 0);
        }
        String heading(int position) {
            int i = Arrays.binarySearch(positions, position);
            return i < 0 ? null : headings[i];
        }
        @Override
        public void onInitializeAccessibilityNodeInfo(AccessibilityNodeInfo info) {
            super.onInitializeAccessibilityNodeInfo(info);
            info.setScrollable(positions.length > 1);
            info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_FORWARD);
            info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_BACKWARD);
        }
        @Override
        public boolean performAccessibilityAction(int action, android.os.Bundle args) {
            if (action != AccessibilityNodeInfo.ACTION_SCROLL_FORWARD
                && action != AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD)
                return super.performAccessibilityAction(action, args);
            boolean next = action == AccessibilityNodeInfo.ACTION_SCROLL_FORWARD;
            int row = jumpRail(positions, grid.getFirstVisiblePosition(), next);
            if (row < 0)
                return false;
            grid.setSelectionFromTop(row, 0);
            setContentDescription("Jump to letter, " + heading(row));
            return true;
        }
        @Override
        protected void onMeasure(int w, int height) {
            // The IME clips the lower part of the rail. Its appearance must
            // not compress the alphabet, skip sections or remap touch targets.
            int available = MeasureSpec.getSize(height);
            measureRail(rail, positions.length, available, h.surface.getHeight() - screenTop, pitch, layout[RAIL_INSET]);
            step = rail[0];
            origin = rail[1];
            scale = step / pitch;
            setMeasuredDimension(resolveSize(railWidth, w), available);
        }
        @Override
        protected void onDraw(Canvas c) {
            c.save();
            c.translate(labels[getLayoutDirection() == LAYOUT_DIRECTION_RTL ? 1 : 0], origin);
            c.scale(scale, scale);
            for (int i = 0; i < positions.length; i++)
                c.drawText(headings[i], 0, labels[2 + i], paint);
            c.restore();
        }
        @Override
        public boolean onTouchEvent(MotionEvent e) {
            if (!listing || getVisibility() != VISIBLE)
                return false;
            int hit = touchRail(e.getActionMasked(), e.getY() - origin, step, positions.length, last, ascent, pitch);
            if (hit == RAIL_REJECT)
                return false;
            if (hit == RAIL_RESET)
                last = -1;
            if (hit >= 0) {
                last = hit;
                grid.smoothScrollBy(0, 0);
                grid.setSelectionFromTop(positions[hit], 0);
                performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            }
            return true;
        }
    }

    static View resultRow(Home home, ViewGroup parent, View old, Item item, int position, int count) {
        Index index = parent.getTag() instanceof Index ? (Index) parent.getTag() : null;
        Result cell = old instanceof Result ? (Result) old : new Result(home, index == null ? profile(home) : index.profile);
        String section = index != null && index.getVisibility() == VISIBLE
            ? index.heading(position) : null;
        if (section != null && !TextUtils.equals(section, cell.heading.getText()))
            cell.heading.setText(section);
        cell.heading.setVisibility(section == null ? GONE : VISIBLE);
        cell.image.item = item;
        cell.image.invalidate();
        if (!TextUtils.equals(item.name, cell.name.getText())) cell.name.setText(item.name);
        cell.rule.setVisibility(position + 1 < count ? VISIBLE : INVISIBLE);
        return cell;
    }

    private static final class Result extends LinearLayout {
        final TextView heading, name;
        final Home.Tile image;
        final View rule;
        Result(Home h, int[] layout) {
            super(h);
            setOrientation(VERTICAL);
            int size = layout[RESULT_SIZE];
            heading = label(h, "", 16);
            heading.setTypeface(h.art.bold);
            heading.setGravity(Gravity.START | Gravity.TOP);
            heading.setPaddingRelative(layout[RESULT_INSET], layout[HEADING_PAD], 0, layout[HEADING_PAD]);
            if (android.os.Build.VERSION.SDK_INT >= 28)
                heading.setAccessibilityHeading(true);
            addView(heading, -1, layout[HEADING_HEIGHT]);
            FrameLayout line = new FrameLayout(h);
            addView(line, -1, layout[RESULT_HEIGHT]);
            image = h.new Tile();
            image.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
            FrameLayout.LayoutParams tile = new FrameLayout.LayoutParams(size, size, Gravity.START | Gravity.CENTER_VERTICAL);
            tile.setMarginStart(layout[RESULT_INSET]);
            line.addView(image, tile);
            name = label(h, "", 16);
            name.setIncludeFontPadding(false);
            name.setLetterSpacing(.035f);
            name.setTranslationY(.4f * h.density);
            name.setPaddingRelative(layout[RESULT_TEXT], 0, layout[INSET], 0);
            line.addView(name, -1, -1);
            rule = new View(h);
            rule.setBackgroundColor(0x48c5c5c5);
            FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-1, layout[RULE], Gravity.BOTTOM);
            lp.setMarginStart(layout[RESULT_TEXT]);
            line.addView(rule, lp);
        }
    }
}
