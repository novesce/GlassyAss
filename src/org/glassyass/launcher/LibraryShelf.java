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
import java.util.*;

final class LibraryShelf extends ScrollView {
    private final Home h;
    private final boolean night;
    private final int cols, side, gap, span, icon, mini, slop;
    private final LinearLayout stack;
    private final LibraryGlass lenses;
    private LinearLayout row;
    private int n;
    private TextView mode, hint;
    private int cancelWidth;
    private ValueAnimator searchAnimation, categoryAnimation;
    private EditText field;
    private FrameLayout body, root, bar;
    private View headerShade;
    private boolean aligned;
    private EdgeFrame overview, category;
    private GridView results;
    private boolean listing, closingCategory;
    private final InputMethodManager keyboard;

    LibraryShelf(Home home, ArrayList<Item> all) {
        super(home);
        h = home;
        night = (getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK)
            == Configuration.UI_MODE_NIGHT_YES;
        keyboard = h.getSystemService(InputMethodManager.class);
        slop = ViewConfiguration.get(h).getScaledTouchSlop();
        setVerticalScrollBarEnabled(false);
        setOverScrollMode(OVER_SCROLL_NEVER);
        setClipToPadding(false);
        int[] grid = h.surface.libraryGrid;
        cols = grid[0];
        side = grid[1];
        gap = grid[2];
        span = grid[3];
        icon = grid[4];
        mini = grid[5];
        lenses = new LibraryGlass(h, this, side);
        stack = lenses;
        stack.setGravity(Gravity.CENTER_HORIZONTAL);
        addView(stack, new FrameLayout.LayoutParams(span, -2, Gravity.CENTER_HORIZONTAL));
        Map<String, ArrayList<Item>> groups = new LinkedHashMap<>();
        ArrayList<Item> recent = new ArrayList<>(8);
        for (Item item : all) {
            if (!h.visible(item))
                continue;
            if (!item.component.getPackageName().equals(h.getPackageName()))
                addRecent(recent, item);
            String category = h.catalog.category(item);
            ArrayList<Item> group = groups.computeIfAbsent(category, s -> new ArrayList<>());
            if (category.equals("Mini Apps") && item.component.getClassName().equals("Library"))
                group.add(0, item);
            else
                group.add(item);
        }
        if (h.prefs.getBoolean("suggest", true)) {
            ArrayList<Item> top = h.catalog.available(true);
            group("Suggestions", top.subList(0, Math.min(4, top.size())));
        }
        group("Recently Added", recent);
        group("Mini Apps", groups.remove("Mini Apps"));
        for (String name : h.catalog.groups())
            group(name, groups.get(name));
        if (!h.concealed.isEmpty())
            group("Hidden", Collections.emptyList());
        stack.setOnLongClickListener(v -> {
            h.catalog.manage();
            return true;
        });
    }

    // Keep only the eight newest visible apps, preserving scan order on ties.
    private static void addRecent(ArrayList<Item> recent, Item item) {
        if (recent.size() == 8) {
            if (item.installed <= recent.get(7).installed)
                return;
            recent.remove(7);
        }
        int pos = recent.size();
        while (pos > 0 && recent.get(pos - 1).installed < item.installed)
            --pos;
        recent.add(pos, item);
    }

    private static TextView label(Home home, String name, int size) {
        TextView t = home.title(name, size);
        t.setTextSize(TypedValue.COMPLEX_UNIT_DIP, size);
        t.setTextColor(Color.WHITE);
        t.setLetterSpacing(0);
        t.setSingleLine();
        t.setEllipsize(TextUtils.TruncateAt.END);
        return t;
    }

    private void launch(Item app) {
        if (h.visible(app)) {
            h.close();
            h.launch(app);
        }
    }

    private Home.Tile tile(Item app) {
        Home.Tile tile = h.new Tile();
        tile.item = app;
        tile.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        return tile;
    }

    private void group(String name, List<Item> apps) {
        if (apps == null)
            return;
        boolean hidden = apps.isEmpty() && name.equals("Hidden");
        if (apps.isEmpty() && !hidden)
            return;
        if (n % cols == 0) {
            row = new LinearLayout(h);
            stack.addView(row, -1, -2);
        }
        LinearLayout unit = h.column();
        LinearLayout.LayoutParams slot = new LinearLayout.LayoutParams(side, -2);
        slot.setMarginStart(n++ % cols == 0 ? 0 : gap);
        row.addView(unit, slot);
        FrameLayout card = new FrameLayout(h);
        lenses.add(card, LibraryGlass.fill(night));
        unit.addView(card, side, side);
        int pad = h.dp(12) / 2, edge = side / 2;
        if (hidden) {
            // Never build tiles, labels or accessibility nodes for concealed apps.
            TextView mask = label(h, "•••", 32);
            mask.setGravity(Gravity.CENTER);
            mask.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
            card.addView(mask);
            card.setContentDescription("Hidden apps");
            card.setOnClickListener(v -> h.catalog.privatePanel());
        }
        for (int i = 0; i < Math.min(4, apps.size()); i++) {
            FrameLayout cell = new FrameLayout(h);
            boolean end = i % 2 == 1, bottom = i >= 2;
            card.addView(cell, new FrameLayout.LayoutParams(edge, edge,
                (end ? Gravity.END : Gravity.START) | (bottom ? Gravity.BOTTOM : Gravity.TOP)));
            if (i == 3 && apps.size() > 4) {
                int pitch = Math.max(1, (edge - 3 * pad) / 2);
                for (int j = 0; j < Math.min(4, apps.size() - 3); j++) {
                    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(mini, mini, Gravity.START | Gravity.TOP);
                    lp.setMarginStart(pad + j % 2 * pitch + (pitch - mini) / 2);
                    lp.topMargin = pad + j / 2 * pitch + (pitch - mini) / 2;
                    cell.addView(tile(apps.get(j + 3)), lp);
                }
                cell.setContentDescription("Open " + name + ", " + apps.size() + " apps");
                cell.setOnClickListener(v -> expand(name, apps));
            } else {
                Item app = apps.get(i);
                FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(icon, icon,
                    (end ? Gravity.START : Gravity.END) | (bottom ? Gravity.TOP : Gravity.BOTTOM));
                if (end)
                    lp.setMarginStart(pad);
                else
                    lp.setMarginEnd(pad);
                if (bottom)
                    lp.topMargin = pad;
                else
                    lp.bottomMargin = pad;
                cell.addView(tile(app), lp);
                cell.setContentDescription(app.name);
                cell.setOnClickListener(v -> launch(app));
                cell.setOnLongClickListener(v -> {
                    if (h.visible(app))
                        h.menu(app);
                    return true;
                });
            }
        }
        TextView text = label(h, name, 13);
        text.setGravity(Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        text.setLetterSpacing(.06f);
        text.setPadding(0, h.dp(3), 0, 0);
        // Reserve the caption and inter-row gap together. FreeSans' full
        // font bounds otherwise add extra space on every subsequent row.
        unit.addView(text, side, h.dp(37));
    }

    // The expanded category keeps the shelf and its scroll position underneath.
    // Recycle whole rows, including the full-width heading, for large categories.
    private void expand(String name, List<Item> apps) {
        if (category != null || listing || !isAttachedToWindow())
            return;
        overview.resetEdge();
        int columns = Math.max(1, h.surface.gridColumns);
        int width = Math.min(root.getWidth(), h.surface.cellWidth * columns);
        int height = Math.max(h.dp(48), h.surface.cellHeight);
        int size = Math.min(h.surface.iconSize, width / columns);
        ListView panel = new ListView(h);
        panel.setDivider(null);
        panel.setItemsCanFocus(true);
        panel.setOverScrollMode(OVER_SCROLL_NEVER);
        panel.setVerticalScrollBarEnabled(false);
        panel.setClipToPadding(false);
        panel.setPadding(0, 0, 0, h.dp(74));
        panel.setSelector(android.R.color.transparent);
        panel.setAdapter(new BaseAdapter() {
            public int getCount() { return 1 + (apps.size() + columns - 1) / columns; }
            public Object getItem(int i) { return i == 0 ? name : apps.get((i - 1) * columns); }
            public long getItemId(int i) { return i; }
            public int getViewTypeCount() { return 2; }
            public int getItemViewType(int i) { return i == 0 ? 0 : 1; }
            public View getView(int i, View old, ViewGroup parent) {
                if (i == 0) {
                    TextView title = label(h, name, 32);
                    title.setPaddingRelative(h.dp(14), h.dp(48), 0, h.dp(24));
                    title.setContentDescription(name + ", back to App Library");
                    title.setOnClickListener(v -> closeCategory());
                    return title;
                }
                LinearLayout line = (LinearLayout) old;
                if (line == null) {
                    line = new LinearLayout(h);
                    for (int x = 0; x < columns; x++) {
                        FrameLayout app = new FrameLayout(h);
                        // Keep the caption clear even on dense grids and when
                        // the Home profile reserves no space for labels.
                        int edge = Math.min(size, Math.max(1, height - h.dp(18)));
                        int y = Math.max(0, Math.min((height - edge) / 2, height - edge - h.dp(18)));
                        FrameLayout.LayoutParams glyph = new FrameLayout.LayoutParams(edge, edge, Gravity.CENTER_HORIZONTAL);
                        glyph.topMargin = y;
                        app.addView(tile(null), glyph);
                        TextView caption = label(h, "", 13);
                        caption.setIncludeFontPadding(false);
                        caption.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
                        caption.setGravity(Gravity.CENTER);
                        app.addView(caption, new FrameLayout.LayoutParams(-1, -2, Gravity.BOTTOM));
                        line.addView(app, new LinearLayout.LayoutParams(0, height, 1));
                    }
                }
                for (int x = 0; x < columns; x++) {
                    int j = (i - 1) * columns + x;
                    FrameLayout cell = (FrameLayout) line.getChildAt(x);
                    Item item = j < apps.size() ? apps.get(j) : null;
                    Home.Tile image = (Home.Tile) cell.getChildAt(0);
                    image.item = item;
                    image.invalidate();
                    TextView caption = (TextView) cell.getChildAt(1);
                    String title = item == null ? "" : item.name;
                    // Keep the nominal 1dp margin plus 4dp padding when the
                    // label fits. Reclaim padding before ellipsizing a long name.
                    int spare = width / columns - (int) Math.ceil(caption.getPaint().measureText(title));
                    int inset = Math.max(h.dp(1), Math.min(h.dp(5), spare / 2 - 1));
                    caption.setPadding(inset, 0, inset, 0);
                    caption.setText(title);
                    cell.setOnClickListener(v -> {
                        if (item == null)
                            closeCategory();
                        else
                            launch(item);
                    });
                    cell.setOnLongClickListener(item == null ? null : v -> {
                        if (h.visible(item))
                            h.menu(item);
                        return true;
                    });
                    cell.setContentDescription(item == null ? null : item.name);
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
        int height = fieldBottom + h.dp(120) - h.dp(92);
        headerShade = new View(h) {
            final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
            final boolean blur = h.prefs.getBoolean("blur", true);
            Bitmap sample;

            @Override
            protected void onDraw(Canvas canvas) {
                Bitmap source = blur ? h.surface.softened : null;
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
        int top = Math.max(0, h.dp(48) - h.surface.top);
        int fieldBottom = top + h.dp(44);
        // Round the list inset once, independently of the bar and its gap.
        int start = top + h.dp(100) - h.dp(48);
        // Padding preserves the first row origin but lets later rows scroll
        // underneath the fixed header instead of clipping at its lower edge.
        setPadding(0, start + h.dp(16), 0, h.dp(26) + h.surface.bottom);
        overview.addView(this, -1, -1);
        overview.addView(body, -1, -1);
        body.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        body.setAlpha(0);
        body.setVisibility(GONE);

        addHeaderShade(fieldBottom);
        bar = new FrameLayout(h);
        FrameLayout.LayoutParams header = new FrameLayout.LayoutParams(span, h.dp(44), Gravity.CENTER_HORIZONTAL);
        header.topMargin = top;
        overview.addView(bar, header);
        mode = label(h, "Cancel", 14);
        mode.setIncludeFontPadding(false);
        mode.setLetterSpacing(.0125f);
        mode.setTranslationY(.35f * h.density);
        mode.setPadding(h.dp(12), 0, h.dp(12), 0);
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
        field.setTextColor(Color.WHITE);
        field.setLetterSpacing(.045f);
        field.setCursorVisible(false);
        field.setShowSoftInputOnFocus(false);
        field.setMinHeight(0);
        field.setPaddingRelative(h.dp(38), 0, h.dp(12), 0);
        int color = night ? 0x80434343 : 0x66ffffff;
        GradientDrawable glass = GlassPane.abovePanel(h, field,
            h.glass.launcher() ? LauncherRim.wallpaper(h) : color, h.dp(24), .3f, 0x66000000);
        glass.setStroke(Math.max(1, h.dp(.5f)), 0x5bffffff);
        field.setBackground(glass);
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
        hint.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) -> positionHint(mode.getAlpha()));
        // A 16dp clear glyph, inset 12dp, inside a full-height hit area.
        View clear = new View(h) {
            private final Path shape = new Path();
            private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
            @Override
            protected void onSizeChanged(int width, int height, int oldWidth, int oldHeight) {
                float radius = h.dp(16) * .5f;
                float center = h.dp(12) + radius;
                float x = getLayoutDirection() == LAYOUT_DIRECTION_RTL ? center : width - center;
                float y = height * .5f, d = radius * .36f;
                shape.rewind();
                shape.addCircle(x, y, radius, Path.Direction.CW);
                Path cross = new Path(), outline = new Path();
                cross.moveTo(x - d, y - d);
                cross.lineTo(x + d, y + d);
                cross.moveTo(x - d, y + d);
                cross.lineTo(x + d, y - d);
                paint.setStyle(Paint.Style.STROKE);
                paint.setStrokeCap(Paint.Cap.ROUND);
                paint.setStrokeWidth(radius * .2f);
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
        bar.addView(clear, new FrameLayout.LayoutParams(h.dp(44), -1, Gravity.END));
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
        int margin = Math.max(0, (h.surface.getWidth() - h.surface.left - h.surface.right - span) / 2);
        int left = (int) (.8f * ((h.surface.cellWidth - h.surface.iconSize) / 2));
        int right = (int) (.8f * ((h.surface.cellHeight - h.surface.iconSize) / 2));
        grid.setPaddingRelative(Math.max(0, margin - left), start, Math.max(0, margin - right),
            h.dp(26) + h.surface.bottom);
        FrameLayout.LayoutParams railBounds = new FrameLayout.LayoutParams(-2, -1, Gravity.END);
        railBounds.topMargin = fieldBottom;
        body.addView(index, railBounds);
        list.filter("", grid);
        View empty = grid.getEmptyView();
        if (empty instanceof TextView) {
            TextView message = (TextView) empty;
            message.setGravity(Gravity.TOP | Gravity.CENTER_HORIZONTAL);
            message.setPadding(h.dp(16), start + h.dp(40), h.dp(16), 0);
            message.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 20);
            message.setTextColor(0xeeffffff);
            Drawable symbol = h.getDrawable(R.drawable.search).mutate();
            symbol.setBounds(0, 0, h.dp(54), h.dp(54));
            message.setCompoundDrawables(null, symbol, null, null);
        }
        field.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int a, int b, int c) {}
            public void afterTextChanged(Editable t) {}
            public void onTextChanged(CharSequence s, int a, int b, int c) {
                boolean query = s.length() > 0;
                hint.setTextColor(query ? Color.TRANSPARENT : Color.WHITE);
                clear.setVisibility(query ? VISIBLE : GONE);
                field.setPaddingRelative(h.dp(38), 0, h.dp(query ? 32 : 12), 0);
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

    private void positionHint(float t) {
        float center = span / 2 - hint.getWidth() / 2;
        float x = center + (h.dp(12) - center) * t;
        hint.setTranslationX(hint.getLayoutDirection() == LAYOUT_DIRECTION_RTL ? -x : x);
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
            field.setText("");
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
        int delta = span - (list ? cancelWidth : 0) - initial;
        searchAnimation = ValueAnimator.ofFloat(0, 1);
        searchAnimation.setDuration(h.reduced ? 0 : 300);
        searchAnimation.addUpdateListener(a -> {
            float u = (float) a.getAnimatedValue();
            float t = from + ((list ? 1 : 0) - from) * u;
            mode.setAlpha(t);
            positionHint(t);
            float fade = opacity + ((list ? 1 : 0) - opacity) * u;
            body.setAlpha(fade);
            setAlpha(1 - fade);
            int width = initial + (int) (delta * u);
            if (field.getLayoutParams().width != width) {
                field.getLayoutParams().width = width;
                field.requestLayout();
            }
            if (a.getAnimatedFraction() >= 1) {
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

    // The same signed displacement applies to the grouped grid, A–Z and
    // expanded categories. Only the top edge of the grouped grid previews A–Z.
    private final class EdgeFrame extends FrameLayout {
        private final ListView panel;
        private View scroll;
        private float downX, anchor, shift, releaseShift;
        private long released;
        private int edge;
        private boolean consumed, scrolled;

        EdgeFrame(ListView panel) {
            super(LibraryShelf.this.h);
            this.panel = panel;
        }

        @Override
        protected boolean drawChild(Canvas c, View child, long time) {
            // The opaque part of the search header repeats the same dimmed
            // wallpaper as the backdrop. Skip both it and the rows behind
            // it, keeping the fade below the bar and the bar itself intact.
            if (panel != null || !aligned || child == bar)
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
                int center = h.surface.getHeight() / 2 - h.surface.top;
                int top = Math.min(getHeight() - panel.getHeight(), center - panel.getHeight() / 2);
                panel.offsetTopAndBottom(Math.max(0, top) - panel.getTop());
            }
        }

        private View scrollTarget(MotionEvent event) {
            float x = event.getX(), y = event.getY();
            if (panel != null) {
                return x >= panel.getX() && x < panel.getX() + panel.getWidth()
                    && y >= panel.getY() && y < panel.getY() + panel.getHeight() ? panel : null;
            }
            if (y < bar.getBottom())
                return null;
            if (!listing)
                return LibraryShelf.this;
            Index index = (Index) results.getTag();
            if (index.getVisibility() == VISIBLE && x >= index.getLeft() && x < index.getRight()
                && y >= index.getTop() + index.origin
                && y < index.getTop() + index.origin + index.step * index.positions.size())
                return null;
            return results.isShown() ? results : null;
        }

        private void translate(float amount) {
            shift = amount;
            if (h.reduced)
                return;
            if (panel != null) {
                panel.setTranslationY(amount);
            } else {
                stack.setTranslationY(amount);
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
                float seconds = (System.nanoTime() - released) * 1e-9f;
                float value = releaseShift * Home.pullReturn(seconds);
                if (Math.abs(value) < .5f || !isAttachedToWindow()) {
                    translate(0);
                    return;
                }
                translate(value);
                postOnAnimation(this);
            }
        };

        private void resetEdge() {
            removeCallbacks(spring);
            translate(0);
            scroll = null;
            edge = 0;
        }

        private void release(boolean commit) {
            boolean grouped = scroll == LibraryShelf.this;
            // Returning to the top from lower rows is still a scroll. A new
            // pull starting at the top can deliberately reveal the index.
            boolean enter = grouped && !scrolled && commit && shift > 0 && body.getAlpha() > 0;
            scroll = null;
            edge = 0;
            consumed = true;
            removeCallbacks(spring);
            if (h.reduced || Math.abs(shift) < .5f) {
                translate(0);
            } else {
                releaseShift = shift;
                released = System.nanoTime();
                postOnAnimation(spring);
            }
            if (enter && field.requestFocus())
                setList(true, true);
            else if (grouped)
                preview(0);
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
            float x = event.getX(), y = event.getY();
            if (action == MotionEvent.ACTION_DOWN) {
                // A fading layer must never deliver a tap to the app below.
                consumed = closingCategory || (panel == null && (category != null
                    || (!listing && body.getVisibility() == VISIBLE && y >= bar.getBottom())));
                if (consumed)
                    return true;
                downX = x;
                anchor = y;
                scrolled = false;
                edge = 0;
                scroll = scrollTarget(event);
            }
            if (consumed)
                return true;
            if (scroll == null)
                return super.dispatchTouchEvent(event);
            if (action == MotionEvent.ACTION_POINTER_DOWN) {
                if (edge == 0)
                    cancelChild(event);
                release(false);
                return true;
            }
            if (action == MotionEvent.ACTION_MOVE) {
                if (edge == 0) {
                    float dy = y - anchor;
                    if (!scrolled && (Math.abs(dy) <= slop || Math.abs(dy) <= Math.abs(x - downX)))
                        return super.dispatchTouchEvent(event);
                    int direction = dy > 0 ? 1 : -1;
                    if (dy == 0 || scroll.canScrollVertically(-direction)) {
                        // Leave ordinary scroll and fling entirely with the child.
                        // Rebase so reaching an edge costs no second touch slop.
                        scrolled = true;
                        anchor = y;
                        return super.dispatchTouchEvent(event);
                    }
                    cancelChild(event);
                    removeCallbacks(spring);
                    edge = direction;
                    anchor += (scrolled ? 0 : direction * slop) - 2 * shift;
                }
                float offset = (y - anchor) * .5f;
                translate(edge > 0 ? Math.max(0, offset) : Math.min(0, offset));
                if (scroll == LibraryShelf.this && !scrolled && edge > 0)
                    preview(Home.pull(shift / h.dp(100)));
                return true;
            }
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                if (edge != 0) {
                    release(action == MotionEvent.ACTION_UP);
                    return true;
                }
                scroll = null;
            }
            return super.dispatchTouchEvent(event);
        }

        @Override
        protected void onDetachedFromWindow() {
            resetEdge();
            super.onDetachedFromWindow();
        }
    }

    @Override
    protected void onScrollChanged(int x, int y, int oldX, int oldY) {
        super.onScrollChanged(x, y, oldX, oldY);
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
        lenses.detach();
        if (searchAnimation != null)
            searchAnimation.cancel();
        if (categoryAnimation != null)
            categoryAnimation.cancel();
        super.onDetachedFromWindow();
    }

    // Keep one adapter position per app. A heading belongs to the first row
    // in its bucket, so selection, long press and IME actions still use Item.
    private final class Index extends View {
        final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        final GridView grid;
        final String[] headings;
        final ArrayList<Integer> positions = new ArrayList<>();
        final int ascent, pitch, gutter, screenTop;
        int widest, last = -1;
        float step, origin;

        Index(GridView grid, List<Item> apps, int screenTop) {
            super(LibraryShelf.this.h);
            this.grid = grid;
            this.screenTop = screenTop;
            headings = new String[apps.size()];
            paint.setTypeface(h.art.font);
            paint.setTextSize(h.density * 10.75f);
            paint.setTextAlign(Paint.Align.CENTER);
            paint.setColor(Color.WHITE);
            pitch = h.dp(13.5f);
            ascent = pitch - h.dp(2);
            gutter = h.dp(6);
            String previous = null;
            for (int i = 0; i < apps.size(); i++) {
                String section = apps.get(i).section;
                if (section == null)
                    section = "#";
                if (section.equals(previous))
                    continue;
                previous = headings[i] = section;
                positions.add(i);
                widest = Math.max(widest, (int) paint.measureText(section));
            }
            setContentDescription("Jump to letter");
            setFocusable(!positions.isEmpty());
        }
        @Override
        public void onInitializeAccessibilityNodeInfo(AccessibilityNodeInfo info) {
            super.onInitializeAccessibilityNodeInfo(info);
            info.setScrollable(positions.size() > 1);
            info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_FORWARD);
            info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_BACKWARD);
        }
        @Override
        public boolean performAccessibilityAction(int action, android.os.Bundle args) {
            if (action != AccessibilityNodeInfo.ACTION_SCROLL_FORWARD
                && action != AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD)
                return super.performAccessibilityAction(action, args);
            boolean next = action == AccessibilityNodeInfo.ACTION_SCROLL_FORWARD;
            int current = grid.getFirstVisiblePosition();
            for (int i = next ? 0 : positions.size() - 1; i >= 0 && i < positions.size(); i += next ? 1 : -1) {
                int row = positions.get(i);
                if (next ? row > current : row < current) {
                    grid.setSelectionFromTop(row, 0);
                    setContentDescription("Jump to letter, " + headings[row]);
                    return true;
                }
            }
            return false;
        }
        @Override
        protected void onMeasure(int w, int height) {
            // The IME clips the lower part of the rail. Its appearance must
            // not compress the alphabet, skip sections or remap touch targets.
            int available = MeasureSpec.getSize(height);
            int full = Math.max(available, h.surface.getHeight() - screenTop);
            step = Math.min(pitch, full / (float) Math.max(1, positions.size()));
            origin = Math.max(0, (full - step * positions.size()) * .5f - h.dp(.7f));
            setMeasuredDimension(resolveSize(widest + gutter, w), available);
        }
        @Override
        protected void onDraw(Canvas c) {
            float x = getLayoutDirection() == LAYOUT_DIRECTION_RTL ? gutter + widest / 2f : widest / 2f;
            c.save();
            c.translate(x, origin);
            float scale = step / pitch;
            c.scale(scale, scale);
            for (int i = 0; i < positions.size(); i++)
                c.drawText(headings[positions.get(i)], 0, i * pitch + ascent, paint);
            c.restore();
        }
        @Override
        public boolean onTouchEvent(MotionEvent e) {
            if (!listing || step == 0 || getVisibility() != VISIBLE)
                return false;
            float y = e.getY() - origin;
            if (e.getActionMasked() == MotionEvent.ACTION_DOWN && (y < 0 || y >= positions.size() * step))
                return false;
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                case MotionEvent.ACTION_MOVE:
                    int i = (int) (y / step);
                    if (y >= 0 && i < positions.size() && i != last && y - i * step < step * ascent / pitch) {
                        last = i;
                        grid.smoothScrollBy(0, 0);
                        grid.setSelectionFromTop(positions.get(i), 0);
                        performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                    }
                    break;
                case MotionEvent.ACTION_CANCEL:
                case MotionEvent.ACTION_UP:
                    last = -1;
                    break;
            }
            return true;
        }
    }

    static View resultRow(Home home, ViewGroup parent, View old, Item item, int position, int count) {
        Result cell = old instanceof Result ? (Result) old : new Result(home);
        Index index = parent.getTag() instanceof Index ? (Index) parent.getTag() : null;
        String section = index != null && index.getVisibility() == VISIBLE && position < index.headings.length
            ? index.headings[position] : null;
        cell.heading.setText(section);
        cell.heading.setVisibility(section == null ? GONE : VISIBLE);
        cell.image.item = item;
        cell.image.invalidate();
        cell.name.setText(item.name);
        cell.rule.setVisibility(position + 1 < count ? VISIBLE : INVISIBLE);
        return cell;
    }

    private static final class Result extends LinearLayout {
        final TextView heading, name;
        final Home.Tile image;
        final View rule;
        Result(Home h) {
            super(h);
            setOrientation(VERTICAL);
            int size = (int) (h.surface.iconSize * .8f);
            int pitch = (int) (h.surface.cellWidth * .8f);
            heading = label(h, "", 16);
            heading.setTypeface(h.art.bold);
            heading.setGravity(Gravity.START | Gravity.TOP);
            heading.setPaddingRelative((pitch - size) / 2, h.dp(6), 0, h.dp(6));
            if (android.os.Build.VERSION.SDK_INT >= 28)
                heading.setAccessibilityHeading(true);
            addView(heading, -1, h.dp(34.5f));
            FrameLayout line = new FrameLayout(h);
            addView(line, -1, Math.max(h.dp(48), pitch));
            image = h.new Tile();
            image.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
            FrameLayout.LayoutParams tile = new FrameLayout.LayoutParams(size, size, Gravity.START | Gravity.CENTER_VERTICAL);
            tile.setMarginStart((pitch - size) / 2);
            line.addView(image, tile);
            name = label(h, "", 16);
            name.setIncludeFontPadding(false);
            name.setLetterSpacing(.035f);
            name.setTranslationY(.4f * h.density);
            name.setPaddingRelative(pitch + h.dp(12), 0, h.dp(12), 0);
            line.addView(name, -1, -1);
            rule = new View(h);
            rule.setBackgroundColor(0x48c5c5c5);
            FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-1, Math.max(1, h.dp(.5f)), Gravity.BOTTOM);
            lp.setMarginStart(pitch + h.dp(12));
            line.addView(rule, lp);
        }
    }
}
