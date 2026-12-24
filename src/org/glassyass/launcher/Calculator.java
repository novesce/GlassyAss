// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.view.*;
import android.widget.*;

final class Calculator {
    private static native byte[] newState();
    private static native String press(byte[] state, char key);

    private static final String KEYS = "C~%/789*456-123+0Z.=";

    private static String label(char key) {
        switch (key) {
            case 'C': return "AC";
            case '~': return "±";
            case '/': return "÷";
            case '*': return "×";
            case '-': return "−";
            case 'Z': return "00";
            default: return String.valueOf(key);
        }
    }

    static void show(Home h) {
        byte[] state = newState();
        LinearLayout panel = h.column();
        h.header(panel, "Calculator", null, null);
        TextView display = h.title("0", 32);
        display.setGravity(Gravity.END);
        display.setSingleLine();
        panel.addView(display, -1, h.dp(56));
        for (int i = 0; i < 5; i++) {
            LinearLayout row = new LinearLayout(h);
            for (int j = 0; j < 4; j++) {
                char key = KEYS.charAt(4 * i + j);
                TextView button = h.button(label(key), () -> {
                    String value = press(state, key);
                    if (value != null)
                        display.setText(value);
                });
                button.setTextSize(19);
                if (j == 3)
                    button.setTextColor(0xffffbf78);
                LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, -2, 1);
                lp.setMargins(4, 4, 4, 4);
                row.addView(button, lp);
            }
            panel.addView(row);
        }
        ScrollView scroll = new ScrollView(h);
        scroll.addView(panel);
        LinearLayout outer = h.column();
        outer.addView(scroll);
        h.sheet(outer, false, null);
    }
}
