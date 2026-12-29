// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.HashSet;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import org.json.JSONTokener;

/** Immutable, reusable compiled model from the optional icon pack. */
final class IconPreset {
    final String name;
    final int id;
    private final int letters, ink;
    private final int[] model;

    // The caller owns the stream (it may be an open ZIP entry).
    static IconPreset[] parse(InputStream json) throws IOException {
        ByteArrayOutputStream data = new ByteArrayOutputStream();
        byte[] buffer = new byte[8192];
        for (int n; (n = json.read(buffer)) != -1;) {
            if (n == 0 || data.size() + n > 512 * 1024)
                throw new IOException("Invalid icon preset stream size");
            data.write(buffer, 0, n);
        }
        String text = StandardCharsets.UTF_8.newDecoder()
                .decode(ByteBuffer.wrap(data.toByteArray())).toString();
        try {
            JSONTokener in = new JSONTokener(text);
            JSONArray list = new JSONArray(in);
            if (in.nextClean() != 0 || list.length() > 512)
                throw new IOException("Invalid icon preset list");
            IconPreset[] result = new IconPreset[list.length()];
            HashSet<Integer> ids = new HashSet<>();
            for (int i = 0; i < result.length; ++i) {
                IconPreset p = new IconPreset(list.getJSONObject(i));
                if (!ids.add(p.id)) throw new IOException("Duplicate icon preset " + p.id);
                result[i] = p;
            }
            return result;
        } catch (JSONException | StackOverflowError e) {
            throw new IOException("Malformed icon preset JSON", e);
        }
    }

    private static int integer(JSONObject o, String key) throws JSONException {
        Object value = o.get(key);
        if (!(value instanceof Number) || ((Number) value).doubleValue() != ((Number) value).intValue())
            throw new JSONException("Invalid integer " + key);
        return ((Number) value).intValue();
    }

    private static int fraction(JSONObject o, String key, int min, int max) throws JSONException {
        Object value = o.get(key);
        double n = value instanceof Number ? ((Number) value).doubleValue() : Double.NaN;
        if (!(n >= min && n <= max)) throw new JSONException("Invalid " + key);
        return (int) Math.round(n * 1000);
    }

    private static int unit(JSONObject o, String key) throws JSONException {
        return fraction(o, key, 0, 1);
    }

    private static int scale(JSONObject o) throws JSONException {
        int value = fraction(o, "scale", 0, 4);
        if (value < 10) throw new JSONException("Invalid scale");
        return value;
    }

    private static int choice(JSONObject o, String key, String... choices) throws JSONException {
        Object value = o.get(key);
        for (int i = 0; i < choices.length; ++i)
            if (choices[i].equals(value)) return i;
        throw new JSONException("Unknown " + key + " " + value);
    }

    private static int app(JSONObject paint) throws JSONException {
        return choice(paint, "colorType", "FIXED_COLOR", "APP_COLOR");
    }

    private IconPreset(JSONObject o) throws JSONException {
        id = integer(o, "id");
        Object title = o.get("name");
        if (!(title instanceof String) || ((String) title).trim().isEmpty())
            throw new JSONException("Invalid icon preset name");
        name = (String) title;
        JSONObject b = o.getJSONObject("background"), f = o.getJSONObject("foreground");
        JSONObject bg = b.getJSONObject("fill"), fg = f.getJSONObject("fill");
        letters = "TEXTURE".equals(o.getString("style")) ? integer(f,"maxLetters") : 0;
        ink = integer(fg,"color1");
        JSONObject stroke = b.getJSONObject("stroke"), shadow = b.getJSONObject("shadow");
        JSONObject inner = b.has("innerShadow") ? b.getJSONObject("innerShadow") : null;
        JSONObject trail = f.has("longShadow") ? f.getJSONObject("longShadow") : null;
        JSONObject light = o.getJSONObject("ambient"), gloss = o.getJSONObject("glossyLight");
        JSONObject overlay = o.getJSONObject("overlay");
        String texture = overlay.getString("texture");
        if (!texture.matches("T([1-9]|1[0-5])")) throw new JSONException("Invalid texture");

        // Same order and units as struct icon_preset. The supplied models have
        // no active color2, foreground outline or foreground drop shadow.
        model = new int[] {
            choice(o, "style", "SIMPLE", "ADAPTIVE", "NON_ADAPTIVE", "TEXTURE"),
            choice(b, "shape", "IOS", "OVAL", "SAMSUNG", "SQUARE"),
            unit(b, "radius"), integer(b, "rotate"), scale(b),
            integer(o, "rotateHorizontally"), integer(o, "rotateVertically"),
            integer(bg, "color1"), app(bg), unit(bg, "opacity"),
            integer(fg, "color1"), app(fg), unit(fg, "opacity"),
            integer(stroke, "color1"), app(stroke), unit(stroke, "opacity"),
            unit(b, "strokeWidth"), scale(f), fraction(f, "offsetX", -2, 2),
            fraction(f, "offsetY", -2, 2), integer(f, "rotate"),
            integer(shadow, "color"), unit(shadow, "opacity"), unit(shadow, "radius"),
            fraction(shadow, "offsetX", -2, 2), fraction(shadow, "offsetY", -2, 2),
            inner == null ? 0 : integer(inner, "color"),
            inner == null ? 0 : unit(inner, "opacity"),
            inner == null ? 0 : unit(inner, "radius"),
            inner == null ? 0 : fraction(inner, "offsetX", -2, 2),
            inner == null ? 0 : fraction(inner, "offsetY", -2, 2),
            trail == null ? 0 : integer(trail, "color"),
            trail == null ? 0 : unit(trail, "opacity"),
            trail == null ? 0 : unit(trail, "radius"),
            trail == null ? 0 : integer(trail, "angle"),
            choice(light, "type", "RADIO", "LINEAR"), integer(light, "angle"),
            unit(light, "intensity"), unit(light, "radius"),
            integer(gloss, "angle"), unit(gloss, "intensity"),
            fraction(gloss, "radius", -1, 1),
            Integer.parseInt(texture.substring(1)), integer(overlay, "color"),
            unit(overlay, "opacity"), integer(overlay, "rotation"), scale(overlay)
        };
    }

    // Loading is deferred so a pack can be inspected independently of rendering.
    private static final class Library {
        static { System.loadLibrary("glassyass"); }
        static void load() {}
    }

    void apply(Bitmap tile, String label) {
        if (tile == null || tile.isRecycled() || !tile.isMutable()
                || tile.getConfig() != Bitmap.Config.ARGB_8888
                || (tile.hasAlpha() && !tile.isPremultiplied()))
            throw new IllegalArgumentException("Expected mutable premultiplied ARGB_8888");
        Library.load();
        if (!tile.hasAlpha()) tile.setHasAlpha(true);
        if (!render(tile, model)) throw new IllegalStateException("Unable to render icon preset");
        // Textual is the sole text-based style. Android shapes complex scripts.
        if (letters > 0) {
            if (label == null || label.trim().isEmpty()) label = "App";
            int end = label.offsetByCodePoints(0, Math.min(letters,label.codePointCount(0,label.length())));
            Paint text = new Paint(Paint.ANTI_ALIAS_FLAG);
            text.setTextAlign(Paint.Align.CENTER);
            text.setTypeface(Typeface.DEFAULT_BOLD);
            text.setTextSize(tile.getHeight() * .28f);
            float width = text.measureText(label,0,end);
            float limit = tile.getWidth() * .76f;
            if (width > limit) text.setTextSize(text.getTextSize() * limit / width);
            text.setColor(ink);
            new Canvas(tile).drawText(label,0,end,tile.getWidth()*.5f,
                (tile.getHeight() - text.ascent() - text.descent())*.5f,text);
        }
    }

    private static native boolean render(Bitmap tile, int[] model);
}
