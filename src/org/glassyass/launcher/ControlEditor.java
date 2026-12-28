// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.*;
import android.content.ClipData;
import android.graphics.*;
import android.graphics.drawable.*;
import android.os.Build;
import android.view.*;
import android.view.accessibility.AccessibilityNodeInfo;
import android.view.animation.TranslateAnimation;
import android.widget.*;
import java.util.*;
import org.json.*;
import org.glassyass.launcher.ControlPanel.Presets;

final class ControlEditor {
    private static final String PREF = "arr_control";
    private static final String[] DEFAULT = {"flash", "alarm", "calculator", "camera", "record",
        "appearance", "battery", "voice", "settings"};
    private static final String[] LABELS = {"Flash", "Alarm", "Calculator", "Camera", "Screen Record",
        "Appearance", "Battery", "Voice Memo", "Settings"};
    private static final int LIMIT = 12, INITIAL = -1, SET = 0, REMOVE = 1, SWAP = 2;
    private static native int geometry(int[] out, int[] commands, int width, int height, boolean tablet,
        int header, int footer, int margin);
    private static native int change(int[] order, int count, int action, int index, int value);

    private static native int editStep(int[] order, int count, int action, int index, int value,
        int[] original);
    private static native boolean bindEdit(int[] order, int count, int action, int index, int value,
        int[] original, int[] bindings);
    private static final int PROBE=-2, RELEASE=-1, BACK=4, FORWARD=8, CAPTURE=16,
        SCROLL_UP=32, SCROLL_DOWN=64;
    private static native int swipePage(int page, float down, float up, int threshold);
    private static native int navigate(int page, int request, float down, float y, float density, boolean reduced);

    private static Home.Item find(Home h, String id) {
        if (id != null && id.startsWith("app:")) {
            for (Home.Item app : h.apps)
                if (id.length() == app.key.length() + 4 && id.startsWith(app.key, 4)
                        && eligible(h, app))
                    return app;
        }
        return null;
    }
    private static boolean eligible(Home h, Home.Item app) {
        return app.component != null && !app.component.getPackageName().equals(h.getPackageName())
            && h.visible(app);
    }
    static String label(Home h, String id) {
        for (int i = 0; i < DEFAULT.length; i++)
            if (DEFAULT[i].equals(id)) return LABELS[i];
        Home.Item app = find(h, id);
        return app == null ? "Unavailable app" : app.name;
    }
    static Bitmap icon(Home h, String id) {
        Home.Item app = find(h, id);
        return app == null ? null : app.image;
    }
    static String[] items(Home h) {
        try {
            String json = h.prefs.getString(PREF, null);
            if (json == null) return DEFAULT.clone();
            JSONArray saved = new JSONArray(json);
            ArrayList<String> result = new ArrayList<>(LIMIT);
            List<String> builtins = Arrays.asList(DEFAULT);
            for (int i = 0; i < saved.length() && result.size() < LIMIT; i++) {
                String id = saved.optString(i);
                if (!result.contains(id) && (builtins.contains(id) || find(h, id) != null))
                    result.add(id);
            }
            return result.toArray(new String[0]);
        } catch (JSONException | ClassCastException e) {
            return DEFAULT.clone();
        }
    }
    static void show(Home h) {
        show(h, () -> ControlSettings.show(h));
    }
    static void show(Home h,Runnable back) {
        h.close();
        h.controlBackground.prepare(h);
        new ControlEditor(h,back).open();
    }

    final Home h;
    final ArrayList<String> catalog = new ArrayList<>();
    final ArrayList<String> names = new ArrayList<>();
    final int[] order = new int[LIMIT];
    int count;
    private final int[] original;
    // control_bindings contains count, dirty, update count, move targets and (slot, kind) pairs.
    private static final int EARLIER=3, LATER=EARLIER+LIMIT, UPDATES=LATER+LIMIT, ADD=1, TILE=2;
    private final int[] bindings = new int[UPDATES + 2*LIMIT];
    private boolean dirty;
    private final Dialog window;
    private Dialog child;
    // The original grid followed by control_board's metrics and twelve (x,y) pairs.
    private static final int PAD = 8, REMOVE_SIZE = 9, HEIGHT = 10, POSITIONS = 11;
    private final int[] grid = new int[POSITIONS + 2 * LIMIT];
    private final FrameLayout[] slots = new FrameLayout[LIMIT];
    private final LinearLayout indicators;
    private final ScrollView scroll;
    private final Pages pages;
    private final Board board;

    private final Runnable back;
    private ControlEditor(Home home,Runnable back) {
        this.back = back;
        h = home;
        Collections.addAll(catalog, DEFAULT);
        Collections.addAll(names, LABELS);
        for (Home.Item app : h.apps) {
            if (!eligible(h, app)) continue;
            catalog.add("app:" + app.key);
            names.add(app.name);
        }
        for (String id : items(h)) order[count++] = catalog.indexOf(id);
        original = Arrays.copyOf(order, count);
        window = new Dialog(h.owner(), android.R.style.Theme_Material_NoActionBar) {
            @Override public void onBackPressed() { leave(); }
        };
        indicators = h.column();
        scroll = new SpringScroll(h);
        pages = new Pages();
        board = new Board();
    }
    private void open() {
        h.popup = window;
        Window w = window.getWindow();
        w.setWindowAnimations(0);
        w.setBackgroundDrawable(new ColorDrawable(0xff142034));
        w.setStatusBarColor(Color.TRANSPARENT);
        w.setNavigationBarColor(Color.TRANSPARENT);
        FrameLayout root = new FrameLayout(h) {
            @Override protected void dispatchDraw(Canvas c) {
                ControlBackground.paint(h,c,getWidth(),getHeight());
                super.dispatchDraw(c);
            }
        };
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false);
            root.setOnApplyWindowInsetsListener((v, insets) -> {
                Insets safe = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                v.setPadding(safe.left, safe.top, safe.right, safe.bottom);
                return insets;
            });
        }
        scroll.setVerticalScrollBarEnabled(false);
        scroll.addView(board, -1, -2);
        pages.addView(scroll, -1, -1);
        pages.addView(new ControlEditorPreview(h, 1, null), -1, -1);
        pages.addView(new ControlEditorPreview(h, 2, null), -1, -1);
        h.controlBackground.attach(root);
        root.addView(pages, -1, -1);
        String[] symbols = {"favorites", "music", "network"};
        for (int i = 0; i < symbols.length; i++) {
            int target = i;
            ImageView dot = glyph(h, symbols[i]);
            int pad = h.dp(9);
            dot.setPadding(pad, h.dp(15), pad, h.dp(15));
            dot.setContentDescription(ControlEditorPreview.DESCRIPTIONS[i]);
            dot.setOnClickListener(v -> page(target));
            indicators.addView(dot, h.dp(31), h.dp(44));
        }
        root.addView(indicators, new FrameLayout.LayoutParams(-2, -2, Gravity.RIGHT | Gravity.CENTER_VERTICAL));
        page(0);
        TextView title = text("Controls", 14);
        title.setTypeface(h.art.bold);
        root.addView(title, new FrameLayout.LayoutParams(-2, h.dp(58), Gravity.TOP | Gravity.CENTER_HORIZONTAL));
        headerButton(root, "‹", "Back", false, this::leave);
        headerButton(root, "✓", "Save Edits", true, this::save);
        SpringMotion.sheet(root);
        window.setContentView(root);
        window.setOnDismissListener(d -> {
            if (child != null) child.dismiss();
            if (h.popup == window) h.popup = null;
        });
        window.show();
        w.setLayout(-1, -1);
        if (Build.VERSION.SDK_INT >= 33)
            window.getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::leave);
        edit(INITIAL, 0, 0);
    }
    private TextView text(String value, int size) {
        TextView v = h.title(value, size);
        v.setGravity(Gravity.CENTER);
        v.setTextColor(Color.WHITE);
        return v;
    }
    private void headerButton(FrameLayout root, String symbol, String description, boolean save, Runnable run) {
        int index = save ? 1 : 0;
        TextView button = text(symbol, Presets.values[Presets.HEADER_SIZE+index]);
        button.setIncludeFontPadding(false);
        button.setBackground(h.rounded(Presets.values[Presets.HEADER_COLOR+index], 32));
        button.setContentDescription(description);
        button.setOnClickListener(v -> run.run());
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(h.dp(40), h.dp(40),
            Gravity.TOP | (save ? Gravity.END : Gravity.START));
        lp.topMargin = h.dp(9);
        lp.leftMargin = lp.rightMargin = h.dp(16);
        root.addView(button, lp);
    }
    static ImageView glyph(Home h, String id) {
        ImageView image = new ImageView(h);
        image.setScaleType(ImageView.ScaleType.FIT_XY);
        setIcon(h, image, id);
        return image;
    }
    static void setIcon(Home h, ImageView image, String id) {
        if (id.startsWith("app:")) {
            Bitmap bitmap = icon(h, id);
            if (bitmap != null && !bitmap.isRecycled()) image.setImageBitmap(bitmap);
            else image.setImageResource(R.drawable.launcher);
        } else {
            ControlGlyphs glyph = new ControlGlyphs(h,id);
            glyph.setLevel(78);
            image.setImageDrawable(glyph);
        }
    }

    private String[] selection() {
        String[] ids = new String[count];
        for (int i = 0; i < count; i++) ids[i] = catalog.get(order[i]);
        return ids;
    }
    private void done() {
        window.dismiss();
        if (h.popup == window) h.popup = null;
        if (!h.isFinishing() && !h.isDestroyed()) back.run();
    }
    private void save() {
        h.prefs.edit().putString(PREF, new JSONArray(Arrays.asList(selection())).toString()).apply();
        done();
    }
    private void leave() {
        if (!dirty) {
            done();
            return;
        }
        child = new AlertDialog.Builder(h.owner(), android.R.style.Theme_Material_Dialog_Alert)
            .setTitle("Unsaved Edits")
            .setMessage("You have unsaved edits. Do you want to save before leaving?")
            .setPositiveButton("Save Edits", (d, i) -> save())
            .setNegativeButton("Discard Edits", (d, i) -> done())
            .setNeutralButton("Continue Editing", null).show();
    }
    private void pick(int index) {
        if (index == LIMIT) {
            Toast.makeText(h, "You can add only 12 shortcuts", Toast.LENGTH_SHORT).show();
            return;
        }
        child = new ControlEditorPicker(this, index);
        child.show();
    }
    void edit(int action, int index, int value) {
        if (action == SET && value >= catalog.size()) return;
        if (!bindEdit(order, count, action, index, value, original, bindings)) return;
        count = bindings[0];
        dirty = bindings[1] != 0;
        refresh();
    }
    void select(int index, int value) { edit(SET, index, value); }
    private void refresh() {
        for (int j = 0, at = UPDATES; j < bindings[2]; j++) {
            int i = bindings[at++], kind = bindings[at++];
            FrameLayout slot = slots[i];
            slot.removeAllViews();
            slot.setOnClickListener(null);
            slot.setClickable(false);
            if (kind == TILE) {
                bind(slot, i);
                board.sizeTile(slot);
                continue;
            }
            slot.setBackground(h.rounded(0x33efefef, 100));
            if (kind == ADD) {
                slot.setContentDescription("Add Control");
                slot.setOnClickListener(v -> pick(count));
            } else slot.setContentDescription(null);
        }
        board.requestLayout();
    }
    private void bind(FrameLayout slot, int index) {
        String id = catalog.get(order[index]), name = label(h, id);
        slot.setContentDescription(null);
        GradientDrawable edge = h.rounded(0x18ffffff, 100);
        edge.setStroke(h.dp(2), 0xff999999);
        slot.setBackground(edge);
        ImageView tile = glyph(h, id);
        tile.setBackground(h.rounded(0x22ffffff, 100));
        tile.setContentDescription(name + ", replace control");
        tile.setOnClickListener(v -> pick(index));
        tile.setOnLongClickListener(v -> v.startDragAndDrop(ClipData.newPlainText("", ""),
            new View.DragShadowBuilder(v), slot, 0));
        tile.setAccessibilityDelegate(new View.AccessibilityDelegate() {
            @Override public void onInitializeAccessibilityNodeInfo(View host, AccessibilityNodeInfo info) {
                super.onInitializeAccessibilityNodeInfo(host, info);
                if (bindings[EARLIER + index] >= 0) info.addAction(new AccessibilityNodeInfo.AccessibilityAction(
                    AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD, "Move earlier"));
                if (bindings[LATER + index] >= 0) info.addAction(new AccessibilityNodeInfo.AccessibilityAction(
                    AccessibilityNodeInfo.ACTION_SCROLL_FORWARD, "Move later"));
            }
            @Override public boolean performAccessibilityAction(View host, int action, android.os.Bundle args) {
                int target = action == AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD ? bindings[EARLIER + index]
                    : action == AccessibilityNodeInfo.ACTION_SCROLL_FORWARD ? bindings[LATER + index] : -1;
                if (target < 0) return super.performAccessibilityAction(host, action, args);
                edit(SWAP, index, target);
                slots[target].announceForAccessibility(name + " moved");
                return true;
            }
        });
        slot.addView(tile, -1, -1);
        TextView remove = text("−", 17);
        remove.setBackground(h.rounded(0xff999999, 50));
        remove.setIncludeFontPadding(false);
        remove.setContentDescription("Remove " + name);
        remove.setOnClickListener(v -> edit(REMOVE, index, 0));
        slot.addView(remove, 1, 1);
    }
    private final class Slot extends FrameLayout {
        final int index;
        private SpringMotion hover;
        Slot(int index) {
            super(ControlEditor.this.h);
            this.index = index;
            setOnDragListener((v, e) -> drag(this, e));
        }
        void highlight(boolean entered) {
            if (entered && !Mini.motion(h)) entered = false;
            if (entered && hover == null) {
                hover = new SpringMotion(this, SpringMotion.BOUNCY, t -> {
                    setScaleX(1 + .1f * t);
                    setScaleY(getScaleX());
                });
            }
            if (hover != null) hover.to(entered ? 1 : 0);
        }
    }
    private boolean drag(Slot target, DragEvent e) {
        Object source = e.getLocalState();
        if (!(source instanceof Slot)) return false;
        int from = ((Slot)source).index, index = target.index;
        if (from >= count || index >= count || slots[from] != source) return false;
        int action = e.getAction();
        if (action == DragEvent.ACTION_DROP) {
            if (from != index) edit(SWAP, from, index);
        }
        if (action != DragEvent.ACTION_DRAG_LOCATION)
            target.highlight(action == DragEvent.ACTION_DRAG_ENTERED);
        return true;
    }

    private final class Board extends FrameLayout {
        private int lastWidth = -1, lastHeight, lastHeader, lastFooter, lastMargin;
        private boolean lastTablet;
        final ControlEditorPreview preview = new ControlEditorPreview(h, 0, null);
        final TextView add = text("＋  Add Control", 15);
        Board() {
            super(ControlEditor.this.h);
            setLayoutDirection(LAYOUT_DIRECTION_LTR);
            addView(preview, -1, -1);
            for (int i = 0; i < LIMIT; i++) {
                slots[i] = new Slot(i);
                addView(slots[i], 1, 1);
            }
            add.setTypeface(h.art.bold);
            add.setOnClickListener(v -> pick(count));
            addView(add, -1, h.dp(44));
        }
        // Slot dimensions change only on resize or when a new tile is bound.
        void sizeTile(FrameLayout slot) {
            int pad = grid[PAD];
            slot.getChildAt(0).setPadding(pad, pad, pad, pad);
            LayoutParams minus = (LayoutParams)slot.getChildAt(1).getLayoutParams();
            minus.width = minus.height = grid[REMOVE_SIZE];
        }
        @Override protected void onMeasure(int w, int height) {
            int width = MeasureSpec.getSize(w), available = pages.getHeight();
            if (available <= 0) available = Math.max(h.surface.getHeight(), MeasureSpec.getSize(height));
            int header = h.dp(60), footer = h.dp(44), margin = h.dp(16);
            boolean tablet = getResources().getConfiguration().smallestScreenWidthDp >= 600;
            if (width != lastWidth || available != lastHeight || tablet != lastTablet ||
                    header != lastHeader || footer != lastFooter || margin != lastMargin) {
                preview.prepare(geometry(grid, preview.commands, width, available, tablet, header, footer, margin));
                preview.invalidate();
                lastWidth = width;
                lastHeight = available;
                lastTablet = tablet;
                lastHeader = header;
                lastFooter = footer;
                lastMargin = margin;
                int at = POSITIONS;
                for (FrameLayout slot : slots) {
                    LayoutParams lp = (LayoutParams)slot.getLayoutParams();
                    lp.width = lp.height = grid[2];
                    lp.leftMargin = grid[at++];
                    lp.topMargin = grid[at++];
                    if (slot.getChildCount() != 0) sizeTile(slot);
                }
                ((LayoutParams)add.getLayoutParams()).topMargin = grid[6];
            }
            super.onMeasure(w, MeasureSpec.makeMeasureSpec(grid[HEIGHT], MeasureSpec.EXACTLY));
        }
    }

    private void page(int index) {
        display(navigate(pages.getDisplayedChild(), index, 0, 0, h.density, h.reduced));
    }
    private void display(int plan) {
        if (plan < 0) return;
        int index = plan & 3;
        if (pages.getDisplayedChild() != index) {
            if ((plan & (BACK | FORWARD)) != 0 && Mini.motion(h)) {
                int delta = (plan & FORWARD) != 0 ? pages.getHeight() : -pages.getHeight();
                TranslateAnimation in = new TranslateAnimation(0, 0, delta, 0);
                TranslateAnimation out = new TranslateAnimation(0, 0, 0, -delta);
                in.setDuration(250);
                out.setDuration(250);
                in.setInterpolator(SpringMotion.TIMING);
                out.setInterpolator(SpringMotion.TIMING);
                pages.setInAnimation(in);
                pages.setOutAnimation(out);
            } else {
                // ViewFlipper retains both animations across page changes.
                pages.setInAnimation(null);
                pages.setOutAnimation(null);
                for (int i = 0; i < pages.getChildCount(); i++)
                    pages.getChildAt(i).clearAnimation();
            }
            pages.setDisplayedChild(index);
        }
        ControlPanel.selectPage(indicators, null, index);
    }
    private final class Pages extends ViewFlipper {
        float y;
        Pages() { super(ControlEditor.this.h); }
        @Override protected void onSizeChanged(int w, int ht, int oldW, int oldH) {
            super.onSizeChanged(w, ht, oldW, oldH);
            if (ht != oldH) board.post(board::requestLayout);
        }
        @Override public boolean onInterceptTouchEvent(MotionEvent e) {
            if (e.getActionMasked() == MotionEvent.ACTION_DOWN) y = e.getY();
            if (e.getActionMasked() != MotionEvent.ACTION_MOVE) return false;
            switch (navigate(getDisplayedChild(), PROBE, y, e.getY(), h.density, h.reduced)) {
            case CAPTURE: return true;
            case SCROLL_UP: return !scroll.canScrollVertically(-1);
            case SCROLL_DOWN: return !scroll.canScrollVertically(1);
            default: return false;
            }
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            if (e.getActionMasked() == MotionEvent.ACTION_UP) {
                display(navigate(getDisplayedChild(), RELEASE, y, e.getY(), h.density, h.reduced));
            }
            return true;
        }
    }
}
