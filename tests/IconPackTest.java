// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.io.*;
import java.net.URL;
import java.nio.file.Files;
import java.util.zip.*;

/** Public CI uses only synthetic archives. Optional local arguments verify the real archive. */
public final class IconPackTest {
    private static void reject(File root, byte[] bytes) throws IOException {
        try {
            IconPack.install(new ByteArrayInputStream(bytes), root, root);
            throw new AssertionError("Accepted a bad archive");
        } catch (IOException expected) {
            assert !new File(root, "icons-staging").exists();
            assert !new File(root, "icons-download.tmp").exists();
        }
    }

    private static void image(ZipOutputStream out, String name, int size) throws IOException {
        out.putNextEntry(new ZipEntry(name));
        out.write(new byte[size]);
        out.closeEntry();
    }

    public static void main(String[] args) throws IOException {
        assert UpdateFeed.allowed(new URL(IconPack.URL));
        File root = Files.createTempDirectory("glassyass-icons").toFile();
        File active = IconPack.directory(root);
        reject(root, new byte[]{1, 2});
        assert !active.exists() && !IconPack.ready(root);
        Files.createDirectory(active.toPath());
        File sentinel = new File(active, "clock_bg.png");
        Files.write(sentinel.toPath(), new byte[]{42});
        for (int test = 0; test < 5; test++) {
            ByteArrayOutputStream data = new ByteArrayOutputStream();
            try (ZipOutputStream out = new ZipOutputStream(data)) {
                image(out, "assets/local/clock_bg.png", 32);
                if (test == 1) image(out, "assets/local/hour.png", 262145);
                if (test == 2) image(out, "res/drawable-xhdpi-v4/clock_bg.png", 2);
                if (test == 3) image(out, "assets/local/../escape", 1);
                if (test == 4) {
                    for (int i = 0; i < 60; i++) {
                        String id = "" + (char) ('a' + i / 26) + (char) ('a' + i % 26);
                        image(out, "assets/local/" + id + "_background.webp", 8);
                    }
                }
            }
            reject(root, data.toByteArray());
            assert Files.readAllBytes(sentinel.toPath())[0] == 42;
            assert !new File(root, "escape").exists();
        }
        sentinel.delete();
        active.delete();
        for (String file : args) {
            try (InputStream in = new FileInputStream(file)) {
                IconPack.install(in, root, root);
            }
            assert IconPack.ready(root);
            assert active.list().length == 61;
            assert sentinel.length() > 0;
            assert new File(active, "settings_icon_foreground.webp").isFile();
            for (File f : active.listFiles()) f.delete();
            active.delete();
        }
        Files.delete(root.toPath());
        System.out.println("Icon pack checks passed (" + args.length + " local archives)");
    }
}
