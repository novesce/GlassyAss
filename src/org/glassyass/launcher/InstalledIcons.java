// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.*;
import android.content.pm.*;
import android.content.res.*;
import android.graphics.drawable.Drawable;
import android.util.Xml;
import java.io.*;
import java.util.*;
import org.xmlpull.v1.XmlPullParser;

// ADW-compatible packs are data sources only. Read their resource table on
// the icon worker, and retain mappings only for installed launcher entries.
final class InstalledIcons {
    static final String KEY = "installedIcons";
    private static final String[] ACTIONS = {"org.adw.launcher.THEMES", "com.gau.go.launcherex.theme",
        "com.novalauncher.THEME", "com.anddoes.launcher.THEME", "com.teslacoilsw.launcher.THEME"};
    private static final java.util.regex.Pattern DRAWABLE =
        java.util.regex.Pattern.compile("[A-Za-z_][A-Za-z_0-9.]*");
    private final HashMap<String,Integer> ids = new HashMap<>();
    private Resources resources;
    String identity = "";

    InstalledIcons(PackageManager pm, String pkg, List<ResolveInfo> apps) {
        if (pkg.isEmpty()) return;
        try {
            PackageInfo info = pm.getPackageInfo(pkg, 0);
            resources = pm.getResourcesForApplication(info.applicationInfo);
            HashSet<String> wanted = new HashSet<>();
            for (ResolveInfo ri : apps) {
                ActivityInfo a = ri.activityInfo;
                if (a != null) wanted.add(new ComponentName(a.packageName, a.name).flattenToString());
            }
            int filter = resources.getIdentifier("appfilter", "xml", pkg);
            if (filter != 0) {
                try (XmlResourceParser xml = resources.getXml(filter)) { read(xml, wanted, pkg); }
            } else {
                try (InputStream stream = resources.getAssets().open("appfilter.xml")) {
                    XmlPullParser xml = Xml.newPullParser();
                    xml.setFeature(XmlPullParser.FEATURE_PROCESS_DOCDECL, false);
                    xml.setInput(stream, "UTF-8");
                    read(xml, wanted, pkg);
                }
            }
            if (!ids.isEmpty()) identity = pkg + "/" + info.lastUpdateTime;
        } catch (Exception e) {
            ids.clear();
            resources = null;
        }
    }
    private void read(XmlPullParser parser, Set<String> wanted, String pkg) throws Exception {
        for (int n=0; n<150000 && !wanted.isEmpty(); ++n) {
            int event = parser.next();
            if (event == XmlPullParser.END_DOCUMENT) break;
            if (event != XmlPullParser.START_TAG || !"item".equals(parser.getName())) continue;
            String name = parser.getAttributeValue(null,"component");
            if (name == null || name.length()>1024) continue;
            if (name.startsWith("ComponentInfo{") && name.endsWith("}"))
                name = name.substring(14,name.length()-1);
            ComponentName key = ComponentName.unflattenFromString(name);
            if (key == null || !wanted.contains(name=key.flattenToString())) continue;
            String icon = parser.getAttributeValue(null,"drawable");
            if (icon == null || icon.length()>160) continue;
            if (icon.startsWith("@drawable/")) icon = icon.substring(10);
            if (!DRAWABLE.matcher(icon).matches()) continue;
            int id = resources.getIdentifier(icon, "drawable", pkg);
            if (id!=0 && pkg.equals(resources.getResourcePackageName(id))) {
                ids.put(name, id);
                wanted.remove(name);
            }
        }
    }
    boolean covers(String component) { return ids.containsKey(component); }
    Drawable drawable(String component) {
        Integer id = ids.get(component);
        if (id==null) return null;
        try { return resources.getDrawable(id, null); }
        catch (RuntimeException e) { return null; }
    }
    private static List<ResolveInfo> apps(PackageManager pm) {
        return pm.queryIntentActivities(new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER),0);
    }
    private static void apply(Home h, String key) {
        h.prefs.edit().putString(KEY, key).remove(ThemeChoice.ICONS).apply();
        h.scan();
        h.close();
    }
    static void open(Home h) {
        StyleSheet page = new StyleSheet(h, "Icon Packs");
        String current = h.prefs.getString(KEY,"");
        boolean optional = !ThemeChoice.selected(h.prefs).isEmpty();
        page.row("GlassyAss", "Use your existing icons", !optional && current.isEmpty(), () -> apply(h,""));
        page.row("Optional themes & icons", "Icon sets, styles and wallpapers", optional, () -> ThemePicker.open(h));
        page.section("Installed packs");
        page.note("Install an Android icon pack, then return here. Individual icon choices take priority. Unmatched apps keep their existing icons.");
        android.widget.TextView status = page.text("Finding packs…",14,page.colors[3]);
        page.list.addView(status);
        page.show();
        h.icons.execute(() -> {
            PackageManager pm = h.getPackageManager();
            Map<String,String> packs = new TreeMap<>();
            try {
                for (String action : ACTIONS) {
                    for (ResolveInfo r : pm.queryIntentActivities(new Intent(action),0)) {
                        ApplicationInfo info = r.activityInfo.applicationInfo;
                        packs.put(info.packageName, info.loadLabel(pm).toString());
                    }
                }
                // Some packs ship only a launcher entry and a compiled filter.
                for (ResolveInfo r : apps(pm)) {
                    ApplicationInfo a = r.activityInfo.applicationInfo;
                    if (packs.containsKey(a.packageName) || (a.flags & ApplicationInfo.FLAG_SYSTEM)!=0) continue;
                    try {
                        Resources res = pm.getResourcesForApplication(a);
                        if (res.getIdentifier("appfilter","xml",a.packageName)!=0)
                            packs.put(a.packageName,a.loadLabel(pm).toString());
                    } catch (PackageManager.NameNotFoundException | RuntimeException ignored) {}
                }
            } catch (RuntimeException ignored) {}
            h.ui.post(() -> {
                if (!page.shell.isAttachedToWindow()) return;
                if (packs.isEmpty()) status.setText("No compatible packs found.");
                else page.list.removeView(status);
                packs.forEach((pkg,title) -> page.row(title,pkg,!optional && current.equals(pkg),() -> {
                    status.setText("Checking matches…");
                    if (status.getParent()==null) page.list.addView(status);
                    h.icons.execute(() -> {
                        InstalledIcons pack = new InstalledIcons(pm,pkg,apps(pm));
                        h.ui.post(() -> {
                            if (!page.shell.isAttachedToWindow()) return;
                            int count=pack.ids.size();
                            if (count==0) {
                                status.setText("No matching icons in "+title+".");
                                h.slots.message("No matching icons in "+title);
                                return;
                            }
                            StyleSheet preview=new StyleSheet(h,title);
                            preview.note(count+" matching app icons. Custom images are preserved.");
                            preview.row("Apply pack",null,false,() -> apply(h,pkg));
                            preview.row("Other packs",null,false,() -> open(h));
                            preview.show();
                        });
                    });
                }));
            });
        });
    }
}
