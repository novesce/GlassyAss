// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import static org.glassyass.launcher.Home.Item;
import java.util.*;
import org.json.*;

// Created after the locale sort on the icons worker, then handed off to the UI
// with that scan. Keep the original slot titles only until binding.
final class HomeOrder {
    private static final int PRIORITY = 1, HIDDEN = 2, CONCEALED = 4, NEW = 8;
    static final int PIN = -16, UNPIN = -17;
    private static native int plan(int[] batch, int[] saved, boolean preload, boolean add, boolean hasOrder,
        int[] pins);
    private static native int drop(int action, int count, int dock, boolean arrange, int from, int to,
        int fromMembers, int toMembers, int[] edit);

    private static native int workspaceDrop(int action, int count, int dock, int capacity,
        int saved, boolean arrange, int from, int to, int fromMembers, int toMembers, int[] edit);

    private static native int[] decode(String json, String[] keys, String[][] titles);
    private static final int[] EMPTY = new int[0];
    private final int[] batch;
    private String source;
    private String[] titles;
    private int[] saved;

    HomeOrder(List<Item> apps) {
        batch = new int[Math.multiplyExact(apps.size(), 3)];
    }

    // Only reached for malformed preferences or older Android JSON dialects.
    // Use the platform's optString coercions, including nulls and non-strings.
    private static String normalize(String json) {
        try {
            JSONArray old = new JSONArray(json), slots = new JSONArray();
            for (int i = 0; i < old.length(); i++) {
                JSONObject folder = old.optJSONObject(i);
                if (folder == null) {
                    slots.put(old.optString(i));
                    continue;
                }
                JSONArray members = folder.optJSONArray("apps");
                JSONObject entry = new JSONObject().put("name", folder.optString("name", "Folder"));
                if (members != null) {
                    JSONArray keys = new JSONArray();
                    for (int j = 0; j < members.length(); j++) keys.put(members.optString(j));
                    entry.put("apps", keys);
                }
                slots.put(entry);
            }
            return slots.toString();
        } catch (JSONException invalid) {
            return "[]";
        }
    }

    void read(List<Item> apps, String json) {
        // A drag or settings change can replace the order before the UI binds.
        if (json.equals(source)) return;
        titles = null;
        saved = EMPTY;
        if (!json.equals("[]")) {
            String[] keys = new String[apps.size()];
            for (int i = 0; i < keys.length; ++i) keys[i] = apps.get(i).key;
            String[][] names = new String[1][];
            saved = decode(json, keys, names);
            if (saved == null) saved = decode(normalize(json), keys, names);
            if (saved == null) throw new IllegalStateException("Invalid workspace order");
            titles = names[0];
        }
        source = json;
    }

    int preload(List<Item> apps) {
        for (int i = 0; i < apps.size(); i++)
            batch[i] = apps.get(i).preload ? PRIORITY : 0;
        int size = plan(batch, saved, true, false, false, null);
        if (size < 0) throw new IllegalStateException("Invalid preload plan");
        return size;
    }

    int appAt(int i) {
        return batch[batch.length / 3 + i];
    }

    void restore(Home h, Set<String> previous) {
        int n = h.apps.size();
        read(h.apps, h.prefs.getString("order", "[]"));
        for (int i = 0; i < n; i++) {
            Item item = h.apps.get(i);
            batch[i] = (h.hidden.contains(item.key) ? HIDDEN : 0) | (!h.visible(item) ? CONCEALED : 0)
                | (!item.mini && previous != null && !previous.contains(item.key) ? NEW : 0);
        }
        // A visibility change may collapse a folder. Keep the original order,
        // including its members, until the user actually edits the workspace.
        boolean preserveOrder = false;
        for (int id : saved)
            if (id >= 0 && id < n && h.apps.get(id).miniHidden) {
                preserveOrder = true;
                break;
            }
        int capacity = h.dockCapacity();
        int[] pins = {h.prefs.getInt("dockPins", capacity)};
        boolean hasOrder = h.prefs.contains("order");
        int size = plan(batch, saved, false, h.prefs.getBoolean("add", true), hasOrder, pins);
        if (size < 0) throw new IllegalStateException("Invalid restore plan");
        if (previous != null)
            for (int i = 0; i < n; i++)
                if ((batch[i] & (NEW | HIDDEN)) == (NEW | HIDDEN))
                    h.hidden.add(h.apps.get(i).key);

        h.items.clear();
        if (saved.length == 0 && !hasOrder) {
            ArrayList<Item> rest = new ArrayList<>(size);
            for (int i = 0; i < size; i++) rest.add(h.apps.get(appAt(i)));
            h.defaults(rest);
            pins[0] = Math.min(capacity, h.items.size());
        } else {
            for (int i = 0; i < size;) {
                int index = appAt(i++);
                if (index >= 0) {
                    h.items.add(h.apps.get(index));
                    continue;
                }
                int count = appAt(i++);
                ArrayList<Item> members = new ArrayList<>(count);
                for (int j = 0; j < count; j++) members.add(h.apps.get(appAt(i++)));
                String name = titles == null || titles[~index] == null ? "Folder" : titles[~index];
                h.items.add(new Item(null, name, null, members));
            }
        }
        titles = null;
        saved = null;
        source = null;
        h.save(preserveOrder, pins[0]);
    }

    private static final int SWAP = 1, MOVE = 2, GROUP = 3;
    private static final int FROM = 0, TO = 1, TICK = 2, TITLE = 3, SIZE = 4, FIRST = 5, SECOND = 6;
    private static final int SAVED_PINS = 7;
    private final int[] edit = new int[8];

    private static int members(List<Item> items, int slot) {
        if (slot < 0 || slot >= items.size()) return -1;
        Item app = items.get(slot);
        return app.folder() ? app.members.size() : -1;
    }

    private static void append(List<Item> items, int ref, ArrayList<Item> group) {
        if (ref >= 0) {
            group.add(items.get(ref));
        } else {
            ArrayList<Item> members = items.get(~ref).members;
            for (int i = 0; i < members.size(); i++) group.add(members.get(i));
        }
    }

    void move(Home h, int action, int from, int to, boolean gesture) {
        ArrayList<Item> items = h.items;
        int pins = h.surface.dockCount;
        int kind = workspaceDrop(action, items.size(), pins, action == PIN ? h.dockCapacity() : 0,
            h.pinnedCount, h.prefs.getBoolean("arrange", false), from, to,
            members(items, from), members(items, to), edit);
        switch (kind) {
            case SWAP:
                Collections.swap(items, edit[FROM], edit[TO]);
                break;
            case MOVE:
                items.add(edit[TO], items.remove(edit[FROM]));
                break;
            case GROUP:
                ArrayList<Item> group = new ArrayList<>(edit[SIZE]);
                append(items, edit[FIRST], group);
                append(items, edit[SECOND], group);
                String title = edit[TITLE] < 0 ? "Folder" : items.get(edit[TITLE]).name;
                items.set(edit[TO], new Item(null, title, null, group));
                items.remove(edit[FROM]);
                break;
            default:
                return;
        }
        if (gesture && edit[TICK] != 0)
            h.surface.performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK);
        h.save(false, edit[SAVED_PINS]);
    }
}
