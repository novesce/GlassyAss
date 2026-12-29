// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import static org.glassyass.launcher.Home.Item;

import android.content.*;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.graphics.drawable.GradientDrawable;
import android.icu.text.AlphabeticIndex;
import android.net.Uri;
import android.os.LocaleList;
import android.os.UserManager;
import android.text.*;
import android.view.*;
import android.view.inputmethod.EditorInfo;
import android.widget.*;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.text.Collator;
import java.util.*;
import java.util.function.Consumer;
import org.json.*;

final class Catalog {
    private final Home h;
    Catalog(Home home) {
        h = home;
        resetLabels();
    }
    private LinearLayout page(String title, String button, Runnable action) {
        LinearLayout box = h.column(), rows = h.column();
        h.header(box, title, button, action);
        ScrollView scroll = new SpringScroll(h);
        scroll.addView(rows);
        box.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        EditorPalette palette = new EditorPalette(h);
        palette.sheet(box,true,null);
        palette.watch(rows);
        return rows;
    }
    // Confirmations have two text levels and may contain nested action rows.
    // Resolve all of them against the same material, including custom menus.
    private void actions(ViewGroup row, boolean dark) {
        for(int i=0;i<row.getChildCount();i++) {
            View v=row.getChildAt(i);
            if(v instanceof ViewGroup) actions((ViewGroup)v,dark);
            else if(v instanceof TextView && v.isClickable()) {
                TextView action=(TextView)v;
                action.setTextColor(dark ? Home.INK : 0xff13151c);
                if(!dark) action.setBackground(new android.graphics.drawable.RippleDrawable(
                    android.content.res.ColorStateList.valueOf(0x22000000),
                    h.rounded(0xadffffff,15),null));
            }
        }
    }
    private void confirmation(LinearLayout box, TextView heading, TextView detail,
                              TextView destructive, int darkFill) {
        boolean dark=h.look.darkSurface(Look.MENU,SettingsHub.isDark(h));
        heading.setTextColor(dark ? Home.INK : 0xff14151b);
        detail.setTextColor(dark ? Home.INK : 0xff343641);
        actions(box,dark);
        if(destructive!=null) destructive.setTextColor(dark ? 0xffff837c : 0xffb01320);
        h.sheet(box,false,null);
        if (!dark) {
            android.view.Window window=h.popup.getWindow();
            window.setDimAmount(.14f);
            window.getDecorView().setSystemUiVisibility(h.getWindow().getDecorView().getSystemUiVisibility());
        }
        GradientDrawable plate=GlassPane.confirmation(h,box,dark?darkFill:0xe3fafafd);
        plate.setStroke(Math.max(1,h.dp(.5f)),dark?0x50ffffff:0x85ffffff);
        box.setBackground(plate);
    }
    void confirm(String title, String description, String yes, Runnable action) {
        LinearLayout box = h.column();
        TextView header = h.title(title, 18);
        header.setGravity(Gravity.CENTER);
        box.addView(header, -1, -2);
        TextView text = h.title(description, 14);
        text.setGravity(Gravity.CENTER);
        text.setPadding(h.dp(6), h.dp(8), h.dp(6), h.dp(18));
        box.addView(text, -1, -2);
        LinearLayout buttons = new LinearLayout(h);
        buttons.addView(h.button(h.tr("Cancel"), h::close), new LinearLayout.LayoutParams(0, -2, 1));
        buttons.addView(h.button(yes, () -> {
            h.close();
            action.run();
        }), new LinearLayout.LayoutParams(0, -2, 1));
        box.addView(buttons, -1, -2);
        confirmation(box,header,text,null,0xc8242429);
    }
    private void edit(String heading, String initial, Runnable reset, Consumer<String> save) {
        LinearLayout box = h.column();
        h.header(box, heading, reset == null ? null : "Reset", reset);
        EditText text = h.field(heading);
        text.setFilters(new InputFilter[] {new InputFilter.LengthFilter(30)});
        text.setText(initial);
        text.selectAll();
        text.setImeOptions(EditorInfo.IME_ACTION_DONE);
        box.addView(text);
        Runnable apply = () -> {
            String name = text.getText().toString().trim();
            if (name.isEmpty()) {
                text.setError("Enter a name");
                return;
            }
            save.accept(name);
        };
        text.setOnEditorActionListener((v, id, event) -> {
            apply.run();
            return true;
        });
        h.row(box, h.tr("Save"), apply);
        new EditorPalette(h).sheet(box,false,text);
    }
    void renameApp(Item item) {
        edit("Change app name", item.name, () -> rename(item, null), name -> rename(item, name));
    }
    private void rename(Item item, String name) {
        // SharedPreferences treats a null string as removing the override.
        h.prefs.edit().putString("name." + item.key, name).apply();
        inventory = null;
        h.nameChanged(item, name == null ? item.original : name);
    }
    private boolean removable(String pkg) {
        if (pkg.equals(h.getPackageName()))
            return false;
        UserManager users = h.getSystemService(UserManager.class);
        if (users == null || users.hasUserRestriction(UserManager.DISALLOW_UNINSTALL_APPS)
            || users.hasUserRestriction(UserManager.DISALLOW_APPS_CONTROL))
            return false;
        try {
            int flags = h.getPackageManager().getApplicationInfo(pkg, 0).flags;
            return (flags & (ApplicationInfo.FLAG_SYSTEM | ApplicationInfo.FLAG_UPDATED_SYSTEM_APP)) == 0;
        } catch (PackageManager.NameNotFoundException ex) {
            return false;
        }
    }
    void removeFromHome(Item item) {
        if (item.folder()) {
            removeFolder(item);
            return;
        }
        String pkg = item.component.getPackageName();
        LinearLayout box = h.column();
        TextView title = h.title("Remove “" + item.name + "”?", 18);
        title.setGravity(Gravity.CENTER);
        box.addView(title, -1, -2);
        TextView text = h.title("Removing from Home keeps the app in App Library.", 14);
        text.setGravity(Gravity.CENTER);
        text.setPadding(h.dp(6), h.dp(8), h.dp(6), h.dp(16));
        box.addView(text, -1, -2);
        TextView uninstall=null;
        if (removable(pkg)) {
            uninstall = h.button("Uninstall", () -> {
                h.close();
                if (h.homeSlot(item) < 0 || !removable(pkg))
                    return;
                // Only Android may confirm an uninstall. Leave the workspace
                // unchanged until PackageManager broadcasts a real removal.
                Runnable request =
                    () -> h.safe(new Intent(Intent.ACTION_DELETE, Uri.fromParts("package", pkg, null)));
                if (h.guard.requires(item))
                    h.guard.authenticate(request);
                else
                    request.run();
            });
            box.addView(uninstall, -1, -2);
            box.addView(new Space(h), -1, h.dp(6));
        }
        box.addView(h.button(h.tr("Remove from Home Screen"), () -> {
            h.close();
            if (h.homeSlot(item) < 0)
                return;
            h.hidden.add(item.key);
            h.arrange();
        }), -1, -2);
        box.addView(new Space(h), -1, h.dp(6));
        box.addView(h.button(h.tr("Cancel"), () -> {
            h.close();
            h.edit(true);
        }), -1, -2);
        confirmation(box,title,text,uninstall,0xd1212126);
    }
    void removeFolder(Item folder) {
        confirm("Remove " + folder.name + "?", "All apps in the folder will remain in App Library.", "Remove",
            () -> {
                if (!h.items.contains(folder))
                    return;
                for (Item app : folder.members) h.hidden.add(app.key);
                h.close();
                h.arrange();
            });
    }
    void editFolder(Item folder) {
        LinkedHashSet<Item> selected = new LinkedHashSet<>(folder.members);
        LinearLayout rows = page("Folder contents", "Save", () -> {
            int index = h.items.indexOf(folder);
            if (index < 0)
                return;
            if (selected.size() < 2) {
                Toast.makeText(h, "Keep two apps or choose Ungroup apps.", Toast.LENGTH_SHORT).show();
                return;
            }
            ArrayList<Item> removed = new ArrayList<>(folder.members);
            removed.removeAll(selected);
            // Only loose apps outside the dock are offered for addition.
            h.items.removeAll(selected);
            folder.members.clear();
            folder.members.addAll(selected);
            h.items.addAll(
                Math.max(h.items.indexOf(folder) + 1, Math.min(h.items.size(), h.pinnedCount)),
                removed);
            h.save();
            h.close();
            FolderPages.show(h, folder);
        });
        ArrayList<Item> candidates = new ArrayList<>(folder.members);
        for (int i = h.pinnedCount; i < h.items.size(); i++) {
            Item item = h.items.get(i);
            if (!item.folder())
                candidates.add(item);
        }
        rows.addView(h.title("Select apps from Home. Unchecked apps return to Home.", 14));
        for (Item item : candidates) {
            CheckBox b = new CheckBox(h);
            b.setText(item.name);
            b.setTypeface(h.art.font);
            b.setTextColor(Home.INK);
            b.setMinHeight(h.dp(48));
            b.setChecked(selected.contains(item));
            b.setOnCheckedChangeListener((v, on) -> {
                if (on)
                    selected.add(item);
                else
                    selected.remove(item);
            });
            rows.addView(b);
        }
    }
    private void protect(Runnable r) {
        if (h.prefs.getBoolean("secureHidden", false))
            h.guard.authenticate(r);
        else
            r.run();
    }
    void hide(Item item) {
        confirm("Hide " + item.name + "?",
            "Remove it from Home, App Library and search. Other launchers and Android settings can still "
                + "show it.",
            "Hide", () -> {
                h.concealed.add(item.key);
                h.hidden.add(item.key);
                h.prefs.edit()
                    .putStringSet("concealed", new HashSet<>(h.concealed))
                    .putString("history", history(item.key, false).toString())
                    .remove("opened." + item.key)
                    .remove("usage." + item.key)
                    .apply();
                h.close();
                h.arrange();
            });
    }
    void privatePanel() {
        protect(this::hiddenList);
    }
    private void hiddenList() {
        LinearLayout rows = page("Hidden apps", null, null);
        boolean secure = h.prefs.getBoolean("secureHidden", false);
        h.row(rows, secure ? "Turn off device unlock" : "Require device unlock",
            () -> h.guard.authenticate(() -> {
                h.prefs.edit().putBoolean("secureHidden", !secure).apply();
                hiddenList();
            }));
        TextView info =
            h.title("Restoring an app returns it to App Library. This setting only affects GlassyAss.", 14);
        info.setPadding(0, h.dp(14), 0, h.dp(12));
        rows.addView(info);
        int count = 0;
        for (Item item : h.apps)
            if (h.concealed.contains(item.key)) {
                count++;
                h.row(rows, item.name + "    ·    Unhide", () -> {
                    h.concealed.remove(item.key);
                    h.hidden.add(item.key);
                    h.prefs.edit().putStringSet("concealed", new HashSet<>(h.concealed)).apply();
                    h.arrange();
                    hiddenList();
                });
            }
        if (count == 0)
            rows.addView(h.title("No hidden apps", 16));
    }
    // Run on the scan worker before publishing the items. Keep the section on
    // every item so hiding the first app in a section never loses its heading.
    static void sort(Home h, ArrayList<Item> result) {
        if (result.isEmpty())
            return;
        LocaleList locales = h.getResources().getConfiguration().getLocales();
        Locale primary = locales.isEmpty() ? Locale.ENGLISH : locales.get(0);
        AlphabeticIndex<String> builder = new AlphabeticIndex<>(primary);
        for (int i = 1; i < locales.size(); i++)
            builder.addLabels(locales.get(i));
        AlphabeticIndex.ImmutableIndex<String> buckets = builder.addLabels(Locale.ENGLISH).buildImmutableIndex();
        String other = primary.getLanguage().equals("ja") ? "他" : "∙";
        for (Item item : result) {
            String name = item.name.trim();
            if (name.isEmpty() || !Character.isLetter(name.codePointAt(0))) {
                item.section = "#";
                continue;
            }
            String label = buckets.getBucket(buckets.getBucketIndex(name)).getLabel();
            item.section = label.trim().isEmpty() ? other : label;
        }
        // Keep non-letter titles last and resolve equal labels consistently.
        Collator collator = Collator.getInstance(primary);
        result.sort(Comparator.comparing((Item it) -> "#".equals(it.section))
                .thenComparing(it -> it.name, collator)
                .thenComparing(it -> it.component));
    }

    private String[] discovery = new String[0];
    // Retain category identity when labels change or Android changes locale.
    // A separate namespace keeps pre-upgrade string values readable.
    private static final int CUSTOM = 100, OTHER = -1, TOOLS = -2, MINI = -3;
    private final LinkedHashMap<Integer, String> labels = new LinkedHashMap<>();
    private void resetLabels() {
        labels.clear();
        labels.put(TOOLS, "Utilities");
        labels.put(OTHER, "Other");
        labels.put(MINI, "Mini Apps");
    }
    void languageChanged() {
        resetSystemNames();
        for (int id : labels.keySet()) if (id < CUSTOM)
            labels.put(id, h.prefs.getString(TITLE + id, labels.get(id)));
    }
    private void resetSystemNames() {
        labels.put(TOOLS, h.tr("Utilities"));
        labels.put(OTHER, h.tr("Other"));
        labels.put(MINI, h.tr("Mini Apps"));
        for (int i = 0; i <= 8; i++) {
            CharSequence title = ApplicationInfo.getCategoryTitle(h.language.localized, i);
            if (title != null) labels.put(i, title.toString());
        }
    }
    void scanned(List<Item> unsorted) {
        discovery = new String[unsorted.size()];
        for (int i = 0; i < discovery.length; i++) discovery[i] = unsorted.get(i).key;
        inventory = null;
        labels.clear();
        languageChanged();
        // Restore saved creation order. Old versions only persisted a set.
        TreeSet<String> legacy = new TreeSet<>(h.prefs.getStringSet("groups", Collections.emptySet()));
        TreeMap<Integer, String> saved = new TreeMap<>();
        Map<String, ?> values = h.prefs.getAll();
        for (Map.Entry<String, ?> e : values.entrySet())
            if (e.getKey().startsWith("groupName.") && e.getValue() instanceof String)
                try {
                    int id = Integer.parseInt(e.getKey().substring(10));
                    if (id >= CUSTOM)
                        saved.put(id, (String)e.getValue());
                } catch (NumberFormatException ignored) { }
        labels.putAll(saved);
        legacy.removeAll(saved.values());
        SharedPreferences.Editor editor = h.prefs.edit();
        for (String name : legacy)
            addCustom(editor, name);
        editor.remove("groups");
        for (Map.Entry<String, ?> e : values.entrySet()) {
            // Older rename actions stored a category ID, losing the entered name.
            if (e.getKey().startsWith("name.") && e.getValue() instanceof Integer)
                editor.remove(e.getKey());
            else if (e.getKey().startsWith("category.") && e.getValue() instanceof String) {
                String name = (String)e.getValue();
                int id = labels.containsValue(name) ? idFor(name) : addCustom(editor, name);
                editor.putInt(e.getKey(), id);
            }
        }
        editor.apply();
    }
    private int addCustom(SharedPreferences.Editor editor, String name) {
        int id = Math.max(CUSTOM, Collections.max(labels.keySet()) + 1);
        labels.put(id, name);
        editor.putString("groupName." + id, name);
        return id;
    }
    private int idFor(String name) {
        for (Map.Entry<Integer, String> entry : labels.entrySet())
            if (entry.getValue().equals(name))
                return entry.getKey();
        return OTHER;
    }
    // Match sections.h. Only immutable scan data is cached. Read visibility
    // and assignments afresh for every sheet, including after a hide or edit.
    private static final int INTERNAL = 1, CONCEALED = 8;
    private static final int APP = 8;
    private static final int AUTOMATIC = 1, SCOPE = 3, SELECTED = 7;
    private static native boolean identify(int[] rows, String[] columns, String launcher);
    private static native int[] sectionPlan(int[] data, int[] ids, String[] names, String target,
        int mode, boolean hidden, int suggestions, String omitted);
    private Inventory inventory;

    private final class Inventory {
        final int[] rows = new int[Math.multiplyExact(APP, h.apps.size())];
        final String[] keys = new String[h.apps.size()];
        // Only built-in shortcuts need an automatic category lookup outside
        // a section. Keep this small even for very large installed app sets.
        final android.util.ArrayMap<String, Integer> shortcuts = new android.util.ArrayMap<>();

        Inventory() {
            int n = keys.length;
            if (discovery.length != n) throw new IllegalStateException("Inconsistent scan");
            String[] columns = new String[3 * n];
            System.arraycopy(discovery, 0, columns, n, n);
            for (int i = 0, at = 0; i < n; i++, at += APP) {
                Item app = h.apps.get(i);
                columns[i] = app.key;
                columns[2 * n + i] = app.section == null ? "#" : app.section;
                rows[at + AUTOMATIC] = app.category;
                rows[at + 5] = (int)app.installed;
                rows[at + 6] = (int)(app.installed >>> 32);
            }
            if (!identify(rows, columns, h.getPackageName()))
                throw new IllegalStateException("Invalid catalog keys");
            for (int i = 0, at = 0; i < n; i++, at += APP) {
                int first = rows[at + SCOPE];
                boolean own = (rows[at] & INTERNAL) != 0;
                if (own) shortcuts.put(columns[i], i);
                keys[i] = first == i ? "category." + (own ? columns[i] : h.apps.get(i).component.getPackageName())
                    : keys[first];
            }
        }
    }

    private Inventory inventory() {
        if (inventory == null)
            inventory = new Inventory();
        return inventory;
    }

    String category(Item app) {
        int automatic = app.category;
        if (internal(app)) {
            Inventory scan = inventory();
            Integer i = scan.shortcuts.get(app.key);
            if (i != null)
                return labels.getOrDefault(h.prefs.getInt(scan.keys[i], scan.rows[i * APP + AUTOMATIC]),
                    "Other");
        }
        return labels.getOrDefault(h.prefs.getInt(groupKey(app), automatic), "Other");
    }

    private boolean internal(Item item) {
        return h.getPackageName().equals(item.component.getPackageName());
    }
    private String groupKey(Item app) {
        return "category." + (internal(app) ? app.key : app.component.getPackageName());
    }

    private static final int MANAGE = 0, SHELF = 1, ASSIGN = 2, LAYOUT = 3;
    private static final String ORDER = "library.order", OMIT = "library.omit", TITLE = "library.title.";
    private static final int NEW = -4, PICKS = -6;
    private static final int CARD_WORDS = 3, UP = 1, DOWN = 2;

    // Preference keys are literal decimal strings. A corrupt key containing
    // a separator must never suppress either of its neighboring cards.
    private String omissions() {
        Set<String> keys = h.prefs.getStringSet(OMIT, Collections.emptySet());
        if (keys.isEmpty()) return null;
        StringBuilder omitted = new StringBuilder();
        for (String key : keys)
            if (key != null && key.indexOf(',') < 0) omitted.append(key).append(',');
        return omitted.toString();
    }

    // Only the editor historically parsed IDs with Integer.parseInt.
    // Preserve Android's Unicode decimal digits for imported preferences.
    private static String editorDigits(String text) {
        StringBuilder normalized = null;
        for (int i = 0; i < text.length(); ++i) {
            char c = text.charAt(i);
            if (c < 128) continue;
            int digit = Character.digit(c, 10);
            if (digit < 0) continue;
            if (normalized == null) normalized = new StringBuilder(text);
            normalized.setCharAt(i, (char)('0' + digit));
        }
        return normalized == null ? text : normalized.toString();
    }

    final class Sections {
        private static final int HIDDEN = -2, SUGGEST = -3;
        private final String[] names = labels.values().toArray(new String[0]);
        private final int[] data;
        private final int[] ids = new int[names.length];
        // catalog.h: header followed by (group, first item, length) in display order.
        private static final int GROUPS = 0, HEADINGS = 1, HEADINGS_END = 2, OFFERS = 3, OFFER_COUNT = 4;
        private static final int HEADER = 5, STRIDE = 3, OFFSET = 1, LENGTH = 2;

        Sections(int mode, String target, int suggestions) {
            Inventory scan = inventory();
            int j = 0;
            for (int id : labels.keySet()) ids[j++] = id;
            // UI thread only. Refresh both mutable columns on every visit.
            int[] rows = scan.rows;
            for (int i = 0, at = 0; i < scan.keys.length; i++, at += APP) {
                if (h.visible(h.apps.get(i))) {
                    rows[at] &= ~CONCEALED;
                    rows[at + SELECTED] = h.prefs.getInt(scan.keys[i], rows[at + AUTOMATIC]);
                } else rows[at] |= CONCEALED;
            }
            if (mode == SHELF || mode == LAYOUT) {
                target = h.prefs.getString(ORDER, "");
                if (target.isEmpty()) target = null;
                else if (mode == LAYOUT) target = editorDigits(target);
            }
            data = sectionPlan(rows, ids, names, target, mode, !h.concealed.isEmpty(), suggestions,
                mode == SHELF ? omissions() : null);
            if (data == null)
                throw new IllegalStateException("Invalid catalog sections");
        }

        // Section sentinels are indices, not category IDs. Keep separate
        // keys for Suggestions, Recently Added and the protected card.
        int id(int i) {
            int ref = data[row(i)];
            return ref < 0 ? ref - 3 : ids[ref];
        }
        int size() { return data[GROUPS]; }
        private int row(int i) { return HEADER + STRIDE * i; }
        String name(int i) {
            int group = data[row(i)];
            return group < 0 ? cardName(id(i)) : names[group];
        }
        int count(int i) { return data[row(i) + LENGTH]; }
        List<Item> items(int i, List<Item> suggestions) {
            int at = row(i), length = data[at + LENGTH];
            if (data[at] == SUGGEST)
                return suggestions.subList(0, length);
            if (data[at] == HIDDEN)
                return Collections.emptyList();
            int offset = data[at + OFFSET];
            ArrayList<Item> result = new ArrayList<>(length);
            for (int k = 0; k < length; k++)
                result.add(h.apps.get(data[offset + k]));
            return result;
        }
        int[] positions() {
            return Arrays.copyOfRange(data, data[HEADINGS], data[HEADINGS_END]);
        }
        int offered() { return data[OFFER_COUNT]; }
        int offer(int i) { return data[data[OFFERS] + i]; }
    }

    Sections shelf(int suggestions) {
        return new Sections(SHELF, null, suggestions);
    }

    ArrayList<String> groups() {
        Sections sections = new Sections(MANAGE, null, 0);
        ArrayList<String> result = new ArrayList<>(sections.size());
        for (int i = 0; i < sections.size(); i++)
            result.add(sections.name(i));
        return result;
    }
    private void renameCard(SharedPreferences.Editor editor, int id, String name) {
        editor.putString((id >= CUSTOM ? "groupName." : TITLE) + id, name);
        if (labels.containsKey(id)) labels.put(id, name);
    }

    private void changeGroup(String old, String name) {
        if (name != null && !name.equals(old)) {
            // Every managed group already has a label, including empty custom ones.
            if (labels.values().stream().anyMatch(name::equalsIgnoreCase)
                || "All".equalsIgnoreCase(name) || "Hidden".equalsIgnoreCase(name)
                || "Recently Added".equalsIgnoreCase(name) || "Suggestions".equalsIgnoreCase(name)) {
                Toast.makeText(h, "Choose a different category name", Toast.LENGTH_SHORT).show();
                return;
            }
        }
        SharedPreferences.Editor editor = h.prefs.edit();
        if (old == null)
            addCustom(editor, name);
        else {
            int id = idFor(old);
            if (name == null) {
                if (id < CUSTOM) return;
                labels.remove(id);
                editor.remove("groupName." + id);
                ArrayList<String> order = new ArrayList<>(Arrays.asList(h.prefs.getString(ORDER, "").split(",")));
                HashSet<String> omit = new HashSet<>(h.prefs.getStringSet(OMIT, Collections.emptySet()));
                order.remove(Integer.toString(id));
                omit.remove(Integer.toString(id));
                editor.putString(ORDER, TextUtils.join(",", order)).putStringSet(OMIT, omit);
                for (Map.Entry<String, ?> e : h.prefs.getAll().entrySet())
                    if (e.getKey().startsWith("category.") && Integer.valueOf(id).equals(e.getValue()))
                        editor.remove(e.getKey());
            } else renameCard(editor, id, name);
        }
        editor.apply();
        manage();
    }
    private void layoutOptions() {
        LinearLayout rows = page("Library layout", "Reset", () -> {
            SharedPreferences.Editor editor = h.prefs.edit().remove(ORDER).remove(OMIT)
                .remove("library.columns").remove("library.scale");
            for (String key : h.prefs.getAll().keySet()) if (key.startsWith(TITLE)) editor.remove(key);
            editor.apply();
            resetSystemNames();
            layoutOptions();
        });
        int cols = h.prefs.getInt("library.columns", 0);
        rows.addView(h.title(h.tr("Category columns"), 17));
        LinearLayout choices = new LinearLayout(h);
        rows.addView(choices);
        for (int n = 0; n <= 4; n++) {
            int value = n;
            TextView option = h.button(n == 0 ? h.tr("Auto") : Integer.toString(n), () -> {
                h.prefs.edit().putInt("library.columns", value).apply();
                layoutOptions();
            });
            option.setPadding(0, 0, 0, 0);
            option.setMinWidth(0);
            option.setSelected(value == cols);
            option.setContentDescription(n == 0 ? "Automatic columns" : n + " columns");
            if (option.isSelected()) option.setBackground(h.rounded(0xff226bcc, 15));
            choices.addView(option, new LinearLayout.LayoutParams(0, h.dp(46), 1));
        }
        int scale = h.prefs.getInt("library.scale", 100);
        TextView value = h.title(h.tr("Icon size") + "   " + scale + "%", 17);
        value.setPadding(0,h.dp(12),0,0);
        rows.addView(value);
        SeekBar slider = new SeekBar(h);
        slider.setContentDescription("Library icon size");
        slider.setMax(50);
        slider.setProgress(scale - 70);
        slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar v, int pos, boolean user) {
                value.setText(h.tr("Icon size") + "   " + (70 + pos) + "%");
                if (user) h.prefs.edit().putInt("library.scale", 70 + pos).apply();
            }
            public void onStartTrackingTouch(SeekBar v) {}
            public void onStopTrackingTouch(SeekBar v) {}
        });
        rows.addView(slider, -1, h.dp(48));
        rows.addView(h.title(h.tr("Tap a name to rename it. Hiding a card keeps its apps in search."), 14));
        LinearLayout cards = h.column();
        rows.addView(cards);
        cardRows(cards, new Sections(LAYOUT, null, 1).data);
        h.row(rows, h.tr("View App Library"), () -> { h.close(); h.library(false, null); });
    }

    private String cardName(int id) {
        if (labels.containsKey(id)) return labels.get(id);
        return h.prefs.getString(TITLE + id, h.tr(id == PICKS ? "Suggestions" : id == NEW ? "Recently Added" : "Hidden"));
    }

    private void cardRows(LinearLayout cards, int[] order) {
        cards.removeAllViews();
        Set<String> hidden = h.prefs.getStringSet(OMIT, Collections.emptySet());
        int rowHeight = h.dp(56), inset = h.dp(8), edge = h.dp(46);
        for (int at = 0; at < order.length; at += CARD_WORDS) {
            int slot = at, id = order[slot];
            String key = Integer.toString(id), name = cardName(id);
            LinearLayout row = new LinearLayout(h);
            row.setGravity(Gravity.CENTER_VERTICAL);
            cards.addView(row, -1, rowHeight);
            Switch show = new Switch(h);
            show.setContentDescription("Show " + name);
            show.setChecked(!hidden.contains(key));
            show.setOnCheckedChangeListener((v, on) -> {
                Set<String> next = new HashSet<>(h.prefs.getStringSet(OMIT, Collections.emptySet()));
                if (on) next.remove(key); else next.add(key);
                h.prefs.edit().putStringSet(OMIT, next).apply();
            });
            row.addView(show);
            TextView label = h.title(name, 15);
            label.setSingleLine();
            label.setEllipsize(TextUtils.TruncateAt.END);
            label.setPaddingRelative(inset, 0, 0, 0);
            label.setGravity(Gravity.CENTER_VERTICAL);
            label.setOnClickListener(v -> edit(h.tr("Rename category"), name, null, text -> {
                for (int i = 0; i < order.length; i += CARD_WORDS) {
                    if (i == slot || !cardName(order[i]).equalsIgnoreCase(text)) continue;
                    Toast.makeText(h, "Choose a different category name", Toast.LENGTH_SHORT).show();
                    return;
                }
                SharedPreferences.Editor editor = h.prefs.edit();
                renameCard(editor, id, text);
                editor.apply();
                layoutOptions();
            }));
            row.addView(label, new LinearLayout.LayoutParams(0, -1, 1));
            for (int direction = UP; direction <= DOWN; ++direction) {
                boolean up = direction == UP;
                int to = order[slot + direction];
                TextView move = h.button(up ? "↑" : "↓", () -> {
                    if (to < 0 || order[slot] != id) return;
                    order[slot] = order[to];
                    order[to] = id;
                    StringBuilder saved = new StringBuilder();
                    for (int i = 0; i < order.length; i += CARD_WORDS) {
                        if (i != 0) saved.append(',');
                        saved.append(order[i]);
                    }
                    h.prefs.edit().putString(ORDER, saved.toString()).apply();
                    cardRows(cards, order);
                });
                move.setContentDescription("Move " + name + (up ? " up" : " down"));
                move.setPadding(0, 0, 0, 0);
                move.setEnabled(to >= 0);
                if (!move.isEnabled()) move.setAlpha(.3f);
                row.addView(move, edge, edge);
            }
        }
    }

    void manage() {
        LinearLayout rows =
            page("App Library", "New", () -> edit(h.tr("New category"), "", null, v -> changeGroup(null, v)));
        h.row(rows, h.tr("Layout & categories"), this::layoutOptions);
        h.row(rows, h.tr("Hidden Apps"), this::privatePanel);
        h.row(rows, h.tr("Search settings"), this::searchOptions);
        rows.addView(h.title(h.tr("Categories"), 18));
        Sections sections = new Sections(MANAGE, null, 0);
        for (int i = 0; i < sections.size(); i++) {
            String name = sections.name(i);
            int count = sections.count(i);
            h.row(rows, name + "    ·    " + count, () -> {
                LinearLayout box = page(name, "Add apps", () -> members(name));
                h.row(box, "Rename category",
                    () -> edit(h.tr("Rename category"), name, null, v -> changeGroup(name, v)));
                if (idFor(name) >= CUSTOM) {
                    h.row(box, "Delete category",
                        ()
                            -> confirm("Delete " + name + "?", "Apps return to automatic categories.",
                                "Delete", () -> changeGroup(name, null)));
                }
                Sections current = new Sections(MANAGE, null, 0);
                for (int j = 0; j < current.size(); j++)
                    if (current.name(j).equals(name))
                        for (Item app : current.items(j, Collections.emptyList()))
                            h.row(box, app.name, () -> assign(app));
            });
        }
        h.row(rows, h.tr("All apps"), () -> h.library(false, null));
    }
    private void members(String name) {
        HashSet<String> add = new HashSet<>();
        LinearLayout rows = page("Add to " + name, "Save", () -> {
            SharedPreferences.Editor ed = h.prefs.edit();
            int id = idFor(name);
            for (String key : add) ed.putInt(key, id);
            ed.apply();
            manage();
        });
        Sections sections = new Sections(MANAGE, name, 0);
        for (int i = 0; i < sections.offered(); i++) {
            int index = sections.offer(i);
            String key = inventory.keys[index];
            CheckBox b = new CheckBox(h);
            b.setText(h.apps.get(index).name);
            b.setTextColor(Home.INK);
            b.setTypeface(h.art.font);
            b.setMinHeight(h.dp(48));
            b.setOnCheckedChangeListener((v, on) -> {
                if (on)
                    add.add(key);
                else
                    add.remove(key);
            });
            rows.addView(b);
        }
    }
    void assign(Item app) {
        String key = groupKey(app);
        LinearLayout box = page(app.name, null, null);
        h.row(box, "Automatic", () -> {
            h.prefs.edit().remove(key).apply();
            h.library(false, null);
        });
        Sections sections = new Sections(ASSIGN, null, 0);
        String selected = category(app);
        for (int i = 0; i < sections.size(); i++) {
            String name = sections.name(i);
            h.row(box, name + (selected.equals(name) ? "    ✓" : ""), () -> {
                h.prefs.edit().putInt(key, idFor(name)).apply();
                h.library(false, null);
            });
        }
    }

    void opened(Item item) {
        String usage = "usage." + item.key;
        int count = h.prefs.getInt(usage, 0);
        h.prefs.edit()
            .putLong("opened." + item.key, System.currentTimeMillis())
            .putInt(usage, Math.min(count + 1, 1000000))
            .apply();
    }
    private static native ByteBuffer searchBatch(String[] filters, int count, boolean metrics);
    private static native int rank(ByteBuffer batch, int length, boolean suggest, long now);
    private static native int query(ByteBuffer batch, String folded, boolean suggest, long now, int maximum);

    // A search overlay lives until the next launch or catalog refresh. Snapshot
    // the visible, locale-ordered items and usage once, not on every keystroke.
    final class SearchIndex {
        // SEARCH_STREAM in search.h. Two int vectors precede the timestamps.
        private static final int HEADER = 24;
        private final ArrayList<Item> items;
        private final ByteBuffer batch;
        private final boolean metrics;
        private final int longest;

        SearchIndex() {
            this(visibleApps(), true);
        }
        SearchIndex(ArrayList<Item> source, boolean personalize) {
            this(source, personalize, true);
        }
        private SearchIndex(ArrayList<Item> source, boolean personalize, boolean includeText) {
            items = source;
            metrics = personalize && h.prefs.getBoolean("suggest", true);
            int n = items.size();
            String[] filters = includeText ? new String[n] : null;
            if (includeText)
                for (int i = 0; i < n; ++i) filters[i] = items.get(i).filter;
            ByteBuffer packed = searchBatch(filters, n, metrics);
            if (packed == null) throw new IllegalStateException("Invalid search index");
            batch = packed.order(ByteOrder.nativeOrder());
            longest = batch.getInt(16);
            int opened = HEADER + 8 * n, uses = opened + 8 * n;
            if (metrics)
                for (int i = 0; i < n; ++i) {
                    String key = items.get(i).key;
                    batch.putLong(opened + 8 * i, h.prefs.getLong("opened." + key, 0));
                    batch.putInt(uses + 4 * i, h.prefs.getInt("usage." + key, 0));
                }
        }

        void find(String folded, ArrayList<Item> results) {
            find(folded, results, null, items.size());
        }

        // Home keeps only the rows it can show, including their stable scan
        // indices for arrival animations. Library callers need every hit.
        void find(String folded, ArrayList<Item> results, int[] indices, int limit) {
            results.clear();
            if (items.isEmpty() || folded.length() > longest) return;
            boolean suggest = metrics && h.prefs.getBoolean("suggest", true);
            long now = suggest ? System.currentTimeMillis() : 0;
            // Only extend the prefix if a matched app was hidden after opening.
            // Reuse the timestamp so already collected rows cannot reorder.
            int i = 0;
            for (int maximum = limit; ; maximum = items.size()) {
                int found = query(batch, folded, suggest, now, maximum);
                if (found < i || found > items.size())
                    throw new IllegalStateException("Invalid native search batch");
                for (; i < found; ++i) {
                    int id = batch.getInt(HEADER + 4 * i);
                    Item item = items.get(id);
                    if (!h.visible(item)) continue;
                    if (indices != null) indices[results.size()] = id;
                    results.add(item);
                    if (results.size() == limit) return;
                }
                if (found < maximum || maximum >= items.size()) return;
            }
        }
    }

    private ArrayList<Item> visibleApps() {
        ArrayList<Item> list = new ArrayList<>(h.apps.size());
        for (int i = 0; i < h.apps.size(); ++i) {
            Item it = h.apps.get(i);
            if (h.visible(it)) list.add(it);
        }
        return list;
    }
    // Library cards show four suggestions. The wide Zero Page has eight slots.
    ArrayList<Item> suggestions(ArrayList<Item> visible) {
        return suggestions(visible, 4);
    }
    private ArrayList<Item> suggestions(ArrayList<Item> visible, int limit) {
        ArrayList<Item> results = new ArrayList<>(limit);
        if (!visible.isEmpty()) new SearchIndex(visible, true, false).find("", results, null, limit);
        return results;
    }
    ArrayList<Item> available(boolean suggest) {
        ArrayList<Item> visible = visibleApps();
        return suggest && h.prefs.getBoolean("suggest", true) ? suggestions(visible, 8) : visible;
    }
    void searchOptions() {
        LinearLayout rows = page("Search settings", null, null);
        h.toggle(rows, "Suggest apps", "suggest", h.prefs.getBoolean("suggest", true));
        h.toggle(rows, "Recent results", "recents", h.prefs.getBoolean("recents", true));
        h.row(rows, "Clear recent results", () -> {
            h.prefs.edit().remove("history").apply();
            searchOptions();
        });
        TextView note =
            h.title("Only apps opened from search are remembered here. Search text stays private.", 14);
        note.setPadding(0, h.dp(12), 0, 0);
        rows.addView(note);
    }
    private JSONArray history() {
        try {
            return new JSONArray(h.prefs.getString("history", "[]"));
        } catch (JSONException ignored) {
            return new JSONArray();
        }
    }
    private JSONArray history(String key, boolean prepend) {
        JSONArray keys = history(), keep = new JSONArray();
        if (prepend) keep.put(key);
        for (int i = 0; i < keys.length() && i < 6 && keep.length() < 6; i++) {
            String old = keys.optString(i);
            if (!old.isEmpty() && !old.equals(key)) keep.put(old);
        }
        return keep;
    }
    void remember(Item item) {
        // Library taps and IME submissions reach here before device authentication.
        if (!h.prefs.getBoolean("recents", true) || !h.visible(item) || h.guard.requires(item))
            return;
        h.prefs.edit().putString("history", history(item.key, true).toString()).apply();
    }
    // Keep preference order and duplicates. Resolve the Android JSON coercion
    // once per key and recheck visibility and locks at display time.
    ArrayList<Item> recentApps(int limit) {
        ArrayList<Item> result = new ArrayList<>();
        JSONArray keys = history();
        for (int i = 0; i < limit && i < keys.length(); ++i) {
            String key = keys.optString(i);
            for (Item item : h.apps)
                if (item.key.equals(key) && h.visible(item) && !h.guard.requires(item)) {
                    result.add(item);
                    break;
                }
        }
        return result;
    }
    void recent(LinearLayout box, EditText field) {
        if (!h.prefs.getBoolean("recents", true))
            return;
        HorizontalScrollView tray = new SpringScroll.Row(h);
        LinearLayout row = new LinearLayout(h);
        tray.setHorizontalScrollBarEnabled(false);
        tray.addView(row);
        for (Item item : recentApps(6)) {
            TextView chip = h.button(item.name, null);
            chip.setOnClickListener(v -> {
                remember(item);
                h.launchFrom(item, v);
            });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-2, -2);
            lp.setMarginEnd(h.dp(6));
            row.addView(chip, lp);
        }
        if (row.getChildCount() == 0)
            return;
        box.addView(tray);
        field.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int i, int n, int m) {}
            public void onTextChanged(CharSequence s, int i, int n, int m) {
                tray.setVisibility(s.length() == 0 ? View.VISIBLE : View.GONE);
            }
            public void afterTextChanged(Editable s) {}
        });
    }
}
