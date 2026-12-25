// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.io.*;
import java.net.URL;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import javax.net.ssl.HttpsURLConnection;

/** The feed selects a revision, never an arbitrary download URL. */
final class UpdateFeed {
    static final String ROOT = "https://github.com/novesce/GlassyAss/releases/";
    static final String LATEST = ROOT + "latest/download/update.json";
    final String commit, sha256;
    final int version, size;

    UpdateFeed(String commit, int version, String sha256, int size) throws IOException {
        if (!commit.matches("[0-9a-f]{40}") || !sha256.matches("[0-9a-f]{64}")
                || version < 10000 || version > 2100000000 || size <= 0 || size > 32 * 1024 * 1024)
            throw new IOException("Invalid release");
        this.commit = commit;
        this.version = version;
        this.sha256 = sha256;
        this.size = size;
    }

    String url() {
        return ROOT + "download/commit-" + commit + "/GlassyAss.apk";
    }

    static MessageDigest digest() {
        try { return MessageDigest.getInstance("SHA-256"); }
        catch (NoSuchAlgorithmException e) { throw new AssertionError(e); }
    }

    static String hex(byte[] bytes) {
        StringBuilder s = new StringBuilder(bytes.length * 2);
        for (byte b : bytes)
            s.append(Character.forDigit((b >> 4) & 15, 16)).append(Character.forDigit(b & 15, 16));
        return s.toString();
    }

    static boolean allowed(URL url) {
        String host = url.getHost();
        return "https".equals(url.getProtocol()) && url.getUserInfo() == null
            && (url.getPort() == -1 || url.getPort() == 443)
            && ("github.com".equals(host) || "release-assets.githubusercontent.com".equals(host)
                || "objects.githubusercontent.com".equals(host));
    }

    static void fetch(String address, OutputStream out, int limit) throws IOException {
        URL url = new URL(address);
        for (int hop = 0; hop < 6 && allowed(url); hop++) {
            HttpsURLConnection http = (HttpsURLConnection) url.openConnection();
            try {
                http.setInstanceFollowRedirects(false);
                http.setUseCaches(false);
                http.setConnectTimeout(10000);
                http.setReadTimeout(15000);
                http.setRequestProperty("User-Agent", "GlassyAss-Android");
                http.setRequestProperty("Accept-Encoding", "identity");
                int code = http.getResponseCode();
                if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
                    String to = http.getHeaderField("Location");
                    if (to == null) break;
                    url = new URL(url, to);
                    continue;
                }
                if (code != 200 || http.getContentLengthLong() > limit)
                    throw new IOException("Release unavailable");
                try (InputStream in = http.getInputStream()) { copy(in, out, limit); }
                return;
            } finally {
                http.disconnect();
            }
        }
        throw new IOException("Unexpected release redirect");
    }

    static int copy(InputStream in, OutputStream out, int limit) throws IOException {
        byte[] buffer = new byte[32768];
        int length = 0;
        for (int n; (n = in.read(buffer)) != -1; ) {
            if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
            if (n > limit - length) throw new IOException("Oversized response");
            out.write(buffer, 0, n);
            length += n;
        }
        return length;
    }

    boolean matches(File apk) throws IOException {
        if (apk.length() != size) return false;
        MessageDigest hash = digest();
        byte[] buffer = new byte[32768];
        try (InputStream in = new FileInputStream(apk)) {
            for (int n; (n = in.read(buffer)) != -1; )
                hash.update(buffer, 0, n);
        }
        return sha256.equals(hex(hash.digest()));
    }
}
