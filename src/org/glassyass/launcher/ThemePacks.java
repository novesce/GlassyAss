// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.io.*;
import java.nio.file.*;
import java.security.DigestOutputStream;
import java.security.MessageDigest;
import java.util.*;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

/** Opt-in artwork only. Installing a pack never selects it or changes launcher preferences. */
final class ThemePacks {
    private static final String ROOT =
        "https://github.com/novesce/GlassyAss-icons/releases/download/optional-v1/";
    private static final int MAX_ARCHIVE = 1024 * 1024;
    private static native String[] index();
    private static final List<Pack> CATALOG = readCatalog();

    static final class Pack {
        final String id, title, kind, sha256;
        final int bytes;
        final Map<String, String> assets;

        private Pack(String[] rows, int i) {
            id = rows[i++];
            title = rows[i++];
            kind = rows[i++];
            sha256 = rows[i++];
            bytes = Integer.parseInt(rows[i++]);
            int count = Integer.parseInt(rows[i++]);
            Map<String, String> keys = new LinkedHashMap<>();
            for (int j = 0; j < count; j++) {
                String key = rows[i++], filename = rows[i++];
                if (keys.put(key, filename) != null) throw new AssertionError("Duplicate theme key");
            }
            assets = Collections.unmodifiableMap(keys);
        }

        String url() {
            return ROOT + id + ".zip";
        }

        private File directory(File files) {
            return new File(files, "theme-packs-v1/" + id + "-" + sha256);
        }

        // The input is a logical catalog key. Never use a preference, URI or ZIP
        // entry name directly as a destination or lookup path.
        File file(File files, String key) {
            String name = assets.get(key);
            if (name == null) return null;
            File file = new File(directory(files), name);
            return file.isFile() && file.length() > 0 ? file : null;
        }
    }

    private static List<Pack> readCatalog() {
        String[] rows = index();
        List<Pack> packs = new ArrayList<>();
        for (int i = 0; i < rows.length;) {
            Pack pack = new Pack(rows, i);
            packs.add(pack);
            i += 6 + pack.assets.size() * 2;
        }
        return Collections.unmodifiableList(packs);
    }

    static List<Pack> catalog() {
        return CATALOG;
    }

    static Pack find(String id) {
        for (Pack p : CATALOG) if (p.id.equals(id)) return p;
        return null;
    }

    static Pack installed(File files, String id) {
        Pack pack = find(id);
        if (pack == null || !pack.directory(files).isDirectory()) return null;
        for (String key : pack.assets.keySet()) if (pack.file(files, key) == null) return null;
        return pack;
    }

    static Pack download(String id, File files, File cache) throws IOException {
        Pack pack = find(id);
        if (pack == null) throw new IOException("Unknown theme");
        if (installed(files, id) != null) return pack;
        return receive(pack, null, files, cache);
    }

    /** Import from a document chosen by the user. The caller owns the stream. */
    static Pack install(InputStream source, File files, File cache) throws IOException {
        if (source == null) throw new IOException("Missing theme file");
        return receive(null, source, files, cache);
    }

    private static Pack receive(Pack requested, InputStream source, File files, File cache)
            throws IOException {
        File archive = File.createTempFile("theme-", ".tmp", cache);
        try {
            MessageDigest hash = UpdateFeed.digest();
            try (OutputStream out = new DigestOutputStream(new FileOutputStream(archive), hash)) {
                if (requested == null) UpdateFeed.copy(source, out, MAX_ARCHIVE);
                else UpdateFeed.fetch(requested.url(), out, requested.bytes);
            }
            // Authenticate the entire archive before even asking the ZIP parser
            // to read its central directory. Local imports use the same pins.
            String digest = UpdateFeed.hex(hash.digest());
            for (Pack pack : CATALOG) {
                if ((requested == null || requested == pack) && archive.length() == pack.bytes
                        && digest.equals(pack.sha256)) {
                    publish(files, pack, archive);
                    return pack;
                }
            }
            throw new IOException("Unknown or incomplete theme archive");
        } finally {
            Files.deleteIfExists(archive.toPath());
        }
    }

    private static synchronized void publish(File files, Pack pack, File archive) throws IOException {
        if (installed(files, pack.id) != null) return;
        Path dest = pack.directory(files).toPath();
        Path parent = Files.createDirectories(dest.getParent());
        Path stage = Files.createTempDirectory(parent, ".install-");
        try {
            try (ZipFile zip = new ZipFile(archive)) {
                if (zip.size() != pack.assets.size()) throw new IOException("Incomplete theme");
                for (String name : pack.assets.values()) {
                    ZipEntry entry = zip.getEntry(name);
                    if (entry == null || entry.getSize() <= 0 || entry.getSize() > pack.bytes
                            || entry.getMethod() != ZipEntry.STORED)
                        throw new IOException("Invalid theme asset");
                    try (InputStream in = zip.getInputStream(entry);
                         OutputStream out = Files.newOutputStream(stage.resolve(name),
                             StandardOpenOption.CREATE_NEW, StandardOpenOption.WRITE)) {
                        if (UpdateFeed.copy(in, out, (int) entry.getSize()) != entry.getSize())
                            throw new EOFException();
                    }
                }
            }
            if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
            // The only possible existing directory for this pin is incomplete.
            // Other packs, old versions and the default icons all live elsewhere.
            clean(dest);
            Files.move(stage, dest, StandardCopyOption.ATOMIC_MOVE);
        } finally {
            clean(stage);
        }
    }

    static synchronized void remove(File files, String id) throws IOException {
        Pack pack = find(id);
        if (pack == null) throw new IOException("Unknown theme");
        clean(pack.directory(files).toPath());
    }

    private static void clean(Path dir) throws IOException {
        if (Files.isDirectory(dir, LinkOption.NOFOLLOW_LINKS)) {
            try (DirectoryStream<Path> children = Files.newDirectoryStream(dir)) {
                for (Path file : children) Files.deleteIfExists(file);
            }
        }
        Files.deleteIfExists(dir);
    }

    private ThemePacks() {}
}
