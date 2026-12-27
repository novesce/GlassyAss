// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.lang.reflect.Method;
import java.util.Arrays;

// Compare the packed JNI rows with the Java expressions before View binding.
final class SettingsPresentationTest {
    private static void guide() throws Exception {
        Method plan = Welcome.class.getDeclaredMethod("planGuide", int[].class, boolean.class,
            int.class, int.class);
        plan.setAccessible(true);
        var titles = Welcome.class.getDeclaredField("TITLES");
        titles.setAccessible(true);
        int count = ((String[]) titles.get(null)).length;
        assert count == 6;
        int[] rows = new int[count * (5 + count)];
        for (boolean home : new boolean[]{false, true}) {
            plan.invoke(null, rows, home, 71, 82);
            for (int page = 0; page < count; ++page) {
                int at = page * (5 + count);
                boolean last = page == count - 1;
                assert rows[at] == page - 1 && rows[at+1] == (last ? -1 : page + 1);
                assert rows[at+2] == (page == 1 ? 71 : page == 2 ? 82 : page == 4 ? 3 : 0);
                int flags = rows[at+3];
                assert ((flags & 1) != 0) == (page == 3);
                assert ((flags & 2) != 0) == (last && home);
                assert ((flags & 4) != 0) == (page == 3 || (last && !home));
                assert rows[at+4] == page + 1;
                for (int i = 0; i < count; ++i)
                    assert rows[at+5+i] == (i == page ? 0xff3080ea : 0xffc5c5cc);
            }
        }
    }

    private static void grids() throws Exception {
        Method plan = Customize.class.getDeclaredMethod("planGrid", int[].class, int.class,
            int.class, int.class, int.class);
        plan.setAccessible(true);
        int[] cells = new int[Look.IMAGE * 5 + 1];
        for (int size = 1; size <= Look.IMAGE; size++)
            for (int columns = 1; columns <= 3; columns++)
                for (int selected = -1; selected <= size; selected++)
                    for (int base : new int[]{-1, 0, Look.finishes.length}) {
                        Arrays.fill(cells, 12345);
                        plan.invoke(null, cells, size, columns, selected, base);
                        for (int start = 0; start < size; start += columns) {
                            int used = Math.min(columns, size - start);
                            for (int i = 0; i < used; ++i) {
                                int index = start + i, at = index * 5;
                                assert cells[at] == (i == 0 ? 1 : 0);
                                assert cells[at+1] == (i == used - 1 ? columns - used : 0);
                                assert cells[at+2] == (index == selected ? 1 : 0);
                                assert cells[at+3] == (index == selected ? 0xff224c48 : 0xff2b2f3c);
                                assert cells[at+4] == (base < 0 ? -1 : base + index);
                            }
                        }
                        assert cells[size * 5] == 12345;
                    }
        int[] shortRow = {99};
        plan.invoke(null, shortRow, 1, 2, 0, -1);
        Arrays.fill(cells, 12345);
        plan.invoke(null, cells, 1, 0, 0, -1);
        plan.invoke(null, cells, Integer.MAX_VALUE, 2, 0, -1);
        assert shortRow[0] == 99 && cells[0] == 12345;
    }

    private static void sizes() {
        int[] out = new int[4];
        for (int pitch : new int[]{110, 165, 251})
            for (int icon = 0; icon <= 40; ++icon)
                for (boolean fixed : new boolean[]{true, false}) {
                    int[] base = new int[4];
                    SettingsPreview.sizeChange(base, 720, pitch, 2f, true, icon, 100,
                        fixed, false, 100, 100, false, false, true, false);
                    for (int font = 80; font <= 115; ++font) {
                        boolean changed = SettingsPreview.sizeChange(out, 720, pitch, 2f, true,
                            icon, font, fixed, false, base[2], 100, true, true, true, false);
                        assert !changed && base[0] == out[0] && out[2] == icon + 80 && out[3] == font;
                        assert Float.intBitsToFloat(out[1]) == Float.intBitsToFloat(base[1]) * (font / 100.f);
                        assert SettingsPreview.sizeChange(out, 720, pitch, 2f, true,
                            icon, font, fixed, true, base[2], 100, true, false, false, true) == (font != 100);
                        assert out[1] == 0;
                    }
                }
    }

    private static void menu() throws Exception {
        Method plan = SettingsHub.class.getDeclaredMethod("planPage", int[].class, int.class,
            float.class, boolean.class, boolean.class, int.class, int.class, boolean.class);
        plan.setAccessible(true);
        int[] original = new int[25], full = new int[36];
        int[] partial = new int[35];
        Arrays.fill(partial, 99);
        plan.invoke(null, partial, 0, 1.5f, false, true, 5, 7, true);
        assert partial[24] == 80 && partial[25] == 99 && partial[34] == 99;
        for (int dpi = 80; dpi <= 960; ++dpi) {
            float d = dpi / 160f;
            plan.invoke(null, original, 0, d, false, true, 5, 7, true);
            plan.invoke(null, full, 0, d, false, true, 5, 7, true);
            assert Arrays.equals(original, 0, 25, full, 0, 25);
            assert full[4] == 7 && full[23] == 40 && full[24] == 80;
            assert full[25] == Math.round(12*d) && full[26] == 18 && full[27] == Math.round(56*.23f*d);
            assert full[28] == Math.round(20*d) && full[29] == 16 && full[30] == Math.round(34*.23f*d);
            assert full[31] == Math.round(70*d) && full[32] == Math.round(16*d);
            assert full[33] == Math.round(14*d) && full[34] == Math.round(12*d) && full[35] == Math.round(52*d);
        }
    }

    public static void main(String[] args) throws Exception {
        System.loadLibrary("glassyass");
        guide();
        grids();
        menu();
        sizes();
        System.out.println("Welcome, customization grids and Settings menu metrics passed");
    }
}
