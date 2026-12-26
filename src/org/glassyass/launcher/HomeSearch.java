// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.pm.ResolveInfo;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.os.Build;
import android.os.SystemClock;
import android.text.*;
import android.util.TypedValue;
import android.view.*;
import android.view.animation.LinearInterpolator;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.*;
import java.nio.ByteBuffer;
import java.util.ArrayList;
import org.glassyass.launcher.Home.Item;

// The Home overlay owns the backdrop, panel progress, safe area and initial focus.
final class HomeSearch {
    private static final int PRIMARY = 0xbfffffff, SECONDARY = 0x80ffffff, RULE = 0x1affffff;
    private static final int HIDE_IME = 1, SHOW_IME = 2;
    private static final LinearInterpolator LINEAR = new LinearInterpolator();
    private static native int stateBytes();
    private static native float configure(ByteBuffer state, int[] grid, int columns, int cell, int icon,
        int width, int height, boolean tablet, float density, boolean glass);
    private static native void margins(ByteBuffer state, int[] out, int width, int surfaceWidth,
        int left, int right, int paddingBottom, int insetBottom, int surfaceBottom);
    private static native int hitStart(ByteBuffer state, int width, int padding, float textWidth);
    private static native int nextChip(ByteBuffer state, int width);
    private static native int chipPlan(ByteBuffer state, int[] widths, int count);
    private static native int focusOffset(int height, int top, int row);
    private static native int pull(ByteBuffer state, int action, int pointer, float x, float y, int slop,
        boolean canUp, boolean canDown, boolean focused, boolean hasText);
    private static native int arrivalFrame(float[] out, int position, float fraction);

    // route_metric in routes.h. Android reads these once per overlay.
    private static final int LIST_BOTTOM = 0, FIELD = 1, CORNER = 2, STROKE = 3, ELEVATION = 4,
        START = 5, END = 6, LENS_W = 7, LENS_H = 8, LENS_START = 9, INSET = 10, TAG = 11,
        SCAN = 12, SCANNER = 13, HEADING = 14, GAP = 15, LABEL_INSET = 16, TITLE_TOP = 17,
        ROW = 18, EMPTY = 19, HISTORY = 20, DIVIDER = 21, ARRIVAL_MS = 22;
    private static native void metrics(int[] out, float[] detail, int icon, float density, int width);
    private static native void glyph(float[] out, int width, int height, float density);
    private static native void imeMargins(ByteBuffer state, int[] out, int width, int surfaceWidth,
        int left, int right, int paddingBottom, int insetBottom, int surfaceBottom);
    private static native int revealOffset(int height, float shift, int top, int rowTop, int rowHeight, float density);
    private static native boolean blankTap(float y, int scroll, int top, int bottom);
    private static native boolean allowSubmit(long now, long previous);
    private static native void suggestionRows(int[] out, int available, int columns);
    private static native int resultRows(ByteBuffer state, int[] out, int available,
        int width, int padding, float textWidth);
    private static native int resultPlan(ByteBuffer state, int[] out, int[] indices, int available,
        boolean expanded, boolean previous, int width, int padding, float textWidth);

    private final int[] px = new int[23];
    private final float[] detail = new float[2]; // locator center, caption increment
    // Reuse the grid snapshot for suggestions, then the title and eight cells.
    private static final int ARRIVE = 1, FIRST = 2, DIVIDE = 4;
    private final int[] rows = new int[12];
    private final int[] indices = new int[8]; // FIND_RESULTS, also fits both suggestion rows
    private final Home h;
    private final ByteBuffer state = ByteBuffer.allocateDirect(stateBytes());
    private final int[] spacing = new int[3]; // list inset, field margin, IME translation
    private final float[] frame = new float[2]; // alpha, vertical translation
    private final int columns, pitch, icon, cellTop, labelWidth;
    private final ScrollView scroll;
    private final LinearLayout content, suggestions;
    private final FrameLayout bar;
    final EditText input;
    private final TextView hit;
    private final View action;
    private ImageView scanner;
    private final Catalog.SearchIndex index;
    private final ArrayList<Item> matches = new ArrayList<>();
    private boolean expanded, revealFirst;
    private Item target;
    private Home.Tile firstIcon;
    private long lastSubmit = Long.MIN_VALUE;

    boolean canDismiss() {
        return inputEmpty() && !scroll.canScrollVertically(1);
    }

    HomeSearch(Home home, LinearLayout box) {
        h = home;
        Surface s = h.surface;
        boolean glass = h.blur() || h.look.get(Look.SEARCH,Look.MODE)!=Look.ORIGINAL;
        int[] grid = rows;
        float lensAlpha = configure(state, grid, s.gridColumns, s.cellWidth, s.iconSize, s.getWidth(), s.getHeight(),
            s.tabletMotion, h.density, glass);
        columns = grid[0];
        pitch = grid[1];
        icon = grid[2];
        cellTop = grid[4];
        labelWidth = grid[6];
        metrics(px, detail, icon, h.density, s.getWidth());
        scroll = new SearchScroll();
        scroll.setVerticalScrollBarEnabled(false);
        scroll.setClipToPadding(false);
        scroll.setOverScrollMode(View.OVER_SCROLL_IF_CONTENT_SCROLLS);
        content = h.column();
        scroll.addView(content, -1, -2);
        // A fixed list viewport keeps the upward dismissal gate independent
        // of the IME. Only the bottom field rides above the keyboard.
        FrameLayout viewport = new FrameLayout(h);
        box.addView(viewport, -1, -1);
        viewport.addView(scroll, -1, -1);
        scroll.setPadding(0, grid[3], 0, px[LIST_BOTTOM]);
        // ScrollView handles its own touch stream, so detect taps only in
        // the unoccupied area. Child taps and swipes keep their normal route.
        GestureDetector blank = new GestureDetector(h, new GestureDetector.SimpleOnGestureListener() {
            @Override public boolean onSingleTapUp(MotionEvent event) {
                return inputEmpty() && blankTap(event.getY(), scroll.getScrollY(), content.getTop(),
                    content.getBottom()) && h.panels.back();
            }
        });
        scroll.setOnTouchListener((v, e) -> {
            blank.onTouchEvent(e);
            return false;
        });

        bar = new FrameLayout(h);
        FrameLayout.LayoutParams field = new FrameLayout.LayoutParams(-1, px[FIELD]);
        field.bottomMargin = grid[5];
        field.gravity = Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL;
        viewport.addView(bar, field);
        bar.setClickable(true);
        GradientDrawable background = glass
            ? GlassPane.abovePanel(h, bar, 0x80868686, px[CORNER], .3f, PanelHost.SEARCH_TINT)
            : h.rounded(0xfff1f1f1, 24);
        if (glass)
            background.setStroke(px[STROKE], 0x50ffffff);
        bar.setBackground(background);
        bar.setElevation(px[ELEVATION]);
        bar.setClipToOutline(true);
        int tint = grid[7];
        int ink = h.look.color(Look.PEBBLE,glass ? Color.WHITE : Color.BLACK);
        input = h.field("Search");
        input.setMinHeight(0);
        // The search field has a neutral wash over the wallpaper sample.
        // Keep it below the text and controls, independent of the shared lens.
        input.setBackground(glass && h.look.get(Look.SEARCH,Look.MODE)==Look.ORIGINAL
            ? h.rounded(0x6b868680, 24) : null);
        input.setSaveEnabled(false);
        input.setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO_EXCLUDE_DESCENDANTS);
        input.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        input.setImeOptions(EditorInfo.IME_ACTION_SEARCH | EditorInfo.IME_FLAG_NO_EXTRACT_UI
            | EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING);
        input.setFilters(new InputFilter[] {new InputFilter.LengthFilter(1000)});
        input.setTypeface(h.art.font);
        input.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 18);
        input.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        input.setTextAlignment(View.TEXT_ALIGNMENT_GRAVITY);
        input.setIncludeFontPadding(false);
        input.setLetterSpacing(.022f);
        input.setTextColor(ink);
        input.setHintTextColor(tint);
        input.setPaddingRelative(px[START], 0, px[END], 0);
        bar.addView(input, -1, -1);
        ImageView lens = new ImageView(h);
        lens.setImageResource(R.drawable.search);
        lens.setColorFilter(glass ? Color.WHITE : tint);
        lens.setAlpha(lensAlpha);
        // Compensate for the inset path in the local magnifier vector.
        lens.setScaleX(1.28f);
        lens.setScaleY(1.28f);
        lens.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        FrameLayout.LayoutParams glassIcon =
            new FrameLayout.LayoutParams(px[LENS_W], px[LENS_H], Gravity.START | Gravity.CENTER_VERTICAL);
        glassIcon.setMarginStart(px[LENS_START]);
        bar.addView(lens, glassIcon);
        hit = label("", 18, ink);
        hit.setPadding(px[INSET], 0, px[INSET], 0);
        hit.setBackground(ripple(grid[8], 12));
        hit.setOnClickListener(v -> submit());
        FrameLayout.LayoutParams tag = new FrameLayout.LayoutParams(-2, px[TAG], Gravity.CENTER_VERTICAL | Gravity.START);
        tag.setMarginEnd(px[END]);
        bar.addView(hit, tag);
        action = new View(h) {
            final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
            final float[] shape = new float[13];
            @Override protected void onSizeChanged(int w, int hgt, int oldW, int oldH) {
                super.onSizeChanged(w, hgt, oldW, oldH);
                glyph(shape, w, hgt, h.density);
            }
            @Override protected void onDraw(Canvas c) {
                paint.setColor(tint);
                if (inputEmpty()) {
                    for (int i = 1; i <= 3; i++)
                        c.drawCircle(shape[0], shape[i], shape[4], paint);
                } else {
                    c.drawCircle(shape[5], shape[6], shape[7], paint);
                    paint.setStrokeCap(Paint.Cap.ROUND);
                    paint.setStrokeWidth(shape[8]);
                    paint.setColor(glass ? 0xff5e5e62 : Color.WHITE);
                    c.drawLine(shape[9], shape[10], shape[11], shape[12], paint);
                    c.drawLine(shape[9], shape[12], shape[11], shape[10], paint);
                }
            }
        };
        action.setOnClickListener(v -> {
            if (inputEmpty()) {
                h.close();
                h.catalog.searchOptions();
            } else {
                input.getText().clear();
            }
        });
        bar.addView(action, new FrameLayout.LayoutParams(px[FIELD], -1, Gravity.END));
        attachScanner(tint);
        // Insets may arrive before the first layout, or without changing the
        // list bounds. Android 11+ also delivers the intermediate frames.
        updateMargins(box, s.getRootWindowInsets());
        if (Build.VERSION.SDK_INT >= 30 && !h.reduced)
            followKeyboard(box);
        bar.setOnApplyWindowInsetsListener((v, insets) -> {
            if (!imeAnimating)
                updateMargins(box, insets);
            return insets;
        });
        box.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> {
            if (r - l != or - ol)
                updateMargins(box, v.getRootWindowInsets());
        });
        bar.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> {
            if (r - l != or - ol)
                placeHit();
        });
        suggestions = h.column();
        index = h.catalog.new SearchIndex();
        buildSuggestions();
        input.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            public void onTextChanged(CharSequence s, int start, int before, int count) {}
            public void afterTextChanged(Editable s) {
                refresh();
            }
        });
        input.setOnEditorActionListener((v, id, event) -> {
            if (id != EditorInfo.IME_ACTION_SEARCH && (event == null || event.getKeyCode() != KeyEvent.KEYCODE_ENTER))
                return false;
            if (event == null || (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0))
                submit();
            return true;
        });
        refresh();
    }

    private boolean imeAnimating;

    private void followKeyboard(LinearLayout box) {
        bar.setWindowInsetsAnimationCallback(new WindowInsetsAnimation.Callback(
                WindowInsetsAnimation.Callback.DISPATCH_MODE_CONTINUE_ON_SUBTREE) {
            @Override public void onPrepare(WindowInsetsAnimation animation) {
                if ((animation.getTypeMask() & WindowInsets.Type.ime()) != 0)
                    imeAnimating = true;
            }
            @Override public WindowInsets onProgress(WindowInsets insets, java.util.List<WindowInsetsAnimation> running) {
                if (imeAnimating)
                    updateMargins(box, insets);
                return insets;
            }
            @Override public void onEnd(WindowInsetsAnimation animation) {
                if ((animation.getTypeMask() & WindowInsets.Type.ime()) != 0) {
                    imeAnimating = false;
                    updateMargins(box, bar.getRootWindowInsets());
                    GlassPane.reposition(bar);
                }
            }
        });
    }

    private void updateMargins(LinearLayout box, WindowInsets insets) {
        int bottom = 0;
        if (insets != null)
            bottom = Build.VERSION.SDK_INT >= 30 ? insets.getInsets(WindowInsets.Type.ime()).bottom
                                                  : insets.getSystemWindowInsetBottom();
        if (Build.VERSION.SDK_INT >= 30)
            imeMargins(state, spacing, box.getWidth(), h.surface.getWidth(), box.getPaddingLeft(),
                box.getPaddingRight(), box.getPaddingBottom(), bottom, h.surface.bottom);
        else
            margins(state, spacing, box.getWidth(), h.surface.getWidth(), box.getPaddingLeft(),
                box.getPaddingRight(), box.getPaddingBottom(), bottom, h.surface.bottom);
        int listInset = spacing[0], margin = spacing[1];
        if (scroll.getPaddingLeft() != listInset)
            scroll.setPadding(listInset, scroll.getPaddingTop(), listInset, scroll.getPaddingBottom());
        if (Build.VERSION.SDK_INT >= 30)
            bar.setTranslationY(spacing[2]);
        FrameLayout.LayoutParams field = (FrameLayout.LayoutParams) bar.getLayoutParams();
        if (field.leftMargin != margin || field.rightMargin != margin) {
            field.leftMargin = field.rightMargin = margin;
            bar.setLayoutParams(field);
        }
    }

    // The scanner owns camera access. Don't pass the search query, request a
    // result, or offer a second launch route around a hidden or locked app.
    private void attachScanner(int tint) {
        if (px[SCANNER] == 0)
            return;
        for (String name : new String[] {"com.sec.android.app.camera.action.SCAN_QR_CODE",
                 "com.google.zxing.client.android.SCAN"}) {
            Intent intent = new Intent(name);
            if (name.startsWith("com.sec."))
                intent.setPackage("com.sec.android.app.camera");
            ResolveInfo ri = h.getPackageManager().resolveActivity(intent,
                android.content.pm.PackageManager.MATCH_DEFAULT_ONLY);
            ActivityInfo activity = ri == null ? null : ri.activityInfo;
            if (activity == null || !activity.exported || !activity.enabled
                || (activity.permission != null && h.checkSelfPermission(activity.permission)
                    != android.content.pm.PackageManager.PERMISSION_GRANTED))
                continue;
            Item app = null;
            for (Item entry : h.apps)
                if (entry.component.getPackageName().equals(activity.packageName)) {
                    if (!h.visible(entry)) {
                        app = null;
                        break;
                    }
                    app = entry;
                }
            if (app == null)
                continue;
            intent.setClassName(activity.packageName, activity.name);
            Item target = app;
            scanner = new ImageView(h);
            scanner.setImageResource(R.drawable.scan);
            scanner.setColorFilter(tint);
            scanner.setContentDescription("Scan QR code");
            scanner.setBackground(ripple(0, 20));
            scanner.setOnClickListener(v -> {
                if (!h.visible(target))
                    return;
                h.close();
                if (h.guard.requires(target))
                    h.guard.authenticate(() -> h.safe(intent));
                else
                    h.safe(intent);
            });
            FrameLayout.LayoutParams slot = new FrameLayout.LayoutParams(px[SCAN], px[FIELD], Gravity.END);
            slot.setMarginEnd(px[SCAN]);
            bar.addView(scanner, slot);
            break;
        }
    }

    private boolean inputEmpty() {
        return input.length() == 0;
    }

    // Both lists use this viewport. Observe dispatch so a drag starting on a
    // clickable row includes the DOWN and the MOVE that ScrollView intercepts.
    private final class SearchScroll extends ScrollView {
        private final int slop = ViewConfiguration.get(getContext()).getScaledTouchSlop();

        SearchScroll() {
            super(HomeSearch.this.h);
        }

        @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
            super.onLayout(changed, l, t, r, b);
            if ((revealFirst || (changed && getScrollY() == 0)) && target != null
                    && content.getChildCount() > 1 && getHeight() > 0) {
                View row = content.getChildAt(1);
                scrollTo(0, revealOffset(getHeight(), bar.getTranslationY(), content.getTop(),
                    row.getTop(), row.getHeight(), h.density));
                revealFirst = false;
            }
        }

        @Override public boolean dispatchTouchEvent(MotionEvent event) {
            int action = event.getActionMasked();
            boolean move = action == MotionEvent.ACTION_MOVE;
            boolean sample = move || action == MotionEvent.ACTION_DOWN;
            int ime = pull(state, action, sample ? event.getPointerId(0) : -1,
                sample ? event.getX() : 0, sample ? event.getY() : 0, slop,
                move && canScrollVertically(-1), move && canScrollVertically(1),
                move && input.isAttachedToWindow() && input.hasWindowFocus(), move && !inputEmpty());
            if (ime == SHOW_IME) {
                if (input.requestFocus() && input.isAttachedToWindow())
                    h.getSystemService(InputMethodManager.class)
                        .showSoftInput(input, InputMethodManager.SHOW_IMPLICIT);
            } else if (ime == HIDE_IME) {
                h.getSystemService(InputMethodManager.class).hideSoftInputFromWindow(input.getWindowToken(), 0);
            }
            return super.dispatchTouchEvent(event);
        }

        @Override protected void onDetachedFromWindow() {
            pull(state, MotionEvent.ACTION_CANCEL, -1, 0, 0, slop, false, false, false, false);
            super.onDetachedFromWindow();
        }
    }

    private void submit() {
        long now = SystemClock.uptimeMillis();
        if (target != null && allowSubmit(now, lastSubmit)) {
            lastSubmit = now;
            open(target, true, firstIcon);
        }
    }

    private void open(Item app, boolean remember, View source) {
        if (!h.visible(app) || !input.isAttachedToWindow())
            return;
        if (remember && !h.guard.requires(app))
            h.catalog.remember(app);
        h.launchFrom(app, source);
    }

    private void placeHit() {
        int start = target == null ? -1 : hitStart(state, bar.getWidth(), input.getPaddingStart(),
            input.getPaint().measureText(input.getText().toString()));
        placeHit(start);
    }

    private void placeHit(int start) {
        if (start < 0) {
            hit.setVisibility(View.GONE);
            return;
        }
        FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) hit.getLayoutParams();
        lp.setMarginStart(start);
        hit.setLayoutParams(lp);
        hit.setText(target.name);
        hit.setVisibility(View.VISIBLE);
    }

    private TextView label(String name, int size, int color) {
        TextView v = h.title(name, size);
        v.setTextSize(TypedValue.COMPLEX_UNIT_DIP, size);
        v.setSingleLine();
        v.setEllipsize(TextUtils.TruncateAt.END);
        v.setTextColor(color);
        return v;
    }

    private RippleDrawable ripple(int color, int radius) {
        return new RippleDrawable(ColorStateList.valueOf(0x33ffffff), h.rounded(color, radius),
            h.rounded(Color.WHITE, radius));
    }

    private TextView heading(LinearLayout parent, String title, String button, boolean line) {
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(0, px[INSET], 0, px[INSET]);
        TextView heading = label(title, 14, PRIMARY);
        TextView more = label(button, 14, SECONDARY);
        // Keep the line box independent of FreeSans's extra ascent/descent.
        heading.setTypeface(h.art.bold);
        more.setTypeface(h.art.bold);
        heading.setIncludeFontPadding(false);
        more.setIncludeFontPadding(false);
        row.addView(heading, new LinearLayout.LayoutParams(0, px[HEADING], 1));
        if (button != null)
            row.addView(more, -2, px[HEADING]);
        parent.addView(row, -1, -2);
        if (line)
            divider(parent, 0);
        return more;
    }

    private void divider(LinearLayout parent, int offset) {
        View v = new View(h);
        v.setBackgroundColor(RULE);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, px[STROKE]);
        lp.setMarginStart(offset);
        parent.addView(v, lp);
    }

    private Home.Tile tile(Item item) {
        Home.Tile v = h.new Tile();
        v.item = item;
        return v;
    }

    private void bind(View v, Home.Tile source, Item item, boolean remember) {
        v.setContentDescription(item.name);
        v.setOnClickListener(button -> open(item, remember, source));
        v.setOnLongClickListener(button -> {
            h.close();
            h.menu(item);
            return true;
        });
    }

    private void buildSuggestions() {
        // The reference list decoration adds 8 dp before the first item,
        // independently of the header's own vertical padding.
        suggestions.setPadding(px[INSET], px[INSET], px[INSET], px[GAP]);
        if (h.prefs.getBoolean("suggest", true))
            index.find("", matches, indices);
        if (!matches.isEmpty()) {
            suggestionRows(rows, matches.size(), columns);
            boolean two = rows[1] > rows[0];
            TextView more = heading(suggestions, "Suggestions", two ? "See more" : null, false);
            LinearLayout card = h.column();
            card.setBackground(h.rounded(0x33efefef, 24));
            card.setClipToOutline(true);
            card.setPadding(0, 0, 0, h.labels ? px[GAP] : 0);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
            lp.topMargin = px[ELEVATION];
            suggestions.addView(card, lp);
            for (int first = 0; first < rows[1]; first += columns) {
                LinearLayout row = new LinearLayout(h);
                row.setWeightSum(columns);
                for (int j = first; j < (first == 0 ? rows[0] : rows[1]); j++) {
                    Item app = matches.get(j);
                    LinearLayout cell = h.column();
                    cell.setGravity(Gravity.CENTER_HORIZONTAL);
                    cell.setPadding(0, cellTop, 0, 0);
                    cell.setBackground(ripple(0, 16));
                    Home.Tile source = tile(app);
                    cell.addView(source, icon, icon);
                    if (h.labels) {
                        TextView name = label(app.name, 13, h.look.color(Look.RESULT));
                        name.setTextSize(TypedValue.COMPLEX_UNIT_PX, h.surface.captions.getTextSize() + detail[1]);
                        name.setLetterSpacing(.023f);
                        name.setIncludeFontPadding(false);
                        name.setGravity(Gravity.CENTER);
                        name.setPadding(px[LABEL_INSET], 0, px[LABEL_INSET], 0);
                        cell.addView(name, -1, -1);
                    }
                    bind(cell, source, app, false);
                    row.addView(cell, new LinearLayout.LayoutParams(0, pitch, 1));
                }
                card.addView(row, -1, first == 0 ? pitch : 0);
                if (first != 0) {
                    row.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
                    more.setOnClickListener(v -> {
                        boolean show = row.getLayoutParams().height == 0;
                        more.setText(show ? "See less" : "See more");
                        row.setImportantForAccessibility(show ? View.IMPORTANT_FOR_ACCESSIBILITY_AUTO
                            : View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
                        more.setEnabled(false);
                        ValueAnimator anim = ValueAnimator.ofInt(show ? 0 : pitch, show ? pitch : 0);
                        anim.setDuration(h.reduced ? 0 : h.getResources().getInteger(android.R.integer.config_shortAnimTime));
                        anim.addUpdateListener(a -> {
                            row.getLayoutParams().height = (int) a.getAnimatedValue();
                            row.requestLayout();
                            if (a.getAnimatedFraction() == 1)
                                more.setEnabled(true);
                        });
                        anim.start();
                    });
                }
            }
        }
        if (!h.prefs.getBoolean("recents", true))
            return;
        ArrayList<Item> recent = h.catalog.recentApps(px[HISTORY]);
        if (recent.isEmpty())
            return;
        LinearLayout history = h.column();
        if (suggestions.getChildCount() > 0)
            history.setPadding(0, px[CORNER], 0, 0);
        suggestions.addView(history);
        heading(history, "History", "Delete", true).setOnClickListener(v -> {
            h.prefs.edit().remove("history").apply();
            suggestions.removeView(history);
        });
        View[] chips = new View[recent.size()];
        int[] gaps = indices; // History has at most six chips.
        for (int i = 0; i < chips.length; i++) {
            Item app = recent.get(i);
            LinearLayout chip = new LinearLayout(h);
            chips[i] = chip;
            chip.setGravity(Gravity.CENTER_VERTICAL);
            chip.setBackground(ripple(0x33efefef, 16));
            chip.setPadding(px[ELEVATION], px[ELEVATION], px[INSET], px[ELEVATION]);
            Home.Tile source = tile(app);
            chip.addView(source, px[HEADING], px[HEADING]);
            TextView name = label(app.name, 12, h.look.color(Look.RESULT));
            name.setPadding(px[ELEVATION], 0, 0, 0);
            name.setMaxWidth(labelWidth);
            chip.addView(name);
            bind(chip, source, app, true);
            chip.measure(0, 0);
            gaps[i] = chip.getMeasuredWidth();
        }
        LinearLayout line = null;
        int count = chipPlan(state, gaps, chips.length);
        for (int i = 0; i < count; i++) {
            if (gaps[i] == 0) {
                line = new LinearLayout(h);
                line.setPadding(0, px[GAP], 0, 0);
                history.addView(line, -1, -2);
            }
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(chips[i].getMeasuredWidth(), -2);
            lp.setMarginStart(gaps[i]);
            line.addView(chips[i], lp);
        }
    }

    private void refresh() {
        boolean empty = inputEmpty();
        if (scanner != null)
            scanner.setVisibility(empty ? View.VISIBLE : View.GONE);
        action.setContentDescription(empty ? "Search settings" : "Clear search");
        action.invalidate();
        expanded = false;
        scroll.scrollTo(0, 0);
        String text = input.getText().toString();
        String q = Home.fold(text.trim());
        int start = -1;
        if (q.isEmpty()) {
            matches.clear();
            content.removeAllViews();
            content.addView(suggestions, -1, -2);
            target = null;
            firstIcon = null;
        } else {
            boolean previous = target != null;
            index.find(q, matches, indices);
            target = matches.isEmpty() ? null : matches.get(0);
            revealFirst = target != null;
            start = results(previous, target == null ? 0 : input.getPaint().measureText(text));
        }
        placeHit(start);
    }

    private int results(boolean previous, float textWidth) {
        content.removeAllViews();
        if (matches.isEmpty()) {
            TextView empty = label("No app found", 14, Color.WHITE);
            empty.setGravity(Gravity.CENTER);
            empty.setPadding(0, px[EMPTY], 0, px[EMPTY]);
            content.addView(empty, -1, -2);
            return -1;
        }
        int start = resultPlan(state, rows, indices, matches.size(), expanded, previous,
            bar.getWidth(), input.getPaddingStart(), textWidth);
        LinearLayout title = h.column();
        title.setPadding(px[INSET], px[TITLE_TOP], px[INSET], px[ELEVATION]);
        String button = expanded ? "Show Less" : "Show More";
        TextView more = heading(title, "Apps", rows[0] != 0 ? button + "  →" : null, true);
        more.setOnClickListener(v -> {
            expanded = rows[2] != 0;
            results(true, 0);
        });
        append(title, rows[3]);
        for (int i = 0; i < rows[1]; i++) {
            int flags = rows[4 + i];
            Item app = matches.get(i);
            LinearLayout cell = h.column();
            cell.setPadding(px[INSET], 0, px[INSET], 0);
            cell.setBackground(ripple(0, 16));
            LinearLayout row = new LinearLayout(h);
            row.setGravity(Gravity.CENTER_VERTICAL);
            row.setPadding(0, px[ROW], 0, px[ROW]);
            Home.Tile source = tile(app);
            if ((flags & FIRST) != 0)
                firstIcon = source;
            row.addView(source, icon, icon);
            TextView name = label(app.name, 16, h.look.color(Look.RESULT));
            name.setPaddingRelative(px[GAP], 0, 0, 0);
            row.addView(name, new LinearLayout.LayoutParams(0, -2, 1));
            if (h.homeSlot(app) >= 0)
                row.addView(locator(app), px[SCAN], px[SCAN]);
            cell.addView(row, -1, -2);
            if ((flags & DIVIDE) != 0)
                divider(cell, px[DIVIDER]);
            bind(cell, source, app, true);
            append(cell, flags);
        }
        return start;
    }

    private View locator(Item app) {
        View pin = new View(h) {
            final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
            final Path outline = new Path();
            @Override protected void onDraw(Canvas c) {
                c.translate(detail[0], detail[0]);
                c.scale(h.density, h.density);
                paint.setColor(SECONDARY);
                paint.setStyle(Paint.Style.STROKE);
                paint.setStrokeWidth(1.15f);
                outline.rewind();
                outline.moveTo(0, 7);
                outline.cubicTo(-2, 5.5f, -6, 3, -6, -1);
                outline.arcTo(-6, -7, 6, 5, 180, 180, false);
                outline.cubicTo(6, 3, 2, 5.5f, 0, 7);
                c.drawPath(outline, paint);
                c.drawCircle(0, -1, 2, paint);
            }
        };
        pin.setBackground(ripple(0, 18));
        pin.setContentDescription("Show " + app.name + " on Home");
        pin.setOnClickListener(v -> {
            int index = h.homeSlot(app);
            if (index >= 0 && h.visible(app)) {
                h.close();
                h.surface.locate(index);
            }
        });
        return pin;
    }

    private void append(View v, int flags) {
        int position = content.getChildCount();
        content.addView(v, -1, -2);
        if (h.reduced || (flags & ARRIVE) == 0)
            return;
        ValueAnimator arrival = ValueAnimator.ofFloat(0, 1);
        arrival.setStartDelay(applyArrival(v, position, 0));
        arrival.setDuration(px[ARRIVAL_MS]);
        arrival.setInterpolator(LINEAR);
        arrival.addUpdateListener(a -> applyArrival(v, position, a.getAnimatedFraction()));
        arrival.start();
    }

    private int applyArrival(View v, int position, float fraction) {
        int delay = arrivalFrame(frame, position, fraction);
        v.setAlpha(frame[0]);
        v.setTranslationY(frame[1]);
        return delay;
    }
}
