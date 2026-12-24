// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.text.Editable;
import android.text.TextWatcher;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.*;
import java.util.concurrent.Future;

// No network, SVG renderer or atlas in the launcher. The catalog scan uses
// native role matches. Only the interactive picker enumerates the directory.
final class WhiteSur extends BaseAdapter {
    static Bitmap load(Context context, String name, int edge) {
        return load(context, name, edge, false);
    }
    static Bitmap load(Context context, String name, int edge, boolean live) {
        if (edge < 1 || name.isEmpty() || name.indexOf('/') >= 0) return null;
        String dir = live ? "whitesur-live/" : "whitesur/";
        try (InputStream file = context.getAssets().open(dir + name + ".webp")) {
            BitmapFactory.Options opt = new BitmapFactory.Options();
            // Remove the 5-unit outer desktop margin from the 64-unit artboard.
            opt.inDensity = 162;
            opt.inTargetDensity = edge;
            opt.inScaled = true;
            Bitmap src = BitmapFactory.decodeStream(file, null, opt);
            if (src == null) return null;
            int w = src.getWidth(), h = src.getHeight();
            Bitmap icon = Bitmap.createBitmap(src, (w - edge) / 2, (h - edge) / 2, edge, edge);
            if (src != icon) src.recycle();
            icon.setDensity(Bitmap.DENSITY_NONE);
            return icon;
        } catch (IOException | IllegalArgumentException | OutOfMemoryError ignored) {
            return null;
        }
    }

    private final Home home;
    private final int size;
    private final ArrayList<String> matches = new ArrayList<>();
    private String[] names, searchKeys;
    private String query = "";
    private WhiteSur(Home h) {
        home = h;
        size = Math.min(152, h.dp(64));
    }

    static void choose(Home h, Home.Item app) {
        LinearLayout box = h.column();
        h.header(box, "WhiteSur", "Reset", () -> {
            h.prefs.edit().remove("ws." + app.key).apply();
            h.close();
            h.scan();
        });
        EditText text = h.field("Search icons");
        box.addView(text);
        WhiteSur catalog = new WhiteSur(h);
        GridView grid = new GridView(h);
        grid.setColumnWidth(h.dp(74));
        grid.setNumColumns(GridView.AUTO_FIT);
        grid.setAdapter(catalog);
        grid.setOnItemClickListener((parent, view, position, id) -> {
            h.prefs.edit().putString("ws." + app.key, "ws:" + catalog.getItem(position)).apply();
            h.close();
            h.scan();
        });
        TextView empty = h.title("Loading icons…", 16);
        empty.setGravity(Gravity.CENTER);
        grid.setEmptyView(empty);
        box.addView(empty, new LinearLayout.LayoutParams(-1, 0, 1));
        box.addView(grid, new LinearLayout.LayoutParams(-1, 0, 1));
        text.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int a, int b, int c) {}
            public void afterTextChanged(Editable s) {}
            public void onTextChanged(CharSequence s, int a, int b, int c) {
                catalog.query = s.toString().trim();
                catalog.filter();
                grid.setSelection(0);
            }
        });
        h.sheet(box, true, null);
        h.icons.execute(() -> {
            try {
                String[] files = h.getAssets().list("whitesur");
                if (files == null) throw new IOException();
                for (int i = 0; i < files.length; ++i)
                    files[i] = files[i].substring(0, files[i].length() - 5);
                Arrays.sort(files, String.CASE_INSENSITIVE_ORDER);
                String[] keys = new String[files.length];
                for (int i = 0; i < files.length; ++i)
                    keys[i] = searchKey(files[i]);
                h.ui.post(() -> {
                    if (!box.isAttachedToWindow()) return;
                    empty.setText("No matching icons");
                    catalog.names = files;
                    catalog.searchKeys = keys;
                    catalog.filter();
                });
            } catch (IOException e) {
                h.ui.post(() -> empty.setText("Couldn’t load icons"));
            }
        });
    }

    private static String searchKey(String name) {
        return name.toLowerCase(Locale.ROOT).replace('-', ' ').replace('_', ' ').replace('.', ' ');
    }

    private void filter() {
        if (names == null) return;
        matches.clear();
        String key = searchKey(query);
        for (int i = 0; i < names.length; ++i)
            if (key.isEmpty() || searchKeys[i].contains(key))
                matches.add(names[i]);
        notifyDataSetChanged();
    }

    public int getCount() { return matches.size(); }
    public String getItem(int pos) { return matches.get(pos); }
    public long getItemId(int pos) { return pos; }
    public View getView(int pos, View old, ViewGroup parent) {
        Cell cell = old instanceof Cell ? (Cell)old : new Cell();
        cell.bind(getItem(pos));
        return cell;
    }

    // GridView recycles views before an earlier decode can finish. A cell
    // owns at most one pending job and accepts only its current binding.
    private final class Cell extends ImageView {
        String name;
        Future<?> job;
        Cell() {
            super(home);
            setLayoutParams(new AbsListView.LayoutParams(-1, home.dp(76)));
            int p = home.dp(6);
            setPadding(p, p, p, p);
            setScaleType(ScaleType.FIT_CENTER);
        }
        void bind(String next) {
            if (next.equals(name)) return;
            if (job != null) job.cancel(false);
            name = next;
            setImageDrawable(null);
            setContentDescription(next.replace('-', ' ').replace('_', ' '));
            job = home.icons.submit(() -> {
                Bitmap icon = load(home, next, size);
                home.ui.post(() -> {
                    if (next.equals(name) && home.ptr != 0) setImageBitmap(icon);
                });
            });
        }
    }
}
