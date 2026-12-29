// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import static org.glassyass.launcher.Home.Item;

import android.animation.ValueAnimator;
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

final class LibraryShelf extends SpringScroll {
    // One native profile for the overview, search header and recycled rows.
    private static final int PAD = 0, EDGE = 1, CAPTION = 4, PITCH = 5,
        TOP = 6, FIELD_BOTTOM = 7, SHADE = 8, LIST_TOP = 9, SHELF_TOP = 10, BOTTOM = 11,
        LIST_START = 12, LIST_END = 13, EMPTY_TOP = 14, RESULT_SIZE = 15,
        RESULT_HEIGHT = 16, RESULT_INSET = 17, RESULT_TEXT = 18, CAPTION_TOP = 19,
        HEADING_PAD = 20, HEADING_HEIGHT = 21, INSET = 22, RULE = 23, RAIL_PITCH = 24,
        RAIL_ASCENT = 25, RAIL_INSET = 26, PULL = 27, FIELD_START = 28,
        CLEAR_SIZE = 30, EMPTY_SIZE = 31, CATEGORY_BOTTOM = 32, TITLE_START = 33,
        TITLE_TOP = 34, TITLE_BOTTOM = 35, FIELD_HEIGHT = 36, SCROLL_BOTTOM = 65,
        CANCEL_MAX = 66, FIELD_COLOR = 67, CARD_COLOR = 68, BROWSE = 69, QUERY = 74,
        PREVIEW_LTR = 79, PREVIEW_RTL = 95, PROFILE = 111;
    private static final boolean LEGACY_SCROLL = android.os.Build.VERSION.SDK_INT < 30;
    private static final int[] CORNERS = {Gravity.START | Gravity.TOP, Gravity.END | Gravity.TOP,
        Gravity.START | Gravity.BOTTOM, Gravity.END | Gravity.BOTTOM};
    // Reuse the construction-only quadrant slots after the native icon plan.
    private static final int BAND = 37, RIMS = 54, MAX_ICONS = 7;
    private static final int CATEGORY_ROWS = 5;
    private static final int LENS_X = 2, LENS_Y = 3, LENS_RIGHT = 61, LENS_WIDTH = 62,
        LENS_HEIGHT = 63, LENS_GAP = 64;
    private static native void iconPlan(int[] plan, int first);
    private static native int[] metrics(int[] out, int[] groups, int columns, float density, int width, int top, int bottom,
        int left, int right, int cellWidth, int cellHeight, int icon, int side, int span, int mini, boolean legacy, boolean night,
        float caption, float body, float field);
    private static native int[] categoryLayout(float density, int columns, int root,
        int cellWidth, int cellHeight, int icon, int count);
    private static native void clearGlyph(float[] out, int width, int height, int size, int inset, boolean rtl);
    private static native int categoryTop(int screen, int inset, int available, int height);
    private static native int[] customGrid(int width, int icon, float density, int columns, int percent);
    private static float captionSize(Home h) {
        return h.sp(13) * (h.look.v[Look.FONT] / 100f);
    }
    private static int[] profile(Home h, int[] layout, int[] groups, int[] grid) {
        Surface s = h.surface;
        return metrics(layout, groups, grid[0], h.density, s.getWidth(), s.top, s.bottom, s.left, s.right,
            s.cellWidth, s.cellHeight, grid.length > 6 ? grid[6] : s.iconSize, grid[1], grid[3], grid[5], LEGACY_SCROLL, h.night,
            captionSize(h), h.sp(16), h.sp(18));
    }
    private final int[] layout;
    private final int fullIcon;
    private final Home h;
    final int span;
    private final int side, icon, mini, slop;
    private final LinearLayout stack;
    private final LibraryGlass lenses;
    private final int[] positions;
    private long slide;
    private boolean cached;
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
        super(home,false); // EdgeFrame owns the A–Z pull and glass offset.
        h = home;
        keyboard = h.getSystemService(InputMethodManager.class);
        slop = ViewConfiguration.get(h).getScaledTouchSlop();
        setVerticalScrollBarEnabled(false);
        setOverScrollMode(OVER_SCROLL_NEVER);
        setClipToPadding(false);
        Surface s = h.surface;
        int columns = h.prefs.getInt("library.columns", 0);
        int scale = Math.max(70, Math.min(120, h.prefs.getInt("library.scale", 100)));
        int[] grid = columns == 0 && scale == 100 ? s.libraryGrid :
            customGrid(s.getWidth() - s.left - s.right, s.iconSize, h.density, columns, scale);
        fullIcon = grid.length > 6 ? grid[6] : s.iconSize;
        side = grid[1];
        span = grid[3];
        icon = grid[4];
        mini = grid[5];
        List<Item> suggestions = h.prefs.getBoolean("suggest", true)
            ? h.catalog.suggestions(all) : Collections.emptyList();
        Catalog.Sections sections = h.catalog.shelf(suggestions.size());
        positions = sections.positions();
        int count = sections.size();
        int[] plan = new int[2 * count];
        for (int i = 0, at = 0; i < count; ++i, at += 2)
            plan[at] = sections.count(i);
        layout = new int[PROFILE];
        bands = layout;
        icons = profile(h, layout, plan, grid);
        if (icons == null) throw new IllegalStateException("Invalid library group plan");
        lenses = new LibraryGlass(h, this, side, count, layout[CARD_COLOR]);
        // Keep all static rows in one child display list. A moving shader
        // can then be recorded without dispatching every row again.
        stack = h.column();
        stack.setGravity(Gravity.CENTER_HORIZONTAL);
        lenses.addView(stack, -1, -2);
        addView(lenses, new FrameLayout.LayoutParams(span, -2, Gravity.CENTER_HORIZONTAL));
        LinearLayout row = null;
        for (int i = 0, at = 0; i < count; ++i, at += 2) {
            boolean start = plan[at] != 0;
            if (start) {
                row = new LinearLayout(h);
                if (h.fast()) row.setBackgroundColor(Surface.FAST_BG);
                stack.addView(row, -1, -2);
            }
            group(row, start ? 0 : grid[2], sections.name(i), sections.items(i, suggestions), plan[at + 1]);
        }
        if (count == 0) {
            TextView empty = label(h, h.tr("Show categories"), 16);
            empty.setGravity(Gravity.CENTER);
            empty.setOnClickListener(v -> h.catalog.manage());
            stack.addView(empty, -1, h.dp(72));
        }
        stack.setOnLongClickListener(v -> {
            h.catalog.manage();
            return true;
        });
    }

    private static TextView label(Home home, String name, int size) {
        TextView t = home.title(name, size);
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
    private final RectF target = new RectF();
    private final Rect tileClip = new Rect();

    // One reusable layout stream for all cards. Keep the actual Android
    // rectangles (including resolved relative margins), never infer them
    // from an assumed grid origin. The first word doubles as a dirty link.
    private static final int RECTS = 6, READY = -2;
    private final int[] icons;
    private int dirtyCell = -1;

    private int sampleCell(int offset, int n, int l, int t, int r, int b) {
        // A second layout before the shelf finishes replaces this sample.
        if (icons[offset] < -1) {
            icons[offset] = dirtyCell;
            dirtyCell = offset;
        }
        int at = offset;
        icons[++at] = n;
        icons[++at] = l;
        icons[++at] = t;
        icons[++at] = r;
        icons[++at] = b;
        return at;
    }

    private final class IconCell extends FrameLayout {
        final int offset;

        IconCell(int offset) {
            super(LibraryShelf.this.h);
            this.offset = offset;
        }

        @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
            super.onLayout(changed, l, t, r, b);
            int n = getChildCount();
            int at = sampleCell(offset, n, l, t, r, b);
            for (int i = 0; i < n; ++i) {
                View tile = getChildAt(i);
                icons[++at] = tile.getLeft();
                icons[++at] = tile.getTop();
                icons[++at] = tile.getRight();
                icons[++at] = tile.getBottom();
            }
        }
    }

    // A preview has one accessible hit target. Only live or pending
    // artwork needs individual Tile views for callbacks and invalidation.
    private final class PreviewCell extends View {
        final int offset, size;
        final List<Item> apps;

        PreviewCell(int offset, int size, List<Item> apps) {
            super(LibraryShelf.this.h);
            this.offset = offset;
            this.size = size;
            this.apps = apps;
        }

        private int template() {
            return getLayoutDirection() == LAYOUT_DIRECTION_RTL ? PREVIEW_RTL : PREVIEW_LTR;
        }

        @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
            int at = sampleCell(offset, size, l, t, r, b);
            System.arraycopy(layout, template(), icons, at + 1, size * 4);
        }

        // Normal draws are batched by IconCard. Keep local coordinates
        // and Android clipping for a transformed or clipped preview.
        @Override protected void onDraw(Canvas canvas) {
            for (int i = 0, at = template(); i < size; ++i, at += 4)
                h.surface.drawTile(canvas, apps.get(3 + i), layout[at], layout[at + 1], mini, 1);
        }
    }

    private boolean staticPreview(List<Item> apps, int size) {
        for (int i = 0; i < size; ++i) {
            Item item = apps.get(3 + i);
            if (item.live || item.image == null) return false;
        }
        return true;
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

    // PanelHost fades the whole group together. A horizontal translation
    // leaves the opaque icons and the glass in the same coordinate space.
    boolean steady() { return getAlpha() == 1 && !listing && categoryAnimation == null; }

    private final class IconCard extends FrameLayout {
        private int count;
        private boolean clipped;

        IconCard() { super(LibraryShelf.this.h); }

        private void drawIcon(Canvas canvas, Bitmap image, int at) {
            target.set(icons[at], icons[at + 1], icons[at + 2], icons[at + 3]);
            canvas.drawBitmap(image, null, target, tilePaint);
        }

        private void drawTile(Canvas canvas, Home.Item item, int at) {
            if (clipped && !tileClip.intersects(icons[at], icons[at + 1], icons[at + 2], icons[at + 3]))
                return;
            if (!item.ownShape) layout[RIMS + count++] = at;
            drawIcon(canvas, item.image, at);
        }

        @Override protected void dispatchDraw(Canvas canvas) {
            count = 0;
            // The software clip follows the actual fling, including the
            // covered header. A hardware display list can reappear intact.
            clipped = !canvas.isHardwareAccelerated() && canvas.getClipBounds(tileClip)
                && !tileClip.contains(0, 0, getWidth(), getHeight());
            if (h.surface.iconFilter != null) tilePaint.setColorFilter(h.surface.iconFilter);
            super.dispatchDraw(canvas);
            if (h.surface.iconFilter != null) tilePaint.setColorFilter(null);
            Surface.Rim rim = h.surface.tileRim();
            if (rim == null || count == 0) return;
            boolean unit = h.powerBudget.direct && steady() && getScaleX() == 1 && getScaleY() == 1
                && LibraryShelf.this.getScaleY() == 1 && LibraryShelf.this.getScaleX() == 1;
            for (int i = 0; i < count; i++) {
                int at = layout[RIMS + i];
                target.set(icons[at], icons[at + 1], icons[at + 2], icons[at + 3]);
                rim.draw(canvas, target, tilePaint, unit);
            }
        }

        @Override protected boolean drawChild(Canvas canvas, View child, long time) {
            if (!child.getMatrix().isIdentity() || child.getAlpha() != 1)
                return super.drawChild(canvas, child, time);
            if (child instanceof PreviewCell) {
                PreviewCell cell = (PreviewCell) child;
                if (clipped && !tileClip.intersects(cell.getLeft(), cell.getTop(), cell.getRight(), cell.getBottom()))
                    return false;
                if (icons[cell.offset] != READY || count + cell.size > MAX_ICONS
                        || !staticPreview(cell.apps, cell.size))
                    return super.drawChild(canvas, child, time);
                for (int i = 0, at = cell.offset + RECTS; i < cell.size; ++i, at += 4)
                    drawTile(canvas, cell.apps.get(3 + i), at);
                return false;
            }
            if (!(child instanceof IconCell))
                return super.drawChild(canvas, child, time);
            IconCell cell = (IconCell) child;
            int size = cell.getChildCount();
            if (icons[cell.offset] != READY || count + size > MAX_ICONS)
                return super.drawChild(canvas, child, time);
            for (int i = 0; i < size; ++i) {
                Home.Tile tile = (Home.Tile) cell.getChildAt(i);
                if (tile.item.live || tile.item.image == null
                        || tile.getVisibility() != VISIBLE || tile.getAlpha() != 1 || !tile.getMatrix().isIdentity())
                    return super.drawChild(canvas, child, time);
            }
            for (int i = 0, at = cell.offset + RECTS; i < size; ++i, at += 4) {
                Home.Tile tile = (Home.Tile) cell.getChildAt(i);
                drawTile(canvas, tile.item, at);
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

    private void group(LinearLayout row, int margin, String name, List<Item> apps, int offset) {
        boolean hidden = offset < 0; // Only the concealed-app card has no members.
        LinearLayout unit = h.column();
        LinearLayout.LayoutParams slot = new LinearLayout.LayoutParams(side, -2);
        slot.setMarginStart(margin);
        row.addView(unit, slot);
        FrameLayout card = hidden ? new FrameLayout(h) : new IconCard();
        lenses.add(card);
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
        // Layout replaces this construction stream with measured bounds.
        while (offset >= 0) {
            int start = offset, at = offset;
            offset = icons[++at];
            int i = icons[++at], minis = icons[++at];
            FrameLayout.LayoutParams slotParams = new FrameLayout.LayoutParams(edge, edge, CORNERS[i]);
            if (minis != 0) {
                View cell;
                // Keep Android's per-tile clipping on unusually small grids.
                if (layout[PREVIEW_LTR] >= 0 && layout[PREVIEW_LTR + 6] <= edge
                        && staticPreview(apps, minis)) {
                    cell = new PreviewCell(start, minis, apps);
                } else {
                    IconCell live = new IconCell(start);
                    while (minis-- > 0) {
                        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(mini, mini, Gravity.START | Gravity.TOP);
                        lp.setMarginStart(icons[++at]);
                        lp.topMargin = icons[++at];
                        live.addView(tile(apps.get(icons[++at])), lp);
                    }
                    cell = live;
                }
                card.addView(cell, slotParams);
                cell.setContentDescription("Open " + name + ", " + apps.size() + " apps");
                cell.setOnClickListener(v -> expand(name, apps));
            } else {
                IconCell cell = new IconCell(start);
                card.addView(cell, slotParams);
                Item app = apps.get(i);
                FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(icon, icon,
                    CORNERS[icons[++at]]);
                if (icons[++at] != 0)
                    lp.setMarginStart(pad);
                else
                    lp.setMarginEnd(pad);
                lp.topMargin = icons[++at];
                lp.bottomMargin = icons[++at];
                Home.Tile iconView = tile(app);
                cell.addView(iconView, lp);
                cell.setContentDescription(app.name);
                cell.setOnClickListener(openApp);
                cell.setOnLongClickListener(holdApp);
            }
        }
        TextView text = label(h, name, 13);
        text.setTextSize(TypedValue.COMPLEX_UNIT_PX, captionSize(h));
        text.setIncludeFontPadding(false);
        text.setGravity(Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        text.setLetterSpacing(.01f);
        text.setPadding(0, layout[CAPTION_TOP], 0, 0);
        if (text.getTextSize() > 15 * h.density) {
            // Avoid leaving the last letter on its own line for a name
            // just wider than the card. Measure only when binding a group.
            float width = text.getPaint().measureText(name);
            if (width > side && width <= side * 1.15f)
                text.setTextSize(TypedValue.COMPLEX_UNIT_PX, text.getTextSize() * (side - 1) / width);
            text.setSingleLine(false);
            text.setMaxLines(2);
        }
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
            h.surface.cellHeight, fullIcon, apps.size());
        int columns = plan[0], width = plan[1], height = plan[2], edge = plan[3], y = plan[4];
        // The native width table follows the exclusive end of the last row.
        int padding = CATEGORY_ROWS + plan[CATEGORY_ROWS] + 2;
        int narrow = plan[padding - 1], range = plan.length - padding - 1;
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
                boolean fresh = line == null;
                if (fresh) {
                    line = new LinearLayout(h);
                    for (int x = 0; x < columns; x++) {
                        FrameLayout app = new FrameLayout(h);
                        FrameLayout.LayoutParams glyph = new FrameLayout.LayoutParams(edge, edge, Gravity.CENTER_HORIZONTAL);
                        glyph.topMargin = y;
                        app.addView(tile(null), glyph);
                        app.setOnClickListener(openApp);
                        TextView caption = label(h, "", 13);
                        caption.setTextSize(TypedValue.COMPLEX_UNIT_PX, h.surface.appLabelPx);
                        caption.setIncludeFontPadding(false);
                        caption.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
                        caption.setGravity(Gravity.CENTER);
                        app.addView(caption, new FrameLayout.LayoutParams(-1, -2, Gravity.BOTTOM));
                        line.addView(app, new LinearLayout.LayoutParams(0, height, 1));
                    }
                }
                // Bind each target once. Blanks in the last row remain tappable.
                int first = plan[CATEGORY_ROWS + i], end = plan[CATEGORY_ROWS + i + 1];
                for (int x = 0; x < columns; ++x) {
                    FrameLayout cell = (FrameLayout) line.getChildAt(x);
                    Home.Tile image = (Home.Tile) cell.getChildAt(0);
                    TextView caption = (TextView) cell.getChildAt(1);
                    Item item = first + x < end ? apps.get(first + x) : null;
                    boolean active = item != null, wasActive = image.item != null;
                    String title = active ? h.iconCaption(item) : "";
                    if (fresh || !TextUtils.equals(title, caption.getText())) {
                        int measured = active ? (int) Math.ceil(caption.getPaint().measureText(title)) : 0;
                        int inset = plan[padding + Math.max(0, Math.min(range, measured - narrow))];
                        caption.setPadding(inset, 0, inset, 0);
                        if (!fresh || !title.isEmpty()) caption.setText(title);
                    }
                    image.item = item;
                    image.invalidate();
                    cell.setContentDescription(active ? item.name : null);
                    if (fresh || active != wasActive) {
                        cell.setOnLongClickListener(active ? holdApp : null);
                        cell.setLongClickable(active);
                        cell.setFocusable(active);
                        cell.setImportantForAccessibility(active ? IMPORTANT_FOR_ACCESSIBILITY_AUTO
                                                                 : IMPORTANT_FOR_ACCESSIBILITY_NO);
                    }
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
        categoryAnimation.setInterpolator(SpringMotion.TIMING);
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

    // Keep the moving refraction mesh live. Discard temporary layers at
    // both endpoints, including a cancelled swipe or a direct panel reset.
    void sliding(boolean moving, float x) {
        lenses.translation(moving ? x : 0);
        if (!isHardwareAccelerated() || cached == moving) return;
        cached = moving;
        // Freeze the exact promoted range until release, even across flings.
        if (moving)
            slide = h.reduced ? 0 : LibraryGlass.slideLayers(h.surface.getWidth(),
                h.surface.getHeight(), span, rowPitch(), stack.getChildCount(), getScrollY(),
                getPaddingTop(), lenses.getTranslationY(), coveredTop(),
                isLaidOut() ? getHeight() : h.surface.getHeight() - h.surface.top, getVisibility() == VISIBLE);
        int layer = moving ? LAYER_TYPE_HARDWARE : LAYER_TYPE_NONE;
        if (slide < 0) h.slots.setLayerType(layer, null);
        for (int i = (int)(slide >>> 32) & Integer.MAX_VALUE; i < (int)slide; ++i)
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
        if (LEGACY_SCROLL) stack.setPadding(0, 0, 0, end);
        setPadding(0, layout[SHELF_TOP], 0, layout[SCROLL_BOTTOM]);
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
        mode = label(h, h.tr("Cancel"), 14);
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
        cancelWidth = Math.min(layout[CANCEL_MAX], mode.getMeasuredWidth());
        mode.setAlpha(0);
        mode.setVisibility(INVISIBLE);
        bar.addView(mode, new FrameLayout.LayoutParams(cancelWidth, -1, Gravity.END));
        field.setHint("");
        field.setContentDescription("Search App Library");
        field.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        field.setImeOptions(EditorInfo.IME_ACTION_SEARCH | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        field.setTypeface(h.art.font);
        field.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        field.setTextSize(18);
        field.setIncludeFontPadding(false);
        field.setTextColor(h.look.color(Look.PEBBLE, Color.WHITE));
        field.setLetterSpacing(.045f);
        field.setCursorVisible(false);
        field.setShowSoftInputOnFocus(false);
        field.setMinHeight(0);
        field.setPaddingRelative(layout[FIELD_START], 0, layout[INSET], 0);
        if (h.fast() && h.look.get(Look.SEARCH,Look.MODE)==Look.ORIGINAL) {
            field.setBackground(h.rounded(Surface.FAST_CARD, 16));
        } else {
            GradientDrawable glass = GlassPane.abovePanel(h, field,
                h.glass.launcher() ? LauncherRim.wallpaper(h) : layout[FIELD_COLOR], h.dp(24), .3f, 0x66000000);
            glass.setStroke(layout[RULE], 0x5bffffff);
            field.setBackground(glass);
        }
        bar.addView(field, new FrameLayout.LayoutParams(span, -1, Gravity.START));
        hint = label(h, h.tr("App Library"), 18);
        hint.setIncludeFontPadding(false);
        hint.setLetterSpacing(.01f);
        hint.setTextColor(field.getCurrentTextColor());
        hint.setTranslationY(-h.density * .35f);
        // The shared search vector includes a transparent border. Expand
        // its artwork while keeping the same layout box and text origin.
        Drawable glyph = h.getDrawable(R.drawable.search).mutate();
        glyph.setTint(field.getCurrentTextColor());
        Drawable lens = new InsetDrawable(glyph, layout[LENS_X], layout[LENS_Y], layout[LENS_RIGHT], layout[LENS_Y]);
        lens.setBounds(0, 0, layout[LENS_WIDTH], layout[LENS_HEIGHT]);
        hint.setCompoundDrawablesRelative(lens, null, null, null);
        hint.setCompoundDrawablePadding(layout[LENS_GAP]);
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
                paint.setColor(field.getCurrentTextColor());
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
        grid.setPaddingRelative(layout[LIST_START], layout[LIST_TOP], index.railWidth, end);
        FrameLayout.LayoutParams railBounds = new FrameLayout.LayoutParams(-2, -1, Gravity.END);
        railBounds.topMargin = fieldBottom;
        body.addView(index, railBounds);
        list.filter("", grid);
        View empty = grid.getEmptyView();
        if (empty instanceof TextView) {
            TextView message = (TextView) empty;
            message.setGravity(Gravity.TOP | Gravity.CENTER_HORIZONTAL);
            message.setPadding(layout[CLEAR_SIZE], layout[EMPTY_TOP], layout[CLEAR_SIZE], 0);
            message.setTextSize(20);
            message.setTextColor(h.look.color(Look.LIBRARY));
            Drawable symbol = h.getDrawable(R.drawable.search).mutate();
            symbol.setTint(message.getCurrentTextColor());
            symbol.setBounds(0, 0, layout[EMPTY_SIZE], layout[EMPTY_SIZE]);
            message.setCompoundDrawables(null, symbol, null, null);
        }
        field.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int a, int b, int c) {}
            public void afterTextChanged(Editable t) {}
            public void onTextChanged(CharSequence s, int a, int b, int c) {
                boolean query = s.length() > 0;
                hint.setTextColor(query ? Color.TRANSPARENT : field.getCurrentTextColor());
                int state = query ? QUERY : BROWSE;
                clear.setVisibility(layout[state]);
                field.setPaddingRelative(layout[FIELD_START], 0, layout[state + 1], 0);
                index.setVisibility(layout[state + 2]);
                grid.setPaddingRelative(layout[LIST_START], layout[LIST_TOP],
                    query ? layout[LIST_END] : index.railWidth, end);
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

    private static native int searchPlan(float[] out, boolean list, float progress, float mode,
        float body, int initial, int span, int cancel, int hint, int inset, boolean rtl);
    private final float[] search = new float[5]; // Cancel, results, hint X, shelf, complete.

    private int positionHint(boolean list, float progress, float from, float opacity, int initial) {
        int width = searchPlan(search, list, progress, from, opacity, initial, span, cancelWidth,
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
        int state = list ? QUERY : BROWSE;
        setImportantForAccessibility(layout[state + 3]);
        body.setImportantForAccessibility(layout[state + 4]);
        int initial = field.getLayoutParams().width;
        searchAnimation = ValueAnimator.ofFloat(0, 1);
        searchAnimation.setDuration(h.reduced ? 0 : 300);
        searchAnimation.setInterpolator(SpringMotion.TIMING);
        searchAnimation.addUpdateListener(a -> {
            float progress = a.getAnimatedFraction();
            int width = positionHint(list, progress, from, opacity, initial);
            boolean complete = search[4] != 0;
            mode.setAlpha(search[0]);
            body.setAlpha(search[1]);
            setAlpha(search[3]);
            ViewGroup.LayoutParams params = field.getLayoutParams();
            if (params.width != width) {
                params.width = width;
                field.requestLayout();
            }
            if (complete) {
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
    private static final int OWNER_GRID = 1, OWNER_LIST = 2;
    // Each drag, reset and spring has an odd variant that cancels the child first.
    private static final int TRACK = -1, CONSUME = 1, CATCH = 3,
        SPRING = 6, PREVIEW = 256, OPEN = 512;
    private static native int beginEdge(ByteBuffer state, float x, float y, boolean closing, boolean category,
        boolean panel, boolean listing, boolean body, boolean results, boolean rail, int barBottom,
        float left, float top, float right, float height, float origin);
    private static native long edgePlan(ByteBuffer state, float[] out, int action, float x, float y,
        boolean canScroll, boolean reduced, int slop, int pullDistance, float opacity, boolean tracking, float anchor, int scroll);
    private static native int edgeBytes();
    private static native void resetPull(ByteBuffer state);
    private static native float rebound(ByteBuffer state, boolean attached, boolean direct);

    // The same signed displacement applies to the grouped grid, A–Z and
    // expanded categories. Only the top edge of the grouped grid previews A–Z.
    private final class EdgeFrame extends FrameLayout {
        private final ListView panel;
        private View scroll;
        private float childY;
        private boolean tracking;
        private final ByteBuffer state = ByteBuffer.allocateDirect(edgeBytes());
        private final float[] effect = new float[4]; // Shift, preview alpha, visibility, shelf alpha.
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

        private boolean beginTouch(float x, float y) {
            Index index = panel == null && listing ? (Index) results.getTag() : null;
            int owner = beginEdge(state, x, y, closingCategory, category != null, panel != null,
                listing, body.getVisibility() == VISIBLE, index != null && results.isShown(),
                index != null && index.getVisibility() == VISIBLE, bar.getBottom(),
                panel != null ? panel.getX() : index != null ? index.getLeft() : 0,
                panel != null ? panel.getY() : index != null ? index.getTop() : 0,
                panel != null ? panel.getWidth() : index != null ? index.getRight() : 0,
                panel != null ? panel.getHeight() : index != null ? index.rail[3] : 0,
                index == null ? 0 : index.rail[1]);
            scroll = owner == OWNER_GRID ? LibraryShelf.this : owner == OWNER_LIST
                ? (panel != null ? panel : results) : null;
            tracking = false;
            if (scroll != null) childY = y;
            return owner < 0;
        }

        private void translate(float amount) {
            if (h.reduced)
                return;
            if (panel != null) {
                panel.setTranslationY(amount);
            } else {
                // The elastic return moves the whole shelf after ScrollView
                // has stopped. Its frames never reach onScrollChanged.
                if (lenses.getTranslationY() != amount) invalidateScrollWindow();
                lenses.setTranslationY(amount);
                body.setTranslationY(amount);
            }
        }

        private final Runnable spring = new Runnable() {
            @Override public void run() {
                float value = rebound(state, isAttachedToWindow(),
                    panel == null && !listing && h.powerBudget.direct && !isHardwareAccelerated());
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
            if (action == MotionEvent.ACTION_DOWN)
                return beginTouch(event.getX(), y) || super.dispatchTouchEvent(event);
            boolean canScroll = action == MotionEvent.ACTION_MOVE && scroll != null && y != childY
                && scroll.canScrollVertically(y > childY ? -1 : 1);
            // A tracked child owns the drag until it runs out of content.
            if (tracking && action == MotionEvent.ACTION_MOVE && (canScroll || y == childY)) {
                childY = y;
                return super.dispatchTouchEvent(event);
            }
            long dispatch = edgePlan(state, effect, action, event.getX(), y, canScroll, h.reduced,
                slop, pullDistance, action == MotionEvent.ACTION_UP ? body.getAlpha() : 0,
                tracking, childY, LibraryShelf.this.getScrollY());
            int plan = (int) (dispatch >> 40);
            tracking = plan == TRACK;
            if (tracking) childY = y;
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                // ScrollView can own an empty-space tap from DOWN and
                // never get another intercept callback for this stream.
                if (panel == null && contact != 0) applyContact(dispatch);
                scroll = null;
            }
            if (plan <= 0) return super.dispatchTouchEvent(event);
            if (plan == CONSUME) return true;
            int op = plan & 255;
            if ((op & 1) != 0) {
                cancelChild(event);
                scroll = null;
            }
            if (op >= CATCH) removeCallbacks(spring);
            if (op >= SPRING) postOnAnimation(spring);
            else translate(effect[0]);
            if ((plan & OPEN) != 0 && field.requestFocus()) {
                setList(true, true);
            } else if (plan >= PREVIEW) {
                body.setVisibility((int) effect[2]);
                body.setAlpha(effect[1]);
                LibraryShelf.this.setAlpha(effect[3]);
            }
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
    private static native int[] layerChanges(int[] out, int[] cached, int count, int pitch, int limit,
        int scroll, int padding, int height, int first, int budget);
    private int rowBudget, band = BAND, windowHeight, windowPadding;
    private int[] bands;
    int rowPitch() { return layout[PITCH]; }

    void trimRows(int limit) {
        // Never populate a new band under memory pressure.
        if (rowBudget > limit) cacheRows(0);
    }

    private boolean sameViewport() {
        return windowHeight == h.surface.getHeight() && windowPadding == getPaddingTop();
    }

    void cacheRows(int limit) {
        int count = stack.getChildCount();
        if (rowBudget != Math.min(count, limit) ||
                (rowBudget > 0 && rowBudget < count && !sameViewport()))
            updateRows(getScrollY(), limit);
    }

    // The native table contains the exact outgoing and incoming rows.
    // Its first and last intervals extend to the limits of integer scroll.
    private void shiftRows(int y) {
        int forward = y > bands[band + 3] ? 1 : 0;
        int next = band + (forward == 1 ? 4 : -4);
        if (bands == layout || !sameViewport()
                || y < bands[next + 2] || y > bands[next + 3]) {
            updateRows(y, rowBudget);
            return;
        }
        int drop = bands[band + 1 - forward], add = bands[next + forward];
        band = next;
        stack.getChildAt(drop).setLayerType(LAYER_TYPE_NONE, null);
        stack.getChildAt(add).setLayerType(LAYER_TYPE_SOFTWARE, null);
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

    private void finishContact() {
        if (contact != 0) adjustContact(FINISH, null, false);
    }

    private void adjustContact(int event, MotionEvent motion, boolean follow) {
        applyContact(contactStep(overview.state, event, motion == null ? 0 : (int) motion.getX(),
            motion == null ? 0 : (int) motion.getY(), getScrollY(), slop, getHeight(), follow));
    }

    private void applyContact(long effect) {
        int flags = (int)(effect >>> 32) & 255;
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
        // The row count and pitch are fixed when this shelf is built.
        int[] cached = bands != layout && limit == rowBudget && sameViewport() ? bands : null;
        windowHeight = h.surface.getHeight();
        windowPadding = getPaddingTop();
        bands = layerChanges(layout, cached, stack.getChildCount(), rowPitch(), limit, y, windowPadding,
            windowHeight, bands[band], rowBudget);
        rowBudget = layout[BAND + 1] - layout[BAND];
        band = bands == layout ? BAND : layout[BAND] * 4;
        // Release before acquiring, skipping empty runs and retained layers.
        for (int at = BAND + 5; at < BAND + layout[BAND + 4];) {
            int first = layout[at++], end = layout[at++], type = layout[at++];
            for (int i = first; i < end; ++i) stack.getChildAt(i).setLayerType(type, null);
        }
    }

    private void invalidateScrollWindow() {
        // A partial software damage rectangle can force Android to lock
        // both window buffers and copy the previous frame. This list covers
        // almost the whole window, so redraw the narrow fixed margins too.
        // In Aero only do this while the wallpaper is a single cached blit.
        if (h.powerBudget.direct && (!h.lite() || h.fast() || (h.aero() && h.panels.cachedBackdrop()))
                && getHeight() >= h.panels.getHeight() * 3 / 4)
            h.panels.invalidate();
    }

    @Override
    protected void onScrollChanged(int x, int y, int oldX, int oldY) {
        super.onScrollChanged(x, y, oldX, oldY);
        // The view may own the stream from DOWN on an empty part of the list.
        if (!adjusting && contact != 0)
            adjustContact(SCROLLED, null, false);
        invalidateScrollWindow();
        if (rowBudget > 0 && (y < bands[band + 2] || y > bands[band + 3])) shiftRows(y);
        // A fling can move ScrollView during draw, after the tree's pre-draw.
        if (lenses != null)
            lenses.scrolled();
    }

    ShelfWork work;

    @Override protected void onWindowVisibilityChanged(int visibility) {
        super.onWindowVisibilityChanged(visibility);
        if (work != null) work.visible(visibility == VISIBLE);
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        lenses.attach();
        if (android.os.Build.VERSION.SDK_INT >= 31 && h.powerBudget.direct && !isHardwareAccelerated()) {
            work = new ShelfWork(this);
            work.visible(getWindowVisibility() == VISIBLE);
        }
    }

    @Override
    protected void onDetachedFromWindow() {
        finishContact();
        cacheRows(0);
        sliding(false, 0);
        lenses.detach();
        if (work != null) {
            work.visible(false);
            work = null;
        }
        if (searchAnimation != null)
            searchAnimation.cancel();
        if (categoryAnimation != null)
            categoryAnimation.cancel();
        super.onDetachedFromWindow();
    }

    private static native long railAction(int action, float y, float origin, float step,
        int count, int last, int pitch);
    private static native int railLabels(float[] labels, int pitch, int ascent, int gutter);
    private static native void measureRail(float[] out, int count, int available, int full, int pitch, int inset);
    private static native void indexPlan(float[] out, float[] labels, int available, int full,
        int pitch, int inset, float baseline);
    private static native int touchRail(int action, float y, float step, int count, int last, int ascent, int pitch);
    private static native int jumpRail(int[] positions, int current, boolean next);

    // Keep one adapter position per app. A heading belongs to the first row
    // in its bucket, so selection, long press and IME actions still use Item.
    private final class Index extends View {
        final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        final GridView grid;
        final String[] headings;
        final int[] profile = layout;
        final float[] rail = new float[4]; // Step, origin, scale, occupied height.
        final float[] labels; // LTR center, RTL center, then unscaled baselines.
        final int ascent, pitch, railWidth, screenTop;
        int last = -1;
        int measuredFull = -1;

        Index(GridView grid, List<Item> apps, int screenTop) {
            super(LibraryShelf.this.h);
            this.grid = grid;
            this.screenTop = screenTop;
            headings = new String[positions.length];
            labels = new float[2 + positions.length];
            paint.setTypeface(h.art.font);
            paint.setTextSize(h.density * 12f);
            paint.setTextAlign(Paint.Align.CENTER);
            paint.setColor(Color.WHITE);
            pitch = layout[RAIL_PITCH];
            ascent = layout[RAIL_ASCENT];
            int at = 2;
            for (int i = 0; i < positions.length; ++i) {
                int row = positions[i];
                String section = apps.get(row).section;
                headings[i] = section == null ? "#" : section;
                labels[at++] = paint.measureText(headings[i]);
            }
            railWidth = railLabels(labels, pitch, ascent, layout[HEADING_PAD]);
            setContentDescription(h.tr("Jump to letter"));
            setFocusable(positions.length != 0);
            setClickable(positions.length != 0);
            setLongClickable(positions.length != 0);
        }
        // Short taps and drags still jump directly. A hold, keyboard activation
        // or a screen-reader click offers full-size rows for dense alphabets.
        private final Runnable choose = () -> performLongClick();
        private android.app.AlertDialog picker;
        @Override public boolean performClick() {
            if (!isShown() || headings.length == 0 || picker != null) return false;
            super.performClick();
            picker = h.editorAlert().setTitle(h.tr("Jump to letter"))
                .setItems(headings, (dialog, i) -> jump(i))
                .setOnDismissListener(dialog -> picker = null).show();
            return true;
        }
        @Override public boolean performLongClick() {
            if (!performClick()) return false;
            performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
            return true;
        }
        @Override protected void onDetachedFromWindow() {
            removeCallbacks(choose);
            if (picker != null) picker.dismiss();
            super.onDetachedFromWindow();
        }
        private void jump(int section) {
            if (section < 0 || section >= positions.length) return;
            int row = positions[section];
            if (row < 0 || row >= grid.getCount()) return;
            // GridView can have no selected position in touch mode. Forcing
            // AbsListView's specific layout then requests adapter row -1.
            grid.smoothScrollBy(0,0);
            grid.setSelection(row);
            setContentDescription(h.tr("Jump to letter") + ", " + headings[section]);
        }
        String heading(int position) {
            int i = Arrays.binarySearch(positions, position);
            return i < 0 ? null : headings[i];
        }
        @Override
        public void onInitializeAccessibilityNodeInfo(AccessibilityNodeInfo info) {
            super.onInitializeAccessibilityNodeInfo(info);
            info.setScrollable(positions.length > 1);
            if (positions.length > 1) {
                info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_FORWARD);
                info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_BACKWARD);
            }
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
            jump(Arrays.binarySearch(positions,row));
            return true;
        }
        @Override
        protected void onMeasure(int w, int height) {
            // The IME clips the lower part of the rail. Its appearance must
            // not compress the alphabet, skip sections or remap touch targets.
            int available = MeasureSpec.getSize(height);
            int full = Math.max(available, h.surface.getHeight() - screenTop);
            if (measuredFull != full) {
                paint.setTextSize(h.density * 12f);
                indexPlan(rail,labels,available,full,pitch,layout[RAIL_INSET],
                    -.5f * (paint.ascent() + paint.descent()));
                paint.setTextSize(h.density * 12f * rail[2]);
                measuredFull = full;
            }
            setMeasuredDimension(resolveSize(railWidth, w), available);
        }
        @Override
        protected void onDraw(Canvas c) {
            c.save();
            c.translate(labels[getLayoutDirection() == LAYOUT_DIRECTION_RTL ? 1 : 0], rail[1]);
            int at = 2;
            for (String heading : headings) c.drawText(heading, 0, labels[at++], paint);
            c.restore();
        }
        @Override
        public boolean onTouchEvent(MotionEvent e) {
            int kind = e.getActionMasked();
            if (kind != MotionEvent.ACTION_MOVE) removeCallbacks(choose);
            if (!listing || getVisibility() != VISIBLE) return false;
            long action = railAction(kind, e.getY(), rail[1], rail[0],
                positions.length, last, pitch);
            if (action < 0) return false;
            last = (int) action;
            if (action >>> 32 != 0) {
                if (kind == MotionEvent.ACTION_DOWN)
                    postDelayed(choose,ViewConfiguration.getLongPressTimeout());
                else removeCallbacks(choose);
                jump(last);
                performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            }
            return true;
        }
    }

    static View resultRow(Home home, ViewGroup parent, View old, Item item, int position, int count) {
        Index index = parent.getTag() instanceof Index ? (Index) parent.getTag() : null;
        Result cell = old instanceof Result ? (Result) old : new Result(home, index == null ? profile(home, new int[RULE + 1], null, home.surface.libraryGrid) : index.profile);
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
            heading.setIncludeFontPadding(false);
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
            name.setLetterSpacing(.01f);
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
