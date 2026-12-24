// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.SharedPreferences;
import java.lang.reflect.Proxy;
import java.util.HashMap;
import java.util.Map;

/** Run with -ea, android.jar and the compiled launcher on the host classpath. */
public final class WidgetEditorTest {
    public static void main(String[] args) {
        Map<String, Integer> data = new HashMap<>();
        SharedPreferences prefs = (SharedPreferences) Proxy.newProxyInstance(
            SharedPreferences.class.getClassLoader(),
            new Class<?>[]{SharedPreferences.class, SharedPreferences.Editor.class},
            (self, method, values) -> {
                switch (method.getName()) {
                    case "getInt": return data.getOrDefault(values[0], (Integer)values[1]);
                    case "edit": return self;
                    case "putInt": data.put((String)values[0], (Integer)values[1]); return self;
                    case "apply": return null;
                    default: throw new AssertionError(method);
                }
            });
        int[] p = new int[41];
        p[13] = 3;
        assert WidgetSlots.verticalDrag(0, 70, 22);
        assert WidgetSlots.verticalDrag(12, -22, 22);
        assert !WidgetSlots.verticalDrag(0, 21, 22);
        assert !WidgetSlots.verticalDrag(80, 38, 22);
        data.put("slot1", 0); // Android's invalid widget ID.
        WidgetEditor.requests(prefs, null, p);
        assert p[32] == 0 && p[36] == 0;
        data.put("slot1", PhotoWidget.ID);
        WidgetEditor.requests(prefs, null, p);
        assert p[34] == 2 && p[36] == 2 && p[37] == 2;
        data.remove("slot1");
        data.put("slot0", 42);
        WidgetEditor.requests(prefs, null, p);
        assert p[32] == 2 && p[33] == 2 && p[36] == 0;

        // A custom right slot occupying the left corner must win over
        // a newly bound provider's fallback request.
        data.put("widgetCells1", 0x02020000);
        WidgetEditor.requests(prefs, null, p);
        assert p[32] == 0 && p[36] == 2 && p[37] == 2;

        // A constrained viewport and a no-op Done preserve the tall request.
        data.put("widgetCells0", 0x04010203);
        int[] compact = {3, 0, 1, 2, 0, 0, 2, 2, -1};
        WidgetEditor.requests(prefs, compact, p);
        assert p[38] == -1;
        WidgetEditor.save(prefs, 3, new int[]{0x02010003, 0x02020000}, p);
        WidgetEditor.requests(prefs, null, p);
        assert p[30] == 3 && p[31] == 2 && p[32] == 1 && p[33] == 4 && p[38] == 0;

        // Persist resolved cells together. A subsequent single-slot edit
        // must leave the hidden slot's last position intact.
        WidgetEditor.requests(prefs, compact, p);
        WidgetEditor.save(prefs, 3, new int[]{0, 0}, p);
        p[30] = 1;
        p[36] = p[37] = 0;
        WidgetEditor.save(prefs, 1, new int[]{0x02010003, 0}, p);
        assert data.get("widgetCells0") == 0x02010001;
        assert data.get("widgetCells1") == 0x02020000;
        System.out.println("Widget requests, short windows and placement persistence passed.");
    }
}
