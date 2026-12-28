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

    // Use the actual enum names from the binder. A C/Java ordinal drift must
    // fail even when every numeric destination is still in range.
    private static Object[] values(String type) throws Exception {
        return Class.forName(SettingsHub.class.getName() + "$" + type).getEnumConstants();
    }

    private static void contents() throws Exception {
        Method plan = SettingsHub.class.getDeclaredMethod("planContents", int[].class, int.class,
            boolean.class, boolean.class, boolean.class, int.class, boolean.class, boolean.class,
            boolean.class, boolean.class, boolean.class, boolean.class, boolean.class, boolean.class,
            int.class, int.class, int.class, float.class);
        Method strings = SettingsHub.class.getDeclaredMethod("settingsCopy");
        plan.setAccessible(true);
        strings.setAccessible(true);
        String[] copy = ((String) strings.invoke(null)).split("\n", -1);
        Object[] pages = values("Page"), actions = values("Action"), controls = values("Control");
        String[] titles = {"Settings", "Mini Apps", "Launcher updates", "Change App Icon", "Change App Name",
            "General", "Homescreen Style", "Search Settings", "Appearance", "Screen Grid", "App Animations",
            "Page Transition", "Page Transition", "Flexible Text Size"};
        int[] out = new int[12 + 40 * 4 + 1];
        assert pages.length == titles.length;
        for (int bits = 0; bits < 256; ++bits) {
            boolean home = (bits & 1) != 0, seen = (bits & 2) != 0, ready = (bits & 4) != 0;
            boolean lite = (bits & 8) != 0, widgets = (bits & 16) != 0, moving = (bits & 32) != 0;
            boolean history = (bits & 64) != 0, results = (bits & 128) != 0;
            int mode = bits % 6 - 1;
            for (int page = 0; page < titles.length; ++page) {
                Arrays.fill(out, -99);
                int end = (int) plan.invoke(null, out, page, home, moving, seen, ready ? 1 : -1, lite,
                    widgets, moving, ready, history, results, lite, widgets, mode, 421, 1199, 2.25f);
                assert out[end] == -99 && end <= out.length - 1 && end % 4 == 0;
                assert copy[out[0]].equals(titles[page]);
                assert out[1] == (page == 0 ? 36 : 12);
                StringBuilder summary = new StringBuilder();
                for (int i = 12; i < end; i += 4) {
                    int offset = out[i+1], target = out[i+2], value = out[i+3];
                    String label = copy[offset], key = copy[offset+1];
                    String kind = i < out[1] ? "FUNCTION" : controls[out[i]].toString();
                    if (summary.length() != 0) summary.append(' ');
                    switch (kind) {
                    case "FUNCTION": case "LINK":
                        String action = (target < pages.length ? pages[target] : actions[target - pages.length]).toString();
                        if (kind.equals("FUNCTION")) {
                            assert !copy[offset+2].isEmpty();
                            summary.append(out[i]).append('/');
                        }
                        if (page == 0) assert !key.isEmpty();
                        assert !label.isEmpty();
                        if (action.equals("UPDATES"))
                            assert label.equals(ready ? "Launcher updates · Ready" : "Launcher updates");
                        if (action.equals("STYLE")) assert value == (seen ? 0 : 2);
                        if (action.equals("GUIDE")) assert value == 1;
                        summary.append(action);
                        break;
                    case "SECTION": summary.append('[').append(label).append(']'); break;
                    case "TOGGLE": summary.append(key).append('=').append(value); break;
                    case "SLOT": case "APPS": summary.append(kind).append(target); break;
                    case "MODE": summary.append(label).append(target).append('=').append(value); break;
                    case "LIGHT": case "DARK": summary.append(kind).append(target).append('/').append(value); break;
                    default: summary.append(kind);
                    }
                }
                String expected;
                switch (pages[page].toString()) {
                case "ROOT":
                    expected = "0/CONTROLS 0/RENDERING 0/WALLPAPER 1/CALCULATOR 0/ICON 1/LOCK "
                        + (home ? "" : "PROMPT ") + "[General] CUSTOMIZE GUIDE LANGUAGE DEFAULT TEXT_SIZE GENERAL "
                        + "ICON STYLE GRID TRANSITION HIDDEN MINI LIBRARY NAME APPEARANCE "
                        + "[App Functions Settings] SEARCH CONTROLS LOCK GLASS RENDERING "
                        + "[Launcher] UPDATES ANIMATIONS RELOAD RESTORE";
                    break;
                case "MINI": expected = "NOTE [Shortcuts] MINIS NOTE"; break;
                case "UPDATES": expected = ready ? "[GitHub releases] autoUpdates=1 NOTE [] CHECK INSTALL STATUS" : "NOTE"; break;
                case "ICON": expected = "[Apps] APPS1"; break;
                case "NAME": expected = "[Apps] APPS0"; break;
                case "GENERAL":
                    expected = "[Options] full_screen_option=0 allowLandscape=0 arrange=0 "
                        + (lite ? "RENDERING" : "blur=1") + " [Change App Size] SIZES NOTE [GlassyAss] add=1";
                    break;
                case "STYLE":
                    expected = (lite ? "NOTE " : "") + "STYLE [Home Screen] widgets="
                        + (widgets ? "1 SLOT0 SLOT1" : "0") + " PACKS FONTS icons=1 WALLPAPER movingWallpaper="
                        + (moving ? 1 : 0) + " GLASS TEXT_SIZE";
                    assert out[5] == (widgets ? 1 : 0) && out[10] == (widgets ? 0 : 1);
                    break;
                case "SEARCH":
                    expected = "[General] suggest=1 recents=" + (history ? 1 : 0)
                        + (history && results ? " CLEAR" : "") + " NOTE";
                    break;
                case "APPEARANCE":
                    expected = "APPEARANCE Auto3=" + (mode == 3 ? "1 NOTE LIGHT7/1 DARK19/59 NOTE" : "0 NOTE")
                        + " System0=" + (mode == 0 ? 1 : 0)
                        + " NOTE [Home Screen] GLASS TEXT_SIZE MATERIALS WALLPAPER movingWallpaper=" + (moving ? 1 : 0);
                    assert out[5] == (lite ? 0 : 1) && out[10] == (lite ? 1 : 0);
                    break;
                case "GRID": expected = "GRID"; break;
                case "ANIMATIONS":
                    expected = "MOTION_GROUP unlock_animation=0 remote_animation=1 [Motion] "
                        + (lite ? "NOTE" : "reduced=0") + " ANIMATION_TRANSITION";
                    break;
                case "TRANSITION": case "ANIMATION_TRANSITION": expected = "EFFECTS"; break;
                case "TEXT_SIZE": expected = "[Change App Size] SIZES NOTE"; break;
                default: throw new AssertionError(page);
                }
                assert expected.contentEquals(summary) : pages[page] + " " + summary;
            }
        }
        int[] shortPlan = {-1, -1};
        for (int page : new int[]{-1, 0, 14, Integer.MAX_VALUE}) {
            int end = (int) plan.invoke(null, shortPlan, page, false, false, false, 0, false,
                false, false, false, false, false, false, false, 0, 0, 0, 1f);
            assert end == 0 && shortPlan[0] == -1 && shortPlan[1] == -1;
        }
    }

    public static void main(String[] args) throws Exception {
        System.loadLibrary("glassyass");
        guide();
        grids();
        menu();
        contents();
        sizes();
        System.out.println("Welcome, customization grids and Settings menu metrics passed");
    }
}
