// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.util.HashMap;
import java.util.Map;

/** Run with -ea, android.jar and the compiled launcher on the host classpath. */
public final class AppIconTest {
    public static void main(String[] args) {
        Map<String, String> choices = new HashMap<>();
        String settings = "org.glassyass.launcher/HomeSettings", gallery = "org.glassyass.launcher/Gallery";
        String original = "launcher_settings_icon";
        choices.put("icon." + settings, "camera_icon");
        assert Artwork.chosenIcon(choices, settings, original, true).equals("camera_icon");
        assert Artwork.chosenIcon(choices, gallery, "photos_icon", true).equals("photos_icon");
        assert Artwork.chosenIcon(choices, settings, original, false).equals(original);
        // The bundled-pack selector was retired. A stale preference must
        // never override the active user's per-component choice.
        choices.put("ws." + settings, "ws:shotwell");
        assert Artwork.chosenIcon(choices, settings, original, true).equals("camera_icon");
        assert Artwork.chosenIcon(choices, settings, original, false).equals(original);
        String image = "icon-123456.png";
        choices.put("icon." + settings, image);
        assert Artwork.chosenIcon(choices, settings, original, false).equals(image);
        assert Artwork.chosenIcon(choices, settings, original, true).equals(image);
        assert Artwork.chosenIcon(choices, gallery, original, false).equals(original);
        assert !Artwork.personal("icon-../../name.png");
        assert !Artwork.personal("icon-image.png.old");
        choices.clear();
        assert Artwork.chosenIcon(choices, settings, original, true).equals(original);
        System.out.println("Individual shortcut and app icon selection passed.");
    }
}
