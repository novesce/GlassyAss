// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Dialog;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.text.*;
import android.view.*;
import android.view.inputmethod.*;
import android.widget.*;
import java.util.*;

// Search never changes the indices held by the editor, even during replacement.
final class ControlEditorPicker extends Dialog {
    private final Home h;
    private final ControlEditor editor;
    private final ArrayList<Integer> available = new ArrayList<>(), matches = new ArrayList<>();
    private final String[] folded;
    private final GridView grid;
    private final EditText query;
    private final TextView clear;
    private final Choices choices = new Choices();
    private float start;

    ControlEditorPicker(ControlEditor owner, int position) {
        super(owner.h, android.R.style.Theme_Material_NoActionBar);
        editor = owner;
        h = owner.h;
        Window w = getWindow();
        w.setGravity(Gravity.BOTTOM);
        w.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        w.setDimAmount(.32f);
        w.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        boolean[] used = new boolean[owner.catalog.size()];
        for (int i = 0; i < owner.count; i++) used[owner.order[i]] = true;
        folded = new String[used.length];
        for (int i = 0; i < used.length; i++) {
            if (used[i]) continue;
            available.add(i);
            folded[i] = editor.names.get(i).trim().toLowerCase(Locale.ROOT);
        }
        LinearLayout box = h.column();
        box.setGravity(Gravity.CENTER_HORIZONTAL);
        float r = h.dp(36);
        android.graphics.drawable.GradientDrawable bg = h.rounded(0xf0222633, 36);
        bg.setCornerRadii(new float[]{r,r,r,r,0,0,0,0});
        box.setBackground(bg);
        FrameLayout handle = new FrameLayout(h);
        View bar = new View(h);
        bar.setBackground(h.rounded(0x80ffffff, 4));
        handle.addView(bar, new FrameLayout.LayoutParams(h.dp(36), h.dp(5), Gravity.CENTER));
        handle.setContentDescription("Close picker");
        handle.setOnClickListener(v -> dismiss());
        handle.setOnTouchListener((v,e) -> {
            if (e.getActionMasked() == MotionEvent.ACTION_DOWN) start = e.getRawY();
            float dy = Math.max(0, e.getRawY() - start);
            if (e.getActionMasked() == MotionEvent.ACTION_MOVE) box.setTranslationY(dy);
            else if (e.getActionMasked() == MotionEvent.ACTION_UP && dy > h.dp(60)) dismiss();
            else if (e.getActionMasked() == MotionEvent.ACTION_UP || e.getActionMasked() == MotionEvent.ACTION_CANCEL)
                box.setTranslationY(0);
            return false;
        });
        box.addView(handle, -1, h.dp(32));
        LinearLayout search = new LinearLayout(h);
        search.setGravity(Gravity.CENTER_VERTICAL);
        search.setBackground(h.rounded(0x33efefef, 24));
        ImageView magnifier = new ImageView(h);
        magnifier.setImageResource(android.R.drawable.ic_menu_search);
        magnifier.setColorFilter(0xbfffffff);
        int pad = h.dp(10);
        magnifier.setPadding(pad, pad, pad, pad);
        search.addView(magnifier, h.dp(42), h.dp(42));
        query = new EditText(h);
        query.setSingleLine();
        query.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        query.setImeOptions(EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_SEARCH);
        query.setBackground(null);
        query.setTypeface(h.art.font);
        query.setTextSize(14);
        query.setHint("Search");
        query.setTextColor(Color.WHITE);
        query.setHintTextColor(0xbfffffff);
        query.setOnEditorActionListener((v,a,e) -> { hideKeyboard(); return true; });
        search.addView(query, new LinearLayout.LayoutParams(0, -1, 1));
        clear = h.title("×", 20);
        clear.setGravity(Gravity.CENTER);
        clear.setContentDescription("Clear search");
        clear.setOnClickListener(v -> query.setText(""));
        search.addView(clear, h.dp(44), -1);
        LinearLayout.LayoutParams field = new LinearLayout.LayoutParams(-1, h.dp(44));
        field.setMargins(h.dp(20), 0, h.dp(20), h.dp(20));
        box.addView(search, field);
        FrameLayout results = new FrameLayout(h);
        grid = new GridView(h);
        grid.setNumColumns(4);
        grid.setHorizontalSpacing(h.dp(12));
        grid.setVerticalSpacing(h.dp(20));
        grid.setPadding(h.dp(32), 0, h.dp(32), h.dp(16));
        grid.setClipToPadding(false);
        grid.setAdapter(choices);
        grid.setOnItemClickListener((parent, v, i, id) -> {
            editor.select(position, matches.get(i));
            dismiss();
        });
        grid.setOnScrollListener(new AbsListView.OnScrollListener() {
            public void onScrollStateChanged(AbsListView v, int state) {
                if (state == SCROLL_STATE_TOUCH_SCROLL) hideKeyboard();
            }
            public void onScroll(AbsListView v, int start, int visible, int total) {}
        });
        results.addView(grid, -1, -1);
        TextView empty = h.title("No shortcuts found", 14);
        empty.setGravity(Gravity.CENTER);
        results.addView(empty, -1, h.dp(140));
        grid.setEmptyView(empty);
        box.addView(results, new LinearLayout.LayoutParams(-1, 0, 1));
        query.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int a, int b, int c) {}
            public void onTextChanged(CharSequence s, int a, int b, int c) {}
            public void afterTextChanged(Editable text) { filter(text.toString()); }
        });
        filter("");
        setContentView(box);
        boolean tablet = h.getResources().getConfiguration().smallestScreenWidthDp >= 600;
        w.setLayout(tablet ? (int)(h.surface.getWidth() * .6f) : -1,
            (int)(h.surface.getHeight() * (tablet ? .8f : .9f)));
    }
    private void hideKeyboard() {
        h.getSystemService(InputMethodManager.class).hideSoftInputFromWindow(query.getWindowToken(), 0);
    }
    private void filter(String text) {
        String needle = text.trim().toLowerCase(Locale.ROOT);
        clear.setVisibility(text.isEmpty() ? View.INVISIBLE : View.VISIBLE);
        matches.clear();
        for (int i : available) if (folded[i].contains(needle)) matches.add(i);
        choices.notifyDataSetChanged();
        grid.setSelection(0);
    }
    private final class Choices extends BaseAdapter {
        public int getCount() { return matches.size(); }
        public Integer getItem(int i) { return matches.get(i); }
        public long getItemId(int i) { return getItem(i); }
        public View getView(int position, View recycled, ViewGroup parent) {
            LinearLayout cell = (LinearLayout)recycled;
            if (cell == null) {
                cell = h.column();
                ImageView image = new ImageView(h) {
                    @Override protected void onMeasure(int w, int height) {
                        int d = MeasureSpec.getSize(w), pad = Math.round(d * .1875f);
                        setPadding(pad, pad, pad, pad);
                        super.onMeasure(w, MeasureSpec.makeMeasureSpec(d, MeasureSpec.EXACTLY));
                    }
                };
                image.setScaleType(ImageView.ScaleType.FIT_XY);
                image.setBackground(h.rounded(0x33efefef, 128));
                cell.addView(image, -1, -2);
                TextView name = h.title("", 12);
                name.setGravity(Gravity.CENTER);
                name.setTextColor(0xbfffffff);
                name.setSingleLine();
                name.setEllipsize(TextUtils.TruncateAt.END);
                name.setPadding(0, h.dp(4), 0, 0);
                cell.addView(name, -1, -2);
            }
            int index = getItem(position);
            ControlEditor.setIcon(h, (ImageView)cell.getChildAt(0), editor.catalog.get(index));
            ((TextView)cell.getChildAt(1)).setText(editor.names.get(index));
            return cell;
        }
    }
}
