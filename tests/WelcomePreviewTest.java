// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.lang.reflect.Method;
import java.util.Arrays;

final class WelcomePreviewTest {
    private static Method method(String name, Class<?>... types) throws Exception {
        Method m = Welcome.class.getDeclaredMethod(name, types);
        m.setAccessible(true);
        return m;
    }

    private static void bindings() throws Exception {
        Method init = method("initialize", int[].class, int[].class, boolean.class, boolean.class, float.class);
        Method original = method("planGuide", int[].class, boolean.class, int.class, int.class);
        int[] guide = new int[90], reference = new int[90], plan = new int[119];
        for (int flags = 0; flags < 4; ++flags) {
            boolean home = (flags & 1) != 0, language = (flags & 2) != 0;
            String[] copy = ((String) init.invoke(null, guide, plan, home, language, 2.625f)).split("\n", -1);
            original.invoke(null, reference, home, 1, 2);
            assert Arrays.equals(guide, reference);
            assert copy[0].equals("Choose language") && copy[1].equals("You can change this later in Settings.");
            assert copy[plan[27]].equals(language ? "Save" : "Continue");
            assert copy[plan[23] + 6].equals("GlassyAss is already your Home app.");
            assert copy[plan[23] + 7].equals("These settings apply in Full rendering mode.");
            assert Arrays.equals(Arrays.copyOfRange(copy, plan[24], plan[24]+9), new String[]{
                "", "Continue", "Set Wallpaper", "Skip setup", "Skip", "Set up Control Center",
                "Set as default", "Done", "Not now"});
            assert Arrays.equals(Arrays.copyOfRange(copy, plan[25], plan[26]),
                new String[]{"Tide", "Dusk", "Jade", "Iris", "Night"});
            int count = 0;
            for (int k = plan[26]; k + 1 < copy.length; k += 2) {
                String tag = Language.tag(count++);
                assert tag.equals(copy[k]);
                assert copy[k+1].equals(tag.equals("id-ID") ? "Bahasa Indonesia"
                    : tag.equals("fil-PH") ? "Filipino / Tagalog" : "");
            }
            assert count == 21 && Language.tag(count) == null;
        }
        Arrays.fill(guide, -3);
        assert init.invoke(null, guide, new int[118], false, false, 2f) == null;
        assert guide[0] == -3;
        assert init.invoke(null, new int[89], plan, false, false, 2f) == null;
    }

    private static void samples() throws Exception {
        Method batch = method("planSizes", int[].class, int.class, int.class, float.class,
            boolean.class, int.class, boolean.class);
        int[] sizes = new int[166], single = new int[4];
        for (int flags = 0; flags < 4; ++flags)
            for (int pitch : new int[]{57, 131, 238, 340})
                for (int font : new int[]{0, 80, 101, 115, 200}) {
                    boolean compact = (flags & 1) != 0, labels = (flags & 2) != 0;
                    batch.invoke(null, sizes, 720, pitch, 2.625f, compact, font, labels);
                    for (int i = 0; i <= 40; ++i)
                        for (int fixed = 0; fixed <= 1; ++fixed) {
                            SettingsPreview.sizeChange(single, 720, pitch, 2.625f, compact, i, font,
                                fixed != 0, !labels, 100, font, false, false, true, false);
                            int at = 2 + 4 * i;
                            assert single[0] == sizes[at+1] && single[1] == sizes[at+2+fixed];
                            assert single[2] == sizes[at];
                        }
                }
        int[] shortPlan = {-3};
        batch.invoke(null, shortPlan, 720, 120, 2f, false, 100, true);
        assert shortPlan[0] == -3;
    }

    public static void main(String[] args) throws Exception {
        System.loadLibrary("glassyass");
        bindings();
        samples();
        System.out.println("Welcome JNI guide, labels, locale pairs and size differential passed");
    }
}
