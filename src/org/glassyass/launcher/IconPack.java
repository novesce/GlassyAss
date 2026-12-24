// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.security.MessageDigest;
import java.util.*;
import java.util.regex.Pattern;
import java.util.zip.*;

/** Offline, image-only import. Do not install the archive or load any code or resources from it. */
final class IconPack {
    private static final int FILES = 61, MAX_IMAGE = 256 * 1024, MAX_ARCHIVE = 112 * 1024 * 1024;
    private static final Pattern IMAGE = Pattern.compile(
        "(?:assets/local/|res/mipmap-xxxhdpi-v4/|res/drawable-xhdpi-v4/)"
        + "([a-z_]{1,48}_(?:foreground|background)\\.webp|(?:clock_bg|hour|minute|second)\\.png)");
    // Digest of the sorted image set, independent of ZIP metadata, launcher version and APK signature.
    private static final String EXPECTED = "b545ba671ff46b12ec839ca94e4975cffd5197301dd8d5faa98d7b63370b49dd";

    static File directory(File files) {
        return new File(files, "local-icons-v1");
    }

    private static void clean(File dir) throws IOException {
        File[] files = dir.listFiles();
        if (files != null)
            for (File f : files) Files.delete(f.toPath());
        Files.deleteIfExists(dir.toPath());
    }

    static synchronized void remove(File files) throws IOException {
        File dir = directory(files), tmp = new File(files, "icons-staging");
        clean(tmp);
        Files.move(dir.toPath(), tmp.toPath(), StandardCopyOption.ATOMIC_MOVE);
        clean(tmp);
    }

    static synchronized void install(InputStream source, File files, File cache) throws IOException {
        if (source == null) throw new IOException("Missing file");
        File dir = directory(files), tmp = new File(files, "icons-staging");
        clean(tmp);
        File archive = new File(cache, "icons-import.tmp");
        try {
            byte[] buffer = new byte[32768];
            try (OutputStream out = new FileOutputStream(archive)) {
                int remaining = MAX_ARCHIVE;
                for (int n; (n = source.read(buffer)) != -1;) {
                    if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
                    if ((remaining -= n) < 0) throw new IOException("Archive too large");
                    out.write(buffer, 0, n);
                }
            }
            if (!tmp.mkdir()) throw new IOException("Cannot create staging directory");
            try (ZipFile zip = new ZipFile(archive)) {
                extract(zip, tmp, buffer);
            }
            if (!dir.exists()) Files.move(tmp.toPath(), dir.toPath(), StandardCopyOption.ATOMIC_MOVE);
        } finally {
            archive.delete();
            clean(tmp);
        }
    }

    private static void extract(ZipFile zip, File dest, byte[] buffer) throws IOException {
        TreeMap<String, ZipEntry> icons = new TreeMap<>();
        Enumeration<? extends ZipEntry> entries = zip.entries();
        while (entries.hasMoreElements()) {
            ZipEntry entry = entries.nextElement();
            java.util.regex.Matcher m = IMAGE.matcher(entry.getName());
            if (!m.matches()) continue;
            if (entry.getSize() <= 0 || entry.getSize() > MAX_IMAGE || icons.size() >= FILES
                    || icons.put(m.group(1), entry) != null)
                throw new IOException("Invalid layer");
        }
        if (icons.size() != FILES) throw new IOException("Incomplete icon pack");
        MessageDigest digest = UpdateFeed.digest();
        for (Map.Entry<String, ZipEntry> layer : icons.entrySet()) {
            if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
            String name = layer.getKey();
            int size = (int) layer.getValue().getSize();
            digest.update(name.getBytes(StandardCharsets.US_ASCII));
            digest.update((byte) 0);
            for (int shift = 24; shift >= 0; shift -= 8) digest.update((byte) (size >>> shift));
            try (InputStream in = zip.getInputStream(layer.getValue());
                 OutputStream out = new FileOutputStream(new File(dest, name))) {
                for (int n; (n = in.read(buffer)) != -1;) {
                    if ((size -= n) < 0) throw new IOException("Layer too large");
                    digest.update(buffer, 0, n);
                    out.write(buffer, 0, n);
                }
                if (size != 0) throw new EOFException();
            }
        }
        if (!EXPECTED.equals(UpdateFeed.hex(digest.digest())))
            throw new IOException("Unknown icon pack");
    }
}
