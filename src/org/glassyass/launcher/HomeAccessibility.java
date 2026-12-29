// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.Context;
import android.graphics.Rect;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewParent;
import android.view.accessibility.*;
import android.widget.Button;
import java.util.IdentityHashMap;
import static android.view.accessibility.AccessibilityEvent.*;
import static android.view.accessibility.AccessibilityNodeInfo.*;

// The scene remains a single draw surface. Android only needs a small virtual
// hierarchy for the current workspace, independent of display frame rate.
final class HomeAccessibility extends AccessibilityNodeProvider {
    private static final int NONE = Integer.MIN_VALUE, FIRST = 2, STEP = 5;
    private final Surface view;
    private final Home h;
    private final AccessibilityManager manager;
    private final int[] plan = new int[FIRST + 192 * STEP], ids = new int[192], xy = new int[2];
    private IdentityHashMap<Home.Item,Integer> visible = new IdentityHashMap<>();
    private int used, nextId = 4, focus = NONE, hover = NONE;
    private boolean dirty = true;
    private boolean current(int slot, int id) {
        if (slot < 0) return true;
        if (slot >= h.items.size()) return false;
        Integer visibleId = visible.get(h.items.get(slot));
        return visibleId != null && visibleId == id;
    }

    HomeAccessibility(Surface surface) {
        view = surface;
        h = surface.host;
        manager = (AccessibilityManager)view.getContext().getSystemService(Context.ACCESSIBILITY_SERVICE);
    }

    private int id(int i) { return ids[(i-FIRST)/STEP]; }
    private int index(int id) {
        for (int i = FIRST; i < used; i += STEP) if (id(i) == id) return i;
        return -1;
    }
    private void refresh() {
        if (!dirty) return;
        used = view.readTargets(plan);
        // Never reuse a stale node ID for a different app after a package
        // change or a reorder. Keep at most one page of references.
        IdentityHashMap<Home.Item,Integer> current = new IdentityHashMap<>();
        for (int i = FIRST; i < used; i += STEP) {
            int slot = plan[i];
            if (slot >= h.items.size()) { used = i; break; }
            int id = -slot - 2;
            if (slot >= 0) {
                Home.Item item = h.items.get(slot);
                Integer previous = visible.get(item);
                id = previous == null ? nextId++ : previous;
                current.put(item,id);
            }
            ids[(i-FIRST)/STEP] = id;
        }
        visible = current;
        dirty = used == 0;
    }
    void changed(boolean layout) {
        dirty = true;
        if (!manager.isEnabled() || !view.isAttachedToWindow()) return;
        int page = plan[0];
        refresh();
        if (page == plan[0] && !layout) return;
        if (index(focus) < 0) clearFocus();
        hover = NONE;
        send(HOST_VIEW_ID, TYPE_WINDOW_CONTENT_CHANGED);
        if (page != plan[0]) send(HOST_VIEW_ID, TYPE_VIEW_SCROLLED);
    }
    private String label(int slot) {
        if (slot == -4) return h.tr("Search apps");
        if (slot < 0) return h.slots.label(-slot-2) + ", " + h.tr("Widget");
        Home.Item item = h.items.get(slot);
        if (!item.folder()) return item.name;
        String folder = h.tr("Folder");
        return folder.equals(item.name) ? folder : item.name + ", " + folder;
    }
    private void send(int id, int type) {
        ViewParent parent = view.getParent();
        if (!manager.isEnabled() || parent == null) return;
        AccessibilityEvent e = AccessibilityEvent.obtain(type);
        e.setPackageName(h.getPackageName());
        e.setEnabled(true);
        e.setSource(view,id);
        int i = index(id);
        if (i >= 0 && current(plan[i],id)) {
            e.setClassName(Button.class.getName());
            e.setContentDescription(label(plan[i]));
        } else {
            e.setClassName(Surface.class.getName());
            if (type == TYPE_WINDOW_CONTENT_CHANGED) e.setContentChangeTypes(CONTENT_CHANGE_TYPE_SUBTREE);
            if (type == TYPE_VIEW_SCROLLED) {
                e.setFromIndex(plan[0]);
                e.setToIndex(plan[0]);
                e.setItemCount(plan[1]);
                e.setScrollable(true);
            }
        }
        parent.requestSendAccessibilityEvent(view,e);
    }
    private void clearFocus() {
        int old = focus;
        focus = NONE;
        if (old != NONE) send(old,TYPE_VIEW_ACCESSIBILITY_FOCUS_CLEARED);
    }
    private boolean covered() {
        return view.getImportantForAccessibility() == View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS
            || h.panels.overlayVisible() || h.shortcuts != null;
    }
    @Override public AccessibilityNodeInfo findFocus(int type) {
        return type == FOCUS_ACCESSIBILITY && focus != NONE ? createAccessibilityNodeInfo(focus) : null;
    }
    @Override public AccessibilityNodeInfo createAccessibilityNodeInfo(int id) {
        refresh();
        if (id == HOST_VIEW_ID) {
            AccessibilityNodeInfo root = AccessibilityNodeInfo.obtain(view);
            view.onInitializeAccessibilityNodeInfo(root);
            root.setClickable(false);
            root.removeAction(AccessibilityAction.ACTION_CLICK);
            // Some accessibility clients explicitly include unimportant views.
            // Never advertise launchers behind the popup in that case either.
            if (covered()) {
                root.setVisibleToUser(false);
                return root;
            }
            root.setScrollable(plan[1] > 1);
            if (plan[0] > 0) root.addAction(ACTION_SCROLL_BACKWARD);
            if (plan[0]+1 < plan[1]) root.addAction(ACTION_SCROLL_FORWARD);
            for (int i = FIRST; i < used; i += STEP) root.addChild(view,id(i));
            return root;
        }
        if (covered()) return null;
        int i = index(id);
        if (i < 0) return null;
        int slot = plan[i];
        if (!current(slot,id)) return null;
        AccessibilityNodeInfo node = AccessibilityNodeInfo.obtain(view,id);
        node.setParent(view);
        node.setPackageName(h.getPackageName());
        node.setClassName(Button.class.getName());
        node.setContentDescription(label(slot));
        node.setVisibleToUser(view.isShown());
        node.setEnabled(view.isEnabled());
        node.setClickable(true);
        node.addAction(ACTION_CLICK);
        node.setAccessibilityFocused(focus == id);
        node.addAction(focus == id ? ACTION_CLEAR_ACCESSIBILITY_FOCUS : ACTION_ACCESSIBILITY_FOCUS);
        node.setLongClickable(true);
        node.addAction(slot == -4 ? new AccessibilityAction(ACTION_LONG_CLICK,h.tr("App Library"))
            : AccessibilityAction.ACTION_LONG_CLICK);
        Rect bounds = new Rect(plan[i+1],plan[i+2],plan[i+3],plan[i+4]);
        node.setBoundsInParent(bounds);
        view.getLocationOnScreen(xy);
        bounds.offset(xy[0],xy[1]);
        node.setBoundsInScreen(bounds);
        return node;
    }
    @Override public boolean performAction(int id, int action, Bundle args) {
        if (action == ACTION_CLEAR_ACCESSIBILITY_FOCUS && focus == id) {
            clearFocus();
            return true;
        }
        if (!view.isShown() || !view.isEnabled() || h.ptr == 0 || covered() || h.popup != null) return false;
        refresh();
        if (id == HOST_VIEW_ID) {
            if (action == ACTION_SCROLL_FORWARD || action == ACTION_SCROLL_BACKWARD) {
                int delta = action == ACTION_SCROLL_FORWARD ? 1 : -1;
                if (plan[0]+delta < 0 || plan[0]+delta >= plan[1]) return false;
                view.event(6,delta,0,0);
                return true;
            }
            return view.performAccessibilityAction(action,args);
        }
        int i = index(id);
        if (i < 0) return false;
        int slot = plan[i];
        if (!current(slot,id)) return false;
        if (action == ACTION_ACCESSIBILITY_FOCUS && focus != id) {
            clearFocus();
            focus = id;
            send(id,TYPE_VIEW_ACCESSIBILITY_FOCUSED);
            return true;
        }
        if (action == ACTION_CLICK) {
            send(id,TYPE_VIEW_CLICKED);
            view.activate(slot);
            return true;
        }
        if (action == ACTION_LONG_CLICK) {
            send(id,TYPE_VIEW_LONG_CLICKED);
            if (slot == -4) view.activate(-5);
            else if (slot < 0) h.slots.change(-slot-2);
            else h.menu(h.items.get(slot));
            return true;
        }
        return false;
    }
    boolean explore(MotionEvent event) {
        if (!manager.isTouchExplorationEnabled() || covered())
            return false;
        refresh();
        int hit = NONE;
        if (event.getActionMasked() != MotionEvent.ACTION_HOVER_EXIT) {
            float x = event.getX(), y = event.getY();
            for (int i = FIRST; i < used; i += STEP)
                if (x >= plan[i+1] && x < plan[i+3] && y >= plan[i+2] && y < plan[i+4]) {
                    hit = id(i);
                    break;
                }
        }
        int old = hover;
        if (hit != old) {
            hover = hit;
            if (hit != NONE) send(hit,TYPE_VIEW_HOVER_ENTER);
            if (old != NONE) send(old,TYPE_VIEW_HOVER_EXIT);
        }
        return hit != NONE || old != NONE;
    }
}
