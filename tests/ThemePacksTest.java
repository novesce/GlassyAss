// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.io.*;
import java.net.*;
import java.nio.file.*;
import java.security.cert.Certificate;
import java.util.*;
import java.util.zip.*;
import javax.net.ssl.HttpsURLConnection;

/** No live network or phone access. An optional directory exercises the exact release archives. */
public final class ThemePacksTest {
    private static File files, cache;
    private static String address;
    private static byte[] response;
    private static int requests;

    private static final class Reply extends HttpsURLConnection {
        Reply(URL url) { super(url); }
        public void connect() {}
        public void disconnect() {}
        public boolean usingProxy() { return false; }
        public int getResponseCode() { return 200; }
        public String getCipherSuite() { return null; }
        public Certificate[] getLocalCertificates() { return null; }
        public Certificate[] getServerCertificates() { return null; }
        public InputStream getInputStream() {
            assert address.equals(url.toString());
            requests++;
            return new ByteArrayInputStream(response);
        }
    }

    private interface Action { void run() throws IOException; }

    private static void reject(Action action) {
        try {
            action.run();
            throw new AssertionError("Unexpected success");
        } catch (IOException expected) {
            assert cache.list().length == 0;
        }
    }

    private static ThemePacks.Pack install(byte[] data) throws IOException {
        return ThemePacks.install(new ByteArrayInputStream(data), files, cache);
    }

    private static void exercise(Path dir, ThemePacks.Pack p) throws IOException {
        byte[] data = Files.readAllBytes(dir.resolve(p.id + ".zip"));
        assert data.length == p.bytes;
        assert install(data) == p && ThemePacks.installed(files, p.id) == p;
        assert p.file(files, "../escape") == null && p.file(files, null) == null;
        try (ZipFile zip = new ZipFile(dir.resolve(p.id + ".zip").toFile())) {
            assert zip.size() == p.assets.size();
            for (Map.Entry<String, String> a : p.assets.entrySet()) {
                File actual = p.file(files, a.getKey());
                try (InputStream in = zip.getInputStream(zip.getEntry(a.getValue()))) {
                    assert Arrays.equals(Files.readAllBytes(actual.toPath()), in.readAllBytes());
                }
            }
        }
        byte[] tampered = data.clone();
        tampered[data.length / 2] ^= 1;
        reject(() -> install(tampered));
        reject(() -> install(Arrays.copyOf(data, data.length - 1)));
        assert ThemePacks.installed(files, p.id) == p;
        String key = p.assets.keySet().iterator().next();
        Files.delete(p.file(files, key).toPath());
        assert p.file(files, key) == null && ThemePacks.installed(files, p.id) == null;

        address = p.url();
        response = tampered;
        reject(() -> ThemePacks.download(p.id, files, cache));
        assert ThemePacks.installed(files, p.id) == null;
        response = data;
        int before = requests;
        assert ThemePacks.download(p.id, files, cache) == p;
        assert ThemePacks.installed(files, p.id) == p;
        assert ThemePacks.download(p.id, files, cache) == p && requests == before + 1;
        assert cache.list().length == 0;
    }

    public static void main(String[] args) throws IOException {
        System.loadLibrary("themes");
        URL.setURLStreamHandlerFactory(protocol -> {
            if (!protocol.equals("https")) return null;
            return new URLStreamHandler() {
                protected URLConnection openConnection(URL u) { return new Reply(u); }
            };
        });
        Path tmp = Files.createTempDirectory("optional-packs-");
        files = Files.createDirectory(tmp.resolve("files")).toFile();
        cache = Files.createDirectory(tmp.resolve("cache")).toFile();
        Path original = Files.createDirectory(files.toPath().resolve("local-icons-v1")).resolve("clock_bg.png");
        Files.write(original, new byte[]{42});
        assert ThemePacks.catalog().size() == 18 && ThemePacks.find(null) == null;
        assert ThemePacks.find("reference") == null;
        reject(() -> ThemePacks.download("../", files, cache));
        reject(() -> ThemePacks.remove(files, "../"));
        reject(() -> ThemePacks.install(null, files, cache));
        reject(() -> install(new byte[1024 * 1024 + 1]));
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        try (ZipOutputStream out = new ZipOutputStream(bytes)) {
            out.putNextEntry(new ZipEntry("../escape"));
            out.write(42);
        }
        reject(() -> install(bytes.toByteArray()));
        Thread.currentThread().interrupt();
        reject(() -> install(new byte[]{1}));
        assert Thread.interrupted();
        assert files.list().length == 1;
        for (ThemePacks.Pack p : ThemePacks.catalog()) {
            assert p == ThemePacks.find(p.id) && ThemePacks.installed(files, p.id) == null;
            assert p.url().equals("https://github.com/novesce/GlassyAss-icons/releases/download/optional-v1/"
                                  + p.id + ".zip");
            assert UpdateFeed.allowed(new URL(p.url()));
            if (args.length > 0) exercise(Paths.get(args[0]), p);
        }
        for (ThemePacks.Pack p : ThemePacks.catalog()) {
            if (args.length > 0) assert ThemePacks.installed(files, p.id) == p;
            ThemePacks.remove(files, p.id);
            assert ThemePacks.installed(files, p.id) == null;
        }
        assert Files.readAllBytes(original)[0] == 42;
        Files.deleteIfExists(files.toPath().resolve("theme-packs-v1"));
        Files.delete(original);
        Files.delete(original.getParent());
        Files.delete(files.toPath());
        Files.delete(cache.toPath());
        Files.delete(tmp);
        System.out.println("Optional importer passed (" + (args.length > 0 ? ThemePacks.catalog().size() : 0) + " local packs)");
    }
}
