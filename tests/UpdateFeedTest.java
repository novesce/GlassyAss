// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.io.*;
import java.net.URL;
import java.nio.file.Files;

public final class UpdateFeedTest {
    private interface Test { void run() throws IOException; }
    private static void reject(Test test) throws IOException {
        try { test.run(); } catch (IOException expected) { return; }
        throw new AssertionError("Bad metadata accepted");
    }

    public static void main(String[] args) throws IOException {
        String commit = "0123456789abcdef0123456789abcdef01234567";
        byte[] bytes = {1, 2, 3};
        String hash = UpdateFeed.hex(UpdateFeed.digest().digest(bytes));
        UpdateFeed feed = new UpdateFeed(commit, 10015, hash, bytes.length);
        assert feed.url().endsWith("/download/commit-" + commit + "/GlassyAss.apk");
        assert UpdateFeed.allowed(new URL(feed.url()));
        assert UpdateFeed.allowed(new URL("https://release-assets.githubusercontent.com/path"));
        for (String bad : new String[]{"http://github.com/", "https://github.com.example.net/",
                "https://github.com:444/", "https://other@github.com/", "file:///tmp/no"})
            assert !UpdateFeed.allowed(new URL(bad));
        reject(() -> new UpdateFeed("../" + commit, 10015, hash, 3));
        reject(() -> new UpdateFeed(commit, 1, hash, 3));
        reject(() -> new UpdateFeed(commit, 10015, "bad", 3));
        reject(() -> new UpdateFeed(commit, 10015, hash, 0));
        reject(() -> new UpdateFeed(commit, 10015, hash, Integer.MAX_VALUE));
        reject(() -> UpdateFeed.copy(new ByteArrayInputStream(bytes), new ByteArrayOutputStream(), 2));
        File file = File.createTempFile("update-", ".apk");
        try {
            assert !feed.matches(file);
            Files.write(file.toPath(), bytes);
            assert feed.matches(file);
            bytes[0] ^= 1;
            Files.write(file.toPath(), bytes);
            assert !feed.matches(file);
        } finally { Files.deleteIfExists(file.toPath()); }
        System.out.println("Update URL, bounds and integrity checks passed");
    }
}
