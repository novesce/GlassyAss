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
import org.json.JSONArray;
import org.json.JSONException;

// The Home overlay owns the backdrop, panel progress, safe area and initial focus.
final class HomeSearch {
    private static final int PRIMARY = 0xbfffffff, SECONDARY = 0x80ffffff, RULE = 0x1affffff;
    private static final int HIDE_IME = 1, SHOW_IME = 2;
    private static final LinearInterpolator LINEAR = new LinearInterpolator();
    private static native int stateBytes();
    private static native void configure(ByteBuffer state, int[] grid, int columns, int cell, int icon,
        int width, int height, boolean tablet, float density);
    private static native void margins(ByteBuffer state, int[] out, int width, int surfaceWidth,
        int left, int right, int paddingBottom, int insetBottom, int surfaceBottom);
    private static native int hitStart(ByteBuffer state, int width, int padding, float textWidth);
    private static native int nextChip(ByteBuffer state, int width);
    private static native int focusOffset(int height, int top, int row);
    private static native int pull(ByteBuffer state, int action, int pointer, float x, float y, int slop,
        boolean canUp, boolean canDown, boolean focused, boolean hasText);
    private static native int arrivalFrame(float[] out, int position, float fraction);

    private final Home h;
    private final ByteBuffer state = ByteBuffer.allocateDirect(stateBytes());
    private final int[] spacing = new int[2]; // list inset, field margin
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
    private long lastSubmit = -500;

    boolean canDismiss() {
        return inputEmpty() && !scroll.canScrollVertically(1);
    }

    private int dp(float value) {
        return h.dp(value);
    }

    HomeSearch(Home home, LinearLayout box) {
        h = home;
        Surface s = h.surface;
        int[] grid = new int[7];
        configure(state, grid, s.gridColumns, s.cellWidth, s.iconSize, s.getWidth(), s.getHeight(),
            s.tabletMotion, h.density);
        columns = grid[0];
        pitch = grid[1];
        icon = grid[2];
        cellTop = grid[4];
        labelWidth = grid[6];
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
        scroll.setPadding(0, grid[3], 0, dp(70));
        // ScrollView handles its own touch stream, so detect taps only in
        // the unoccupied area. Child taps and swipes keep their normal route.
        GestureDetector blank = new GestureDetector(h, new GestureDetector.SimpleOnGestureListener() {
            @Override public boolean onSingleTapUp(MotionEvent event) {
                float y = event.getY() + scroll.getScrollY();
                if (!inputEmpty() || (y >= content.getTop() && y < content.getBottom()))
                    return false;
                return h.panels.back();
            }
        });
        scroll.setOnTouchListener((v, e) -> {
            blank.onTouchEvent(e);
            return false;
        });

        bar = new FrameLayout(h);
        FrameLayout.LayoutParams field = new FrameLayout.LayoutParams(-1, dp(44));
        field.bottomMargin = grid[5];
        field.gravity = Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL;
        viewport.addView(bar, field);
        bar.setClickable(true);
        boolean glass = h.blur() || h.look.get(Look.SEARCH,Look.MODE)!=Look.ORIGINAL;
        GradientDrawable background = glass
            ? GlassPane.abovePanel(h, bar, 0x80868686, dp(24), .3f, PanelHost.SEARCH_TINT)
            : h.rounded(0xfff1f1f1, 24);
        if (glass)
            background.setStroke(Math.max(1, dp(.5f)), 0x50ffffff);
        bar.setBackground(background);
        bar.setElevation(dp(4));
        bar.setClipToOutline(true);
        int tint = glass ? 0x99ffffff : 0xff8b8b8b;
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
        input.setPaddingRelative(dp(42), 0, dp(38), 0);
        bar.addView(input, -1, -1);
        ImageView lens = new ImageView(h);
        lens.setImageResource(R.drawable.search);
        lens.setColorFilter(glass ? Color.WHITE : tint);
        lens.setAlpha(glass ? .70f : 1f);
        // Compensate for the inset path in the local magnifier vector.
        lens.setScaleX(1.28f);
        lens.setScaleY(1.28f);
        lens.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        FrameLayout.LayoutParams glassIcon =
            new FrameLayout.LayoutParams(dp(17), dp(18), Gravity.START | Gravity.CENTER_VERTICAL);
        glassIcon.setMarginStart(dp(14));
        bar.addView(lens, glassIcon);
        hit = label("", 18, ink);
        hit.setPadding(dp(8), 0, dp(8), 0);
        hit.setBackground(ripple(glass ? 0x33ffffff : 0x1a000000, 12));
        hit.setOnClickListener(v -> submit());
        FrameLayout.LayoutParams tag = new FrameLayout.LayoutParams(-2, dp(28), Gravity.CENTER_VERTICAL | Gravity.START);
        tag.setMarginEnd(dp(38));
        bar.addView(hit, tag);
        action = new View(h) {
            final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
            @Override protected void onDraw(Canvas c) {
                float x = getWidth() * .5f, y = getHeight() * .5f;
                paint.setColor(tint);
                if (inputEmpty()) {
                    x -= dp(2);
                    for (int i = -1; i <= 1; i++)
                        c.drawCircle(x, y + i * dp(7), 1.9f * h.density, paint);
                } else {
                    c.drawCircle(x, y, dp(9), paint);
                    paint.setStrokeCap(Paint.Cap.ROUND);
                    paint.setStrokeWidth(1.6f * h.density);
                    paint.setColor(glass ? 0xff5e5e62 : Color.WHITE);
                    float r = 3.2f * h.density;
                    c.drawLine(x - r, y - r, x + r, y + r, paint);
                    c.drawLine(x - r, y + r, x + r, y - r, paint);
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
        bar.addView(action, new FrameLayout.LayoutParams(dp(44), -1, Gravity.END));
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
        margins(state, spacing, box.getWidth(), h.surface.getWidth(), box.getPaddingLeft(),
            box.getPaddingRight(), box.getPaddingBottom(), bottom, h.surface.bottom);
        int listInset = spacing[0], margin = spacing[1];
        if (scroll.getPaddingLeft() != listInset)
            scroll.setPadding(listInset, scroll.getPaddingTop(), listInset, scroll.getPaddingBottom());
        if (Build.VERSION.SDK_INT >= 30)
            bar.setTranslationY(-Math.max(0, bottom - h.surface.bottom));
        FrameLayout.LayoutParams field = (FrameLayout.LayoutParams) bar.getLayoutParams();
        if (field.leftMargin != margin || field.rightMargin != margin) {
            field.leftMargin = field.rightMargin = margin;
            bar.setLayoutParams(field);
        }
    }

    // The scanner owns camera access. Don't pass the search query, request a
    // result, or offer a second launch route around a hidden or locked app.
    private void attachScanner(int tint) {
        if (h.surface.getWidth() < dp(240))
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
            FrameLayout.LayoutParams slot = new FrameLayout.LayoutParams(dp(36), dp(44), Gravity.END);
            slot.setMarginEnd(dp(36));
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
                int available = getHeight() - dp(52) + (int)bar.getTranslationY();
                scrollTo(0, focusOffset(available, content.getTop() + row.getTop(), row.getHeight()));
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
        if (target != null && now - lastSubmit >= 500) {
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
        row.setPadding(0, dp(8), 0, dp(8));
        TextView heading = label(title, 14, PRIMARY);
        TextView more = label(button, 14, SECONDARY);
        // Keep the line box independent of FreeSans's extra ascent/descent.
        heading.setTypeface(h.art.bold);
        more.setTypeface(h.art.bold);
        heading.setIncludeFontPadding(false);
        more.setIncludeFontPadding(false);
        row.addView(heading, new LinearLayout.LayoutParams(0, dp(20), 1));
        if (button != null)
            row.addView(more, -2, dp(20));
        parent.addView(row, -1, -2);
        if (line)
            divider(parent, 0);
        return more;
    }

    private void divider(LinearLayout parent, int offset) {
        View v = new View(h);
        v.setBackgroundColor(RULE);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, Math.max(1, dp(.5f)));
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
        suggestions.setPadding(dp(8), dp(8), dp(8), dp(12));
        ArrayList<Item> apps = new ArrayList<>();
        if (h.prefs.getBoolean("suggest", true))
            index.find("", apps);
        if (!apps.isEmpty()) {
            boolean two = apps.size() > columns;
            TextView more = heading(suggestions, "Suggestions", two ? "See more" : null, false);
            LinearLayout card = h.column();
            card.setBackground(h.rounded(0x33efefef, 24));
            card.setClipToOutline(true);
            card.setPadding(0, 0, 0, h.labels ? dp(12) : 0);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
            lp.topMargin = dp(4);
            suggestions.addView(card, lp);
            for (int first = 0; first < Math.min(apps.size(), 2 * columns); first += columns) {
                LinearLayout row = new LinearLayout(h);
                row.setWeightSum(columns);
                for (int j = first; j < Math.min(first + columns, apps.size()); j++) {
                    Item app = apps.get(j);
                    LinearLayout cell = h.column();
                    cell.setGravity(Gravity.CENTER_HORIZONTAL);
                    cell.setPadding(0, cellTop, 0, 0);
                    cell.setBackground(ripple(0, 16));
                    Home.Tile source = tile(app);
                    cell.addView(source, icon, icon);
                    if (h.labels) {
                        TextView name = label(app.name, 13, h.look.color(Look.RESULT));
                        name.setTextSize(TypedValue.COMPLEX_UNIT_PX, h.surface.captions.getTextSize() + .3f * h.density);
                        name.setLetterSpacing(.023f);
                        name.setIncludeFontPadding(false);
                        name.setGravity(Gravity.CENTER);
                        name.setPadding(dp(13), 0, dp(13), 0);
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
        ArrayList<Item> recent = new ArrayList<>();
        try {
            JSONArray keys = new JSONArray(h.prefs.getString("history", "[]"));
            for (int i = 0; i < Math.min(6, keys.length()); i++)
                for (Item app : h.apps)
                    if (app.key.equals(keys.optString(i)) && h.visible(app) && !h.guard.requires(app)) {
                        recent.add(app);
                        break;
                    }
        } catch (JSONException ignored) {
        }
        if (recent.isEmpty())
            return;
        LinearLayout history = h.column();
        if (suggestions.getChildCount() > 0)
            history.setPadding(0, dp(24), 0, 0);
        suggestions.addView(history);
        heading(history, "History", "Delete", true).setOnClickListener(v -> {
            h.prefs.edit().remove("history").apply();
            suggestions.removeView(history);
        });
        LinearLayout line = null;
        for (Item app : recent) {
            LinearLayout chip = new LinearLayout(h);
            chip.setGravity(Gravity.CENTER_VERTICAL);
            chip.setBackground(ripple(0x33efefef, 16));
            chip.setPadding(dp(4), dp(4), dp(8), dp(4));
            Home.Tile source = tile(app);
            chip.addView(source, dp(20), dp(20));
            TextView name = label(app.name, 12, h.look.color(Look.RESULT));
            name.setPadding(dp(4), 0, 0, 0);
            name.setMaxWidth(labelWidth);
            chip.addView(name);
            bind(chip, source, app, true);
            chip.measure(0, 0);
            int width = chip.getMeasuredWidth();
            int gap = nextChip(state, width);
            if (gap < 0)
                break;
            if (gap == 0) {
                line = new LinearLayout(h);
                line.setPadding(0, dp(12), 0, 0);
                history.addView(line, -1, -2);
            }
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(width, -2);
            lp.setMarginStart(gap);
            line.addView(chip, lp);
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
        String q = Home.fold(input.getText().toString().trim());
        if (q.isEmpty()) {
            matches.clear();
            content.removeAllViews();
            content.addView(suggestions, -1, -2);
            target = null;
            firstIcon = null;
        } else {
            index.find(q, matches);
            target = matches.isEmpty() ? null : matches.get(0);
            revealFirst = target != null;
            results();
        }
        placeHit();
    }

    private void results() {
        ArrayList<Object> previous = new ArrayList<>();
        for (int i = 0; i < content.getChildCount(); i++)
            previous.add(content.getChildAt(i).getTag());
        content.removeAllViews();
        if (matches.isEmpty()) {
            TextView empty = label("No app found", 14, Color.WHITE);
            empty.setGravity(Gravity.CENTER);
            empty.setPadding(0, dp(10), 0, dp(10));
            content.addView(empty, -1, -2);
            return;
        }
        LinearLayout title = h.column();
        title.setPadding(dp(8), dp(6), dp(8), dp(4));
        String button = expanded ? "Show Less" : "Show More";
        TextView more = heading(title, "Apps", matches.size() > 3 ? button + "  →" : null, true);
        more.setOnClickListener(v -> {
            expanded = !expanded;
            results();
        });
        append(title, "Apps", previous);
        int count = Math.min(matches.size(), expanded ? 8 : 3);
        for (int i = 0; i < count; i++) {
            Item app = matches.get(i);
            LinearLayout cell = h.column();
            cell.setPadding(dp(8), 0, dp(8), 0);
            cell.setBackground(ripple(0, 16));
            LinearLayout row = new LinearLayout(h);
            row.setGravity(Gravity.CENTER_VERTICAL);
            row.setPadding(0, dp(14), 0, dp(14));
            Home.Tile source = tile(app);
            if (i == 0)
                firstIcon = source;
            row.addView(source, icon, icon);
            TextView name = label(app.name, 16, h.look.color(Look.RESULT));
            name.setPaddingRelative(dp(12), 0, 0, 0);
            row.addView(name, new LinearLayout.LayoutParams(0, -2, 1));
            if (h.homeSlot(app) >= 0)
                row.addView(locator(app), dp(36), dp(36));
            cell.addView(row, -1, -2);
            if (i < count - 1)
                divider(cell, icon + dp(12));
            bind(cell, source, app, true);
            append(cell, app, previous);
        }
    }

    private View locator(Item app) {
        View pin = new View(h) {
            final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
            final Path outline = new Path();
            @Override protected void onDraw(Canvas c) {
                c.translate(getWidth() * .5f, getHeight() * .5f);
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

    private void append(View v, Object key, ArrayList<Object> previous) {
        v.setTag(key);
        int position = content.getChildCount();
        content.addView(v, -1, -2);
        if (h.reduced || previous.contains(key))
            return;
        ValueAnimator arrival = ValueAnimator.ofFloat(0, 1);
        arrival.setStartDelay(applyArrival(v, position, 0));
        arrival.setDuration(300);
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
