// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.io.File;
import java.util.*;
import javax.xml.parsers.DocumentBuilderFactory;
import org.w3c.dom.*;

// Check the actual resource directories selected by the native language menu.
final class LanguageTest {
    private static Map<String,String> read(String qualifier) throws Exception {
        File source = new File("res/values" + qualifier + "/language.xml");
        var xml = DocumentBuilderFactory.newInstance().newDocumentBuilder().parse(source);
        NodeList entries = xml.getElementsByTagName("string");
        Map<String,String> keys = new LinkedHashMap<>();
        for (int i = 0; i < entries.getLength(); ++i) {
            Element e = (Element) entries.item(i);
            String label = e.getTextContent();
            assert !label.isBlank() : source;
            assert keys.put(e.getAttribute("name"), label) == null : source;
        }
        if (qualifier.isEmpty()) {
            var refs = xml.getElementsByTagName("item");
            assert keys.size() == refs.getLength();
            assert new HashSet<>(keys.values()).size() == keys.size();
            int pos = 0;
            for (String key : keys.keySet())
                assert refs.item(pos++).getTextContent().equals("@string/" + key);
        }
        return keys;
    }

    public static void main(String[] args) throws Exception {
        System.loadLibrary("glassyass");
        Map<String,String> english = read("");
        Set<String> tags = new HashSet<>();
        for (int i = 0; Language.tag(i) != null; i++) {
            String tag = Language.tag(i);
            assert tags.add(tag);
            if (i == 0) { assert tag.equals("en-US"); continue; }
            String code = Locale.forLanguageTag(tag).getLanguage();
            if (code.equals("id")) code = "in";
            if (code.equals("fil")) code = "b+fil";
            assert read("-" + code).keySet().equals(english.keySet()) : tag;
        }
        assert tags.size() == 21;
        System.out.printf("Verified %d locales with %d launcher labels each.%n", tags.size(), english.size());
    }
}
