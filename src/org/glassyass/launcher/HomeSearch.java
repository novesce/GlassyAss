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
    private static final int PRIMARY = 0xf5ffffff, SECONDARY = 0xccffffff, RULE = 0x30ffffff;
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
    private static native void arrivalFrame(float[] out, float fraction);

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
    private static native void suggestionPlan(int[] out, int available, int columns, int pitch);
    private static native int resultRows(ByteBuffer state, int[] out, int available,
        int width, int padding, float textWidth);
    private static native int resultPlan(ByteBuffer state, int[] out, int[] indices, int available,
        boolean expanded, boolean previous, boolean reduced, int width, int padding, float textWidth);

    // The route metrics are followed by three search_cell records and
    // both suggestion rows. Reuse them for the lifetime of the overlay.
    private static final int SUGGEST=23, CHIP=SUGGEST+11, RESULT=CHIP+11, CARD_BOTTOM=RESULT+11,
        HISTORY_TOP=CARD_BOTTOM+1, CLEAR_INK=CARD_BOTTOM+2, LENS_INK=CARD_BOTTOM+3, GRID=CARD_BOTTOM+4;
    private static final int VERTICAL=1, REMEMBER=2, WRAP_ROW=4, RELATIVE=8;
    private static native void overlay(int[] grid,int[] out,float[] detail,float density,int width,
                                       int available,boolean labels,boolean glass);
    private final int[] px = new int[GRID+7];
    private final float[] detail = new float[2]; // locator center, caption increment
    // Reuse the grid snapshot for the title and eight result cells.
    private static final int SOURCE = 12, DIVIDERS = 13;
    private final int[] rows = new int[14];
    private final int[] indices = new int[8]; // FIND_RESULTS, also fits both suggestion rows
    private final Home h;
    private final ByteBuffer state = ByteBuffer.allocateDirect(stateBytes());
    private final int[] spacing = new int[3]; // list inset, field margin, IME translation
    private final float[] frame = new float[2]; // alpha, vertical translation
    private final int columns, pitch;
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
        index = h.catalog.new SearchIndex();
        if (h.prefs.getBoolean("suggest", true))
            index.find("", matches, indices, indices.length);
        overlay(grid,px,detail,h.density,s.getWidth(),matches.size(),h.labels,glass);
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
        input = h.field(h.tr("Search"));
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
        input.setTextSize(18);
        input.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        input.setTextAlignment(View.TEXT_ALIGNMENT_GRAVITY);
        input.setIncludeFontPadding(false);
        input.setLetterSpacing(.005f);
        input.setTextColor(ink);
        input.setHintTextColor(tint);
        input.setPaddingRelative(px[START], 0, px[END], 0);
        bar.addView(input, -1, -1);
        ImageView lens = new ImageView(h);
        lens.setImageResource(R.drawable.search);
        lens.setColorFilter(px[LENS_INK]);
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
        hit.setIncludeFontPadding(false);
        hit.setMinHeight(px[TAG]);
        hit.setPadding(px[INSET], 0, px[INSET], 0);
        hit.setBackground(ripple(grid[8], 12));
        hit.setOnClickListener(v -> submit());
        FrameLayout.LayoutParams tag = new FrameLayout.LayoutParams(-2, -2, Gravity.CENTER_VERTICAL | Gravity.START);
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
                    paint.setColor(px[CLEAR_INK]);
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
    private final class SearchScroll extends SpringScroll {
        private final int slop = ViewConfiguration.get(getContext()).getScaledTouchSlop();

        SearchScroll() {
            super(HomeSearch.this.h,false);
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
        v.setSingleLine();
        v.setEllipsize(TextUtils.TruncateAt.END);
        v.setTextColor(color);
        return v;
    }

    private RippleDrawable ripple(int color, int radius) {
        return new RippleDrawable(ColorStateList.valueOf(0x33ffffff), h.rounded(color, radius),
            h.rounded(Color.WHITE, radius));
    }

    private TextView headingLabel(String value, int color) {
        TextView text = label(h.tr(value), color == PRIMARY ? 17 : 14, color);
        text.setTypeface(color == PRIMARY ? h.art.bold : h.art.font);
        text.setIncludeFontPadding(false);
        return text;
    }

    private TextView heading(LinearLayout parent, String title, String button, boolean line) {
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setMinimumHeight(px[FIELD]);
        TextView heading = headingLabel(title, PRIMARY);
        if (android.os.Build.VERSION.SDK_INT >= 28) heading.setAccessibilityHeading(true);
        heading.setMinHeight(px[HEADING]);
        heading.setSingleLine(false);
        row.addView(heading, new LinearLayout.LayoutParams(0, -2, 1));
        TextView more = button == null ? null : headingLabel(button, SECONDARY);
        if (more != null) {
            more.setMinWidth(px[FIELD]);
            more.setMinHeight(px[FIELD]);
            more.setMaxWidth(Math.max(px[FIELD], h.surface.getWidth() / 2));
            more.setSingleLine(false);
            more.setPaddingRelative(px[INSET], 0, 0, 0);
            more.setGravity(Gravity.CENTER_VERTICAL | Gravity.END);
            more.setBackground(ripple(Color.TRANSPARENT, 16));
            row.addView(more, -2, -2);
        }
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

    private LinearLayout appCell(int at, Item item, boolean first, boolean rule) {
        int flags=px[at+10], icon=px[at], size=px[at+6];
        boolean vertical=(flags&VERTICAL)!=0;
        LinearLayout row=vertical?h.column():new LinearLayout(h);
        row.setGravity(vertical?Gravity.CENTER_HORIZONTAL:Gravity.CENTER_VERTICAL);
        LinearLayout cell=(flags&WRAP_ROW)!=0?h.column():row;
        if (cell!=row) cell.setPadding(px[INSET],0,px[INSET],0);
        // History padding overrides the ripple padding. Suggestions install the ripple last.
        if (!vertical) cell.setBackground(ripple(px[at+5],16));
        row.setPadding(px[at+1],px[at+2],px[at+3],px[at+4]);
        if (vertical) cell.setBackground(ripple(px[at+5],16));
        Home.Tile source=h.new Tile();
        source.item=item;
        if (first) firstIcon=source;
        row.addView(source,icon,icon);
        if (size!=0) {
            TextView name=label(vertical ? h.iconCaption(item) : item.name,size,h.look.color(Look.RESULT));
            if ((flags&RELATIVE)!=0) {
                name.setPaddingRelative(px[at+7],0,px[at+8],0);
                row.addView(name,new LinearLayout.LayoutParams(0,-2,1));
            } else {
                name.setPadding(px[at+7],0,px[at+8],0);
                if (vertical) {
                    name.setTextSize(TypedValue.COMPLEX_UNIT_PX,h.surface.captions.getTextSize()+detail[1]);
                    name.setLetterSpacing(.023f);
                    name.setIncludeFontPadding(false);
                    name.setGravity(Gravity.CENTER);
                    row.addView(name,-1,-1);
                } else {
                    name.setMaxWidth(px[at+9]);
                    row.addView(name);
                }
            }
        }
        if (cell!=row) {
            if (h.homeSlot(item)>=0) row.addView(locator(item),px[SCAN],px[SCAN]);
            cell.addView(row,-1,-2);
            if (rule) divider(cell,px[DIVIDER]);
        }
        cell.setContentDescription(item.name);
        cell.setOnClickListener(button -> open(item,(flags&REMEMBER)!=0,source));
        cell.setOnLongClickListener(button -> {
            h.close();
            h.menu(item);
            return true;
        });
        return cell;
    }

    private void buildSuggestions() {
        // The reference list decoration adds 8 dp before the first item,
        // independently of the header's own vertical padding.
        suggestions.setPadding(px[INSET], px[INSET], px[INSET], px[GAP]);
        if (px[GRID]!=0) {
            boolean two=px[GRID]>1;
            TextView more = heading(suggestions, "Suggestions", two ? "See more" : null, false);
            LinearLayout card = h.column();
            GradientDrawable group = h.rounded(0x29efeff5, 24);
            group.setStroke(px[STROKE], RULE);
            card.setBackground(group);
            card.setClipToOutline(true);
            card.setPadding(0, 0, 0, px[CARD_BOTTOM]);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
            lp.topMargin = px[ELEVATION];
            suggestions.addView(card, lp);
            for (int r = 0, at = GRID+1, j = 0; r < px[GRID]; ++r) {
                int end = px[at++], height = px[at++], toggle = px[at++];
                LinearLayout row = new LinearLayout(h);
                row.setWeightSum(columns);
                for (; j < end; j++) {
                    LinearLayout cell=appCell(SUGGEST,matches.get(j),false,false);
                    row.addView(cell, new LinearLayout.LayoutParams(0, pitch, 1));
                }
                card.addView(row, -1, height);
                if (toggle != 0) {
                    row.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
                    SpringMotion reveal = new SpringMotion(row, SpringMotion.CRISP, t -> {
                        int next = Math.round(pitch * t);
                        if (row.getLayoutParams().height == next) return;
                        row.getLayoutParams().height = next;
                        row.requestLayout();
                    });
                    more.setOnClickListener(v -> {
                        // Reverse from the current height and velocity on a second tap.
                        boolean show = !more.isActivated();
                        more.setActivated(show);
                        more.setText(h.tr(show ? "See less" : "See more"));
                        row.setImportantForAccessibility(show ? View.IMPORTANT_FOR_ACCESSIBILITY_AUTO
                            : View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
                        reveal.to(show ? 1 : 0);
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
        history.setPadding(0, px[HISTORY_TOP], 0, 0);
        suggestions.addView(history);
        heading(history, "History", "Delete", true).setOnClickListener(v -> {
            h.prefs.edit().remove("history").apply();
            suggestions.removeView(history);
        });
        View[] chips = new View[recent.size()];
        int[] gaps = indices; // History has at most six chips.
        for (int i = 0; i < chips.length; i++) {
            View chip=chips[i]=appCell(CHIP,recent.get(i),false,false);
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
            index.find(q, matches, indices, indices.length);
            target = matches.isEmpty() ? null : matches.get(0);
            revealFirst = target != null;
            start = results(previous, target == null ? 0 : input.getPaint().measureText(text));
        }
        placeHit(start);
    }

    private int results(boolean previous, float textWidth) {
        content.removeAllViews();
        if (matches.isEmpty()) {
            TextView empty = label(h.tr("No matching apps"), 17, PRIMARY);
            empty.setSingleLine(false);
            empty.setGravity(Gravity.CENTER);
            empty.setCompoundDrawablesWithIntrinsicBounds(0, R.drawable.search, 0, 0);
            empty.setCompoundDrawablePadding(px[INSET]);
            empty.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
            empty.setPadding(0, px[EMPTY], 0, px[EMPTY]);
            content.addView(empty, -1, -2);
            return -1;
        }
        int start = resultPlan(state, rows, indices, matches.size(), expanded, previous, h.reduced,
            bar.getWidth(), input.getPaddingStart(), textWidth);
        LinearLayout title = h.column();
        title.setPadding(px[INSET], px[TITLE_TOP], px[INSET], px[ELEVATION]);
        String button = expanded ? "See less" : "See more";
        TextView more = heading(title, "Apps", rows[0] != 0 ? button : null, true);
        if (more!=null) more.setOnClickListener(v -> {
            expanded = rows[2] != 0;
            results(true, 0);
        });
        append(title, rows[3]);
        for (int i = 0, at = 4; i < rows[1]; i++) {
            View cell=appCell(RESULT,matches.get(i),i==rows[SOURCE],i<rows[DIVIDERS]);
            append(cell, rows[at++]);
        }
        return start;
    }

    // Identical artwork for every result. Build once, only if a pin is shown.
    private Path outline;
    private Paint stroke;
    private View locator(Item app) {
        if (outline==null) {
            stroke=new Paint(Paint.ANTI_ALIAS_FLAG);
            stroke.setColor(SECONDARY);
            stroke.setStyle(Paint.Style.STROKE);
            stroke.setStrokeWidth(1.15f);
            outline=new Path();
            outline.moveTo(0, 7);
            outline.cubicTo(-2, 5.5f, -6, 3, -6, -1);
            outline.arcTo(-6, -7, 6, 5, 180, 180, false);
            outline.cubicTo(6, 3, 2, 5.5f, 0, 7);
        }
        View pin = new View(h) {
            @Override protected void onDraw(Canvas c) {
                c.translate(detail[0], detail[0]);
                c.scale(h.density, h.density);
                c.drawPath(outline, stroke);
                c.drawCircle(0, -1, 2, stroke);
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

    private void append(View v, int delay) {
        content.addView(v, -1, -2);
        if (delay < 0)
            return;
        ValueAnimator arrival = ValueAnimator.ofFloat(0, 1);
        v.setAlpha(0);
        v.setTranslationY(-50);
        arrival.setStartDelay(delay);
        arrival.setDuration(px[ARRIVAL_MS]);
        arrival.setInterpolator(LINEAR);
        arrival.addUpdateListener(a -> {
            arrivalFrame(frame, a.getAnimatedFraction());
            v.setAlpha(frame[0]);
            v.setTranslationY(frame[1]);
        });
        arrival.start();
    }
}
