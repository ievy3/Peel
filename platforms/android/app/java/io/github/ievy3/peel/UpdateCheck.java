// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.content.Context;
import android.content.pm.PackageManager;
import android.os.ParcelFileDescriptor;
import android.system.Os;
import android.util.Log;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.List;
import java.util.concurrent.FutureTask;
import java.util.concurrent.TimeUnit;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/**
 * Looks for a newer APK among the releases on GitHub. It belongs to the process and its pipe: Android may
 * replace the Activity meanwhile. Every check ends with one line for Updates::message() in src/library.
 */
final class UpdateCheck {
    private static final String LIST = "https://api.github.com/repos/ievy3/Peel/releases?per_page=30";
    private static final String FILES = "https://github.com/ievy3/Peel/releases/download/";
    // The whole name, which also leaves out the debug, unsigned, x86_64 and source files.
    private static final Pattern NAME = Pattern.compile("Peel-Android-v(\\d{1,4}\\.\\d{1,4}\\.\\d{1,4}(?:-beta\\d{1,4})?)\\.apk");
    private static final Pattern VERSION = Pattern.compile("(\\d{1,4})\\.(\\d{1,4})\\.(\\d{1,4})(?:-beta(\\d{1,4}))?");
    private static final Pattern TAG = Pattern.compile("[A-Za-z0-9][A-Za-z0-9._-]{0,63}");
    private static final Pattern DIGEST = Pattern.compile("sha256:[0-9a-f]{64}");
    private static final int SECONDS = 25, LIMIT = 8 << 20;
    private static volatile String link;

    /** Another process may have asked: the library starts anew after each game. */
    static String link(File told) {
        if (link != null) return link;
        try {
            List<String> all = Files.readAllLines(told.toPath(), StandardCharsets.UTF_8);
            return all.size() > 1 ? all.get(1) : null;
        } catch (IOException e) { return null; }
    }

    static final class Answer {
        final String line, link;
        Answer(String line, String link) { this.line = line; this.link = link; }
    }

    /** told keeps the answer for Updates::resume(), and its link, until HostActivity starts the launcher again. */
    static void start(Context context, File told, ParcelFileDescriptor pipe) {
        final Context app = context.getApplicationContext();
        final FutureTask<Answer> ask = new FutureTask<>(() -> ask(app));
        final Runnable tell = () -> {
            Answer a = new Answer("error network", null);
            // Looking up the name has no time limit of its own.
            try { a = ask.get(SECONDS, TimeUnit.SECONDS); }
            catch (Exception e) { Log.w("Peel", "Update check", e); ask.cancel(true); }
            link = a.link;
            try {
                File part = new File(told.getPath() + ".new");
                Files.write(part.toPath(), (a.line + "\n" + (a.link == null ? "" : a.link + "\n")).getBytes(StandardCharsets.UTF_8));
                Files.move(part.toPath(), told.toPath(), StandardCopyOption.REPLACE_EXISTING);
            } catch (IOException e) { Log.w("Peel", e); }
            try (OutputStream out = new ParcelFileDescriptor.AutoCloseOutputStream(pipe)) {
                out.write((a.line + "\n").getBytes(StandardCharsets.UTF_8));
            } catch (IOException e) { Log.w("Peel", e); } // the library has gone
        };
        try {
            new Thread(ask, "update-ask").start();
            new Thread(tell, "update-tell").start();
        } catch (OutOfMemoryError e) { // no thread
            Log.w("Peel", e);
            try { pipe.close(); } catch (IOException x) { Log.w("Peel", x); }
        }
    }

    private static Answer ask(Context app) throws IOException, JSONException, PackageManager.NameNotFoundException {
        final String installed = app.getPackageManager().getPackageInfo(app.getPackageName(), 0).versionName;
        final String file = Os.getenv("PEEL_UPDATE_LIST"); // a saved list for tests, through debug.peel.env
        if (file != null) try (InputStream in = new FileInputStream(file)) { return answer(read(in), installed); }
        HttpURLConnection c = (HttpURLConnection) new URL(LIST).openConnection();
        try {
            c.setConnectTimeout(6000);
            c.setReadTimeout(15000);
            c.setUseCaches(false);
            c.setRequestProperty("User-Agent", "Peel");
            c.setRequestProperty("Accept", "application/vnd.github+json");
            final int code = c.getResponseCode();
            if (code == 403 || code == 429) return new Answer("error limit", null);
            if (code != 200) throw new IOException("GitHub answered " + code);
            try (InputStream in = c.getInputStream()) { return answer(read(in), installed); }
        } finally { c.disconnect(); }
    }

    private static String read(InputStream in) throws IOException {
        ByteArrayOutputStream all = new ByteArrayOutputStream();
        byte[] b = new byte[65536];
        for (int n; (n = in.read(b)) > 0; ) {
            all.write(b, 0, n);
            if (all.size() > LIMIT) throw new IOException("The list is too long");
            if (Thread.interrupted()) throw new IOException("Too late");
        }
        return new String(all.toByteArray(), StandardCharsets.UTF_8);
    }

    /** Major, minor, patch and beta in one number. A final version is above its betas. -1: not a version. */
    static long order(String version) {
        Matcher m = VERSION.matcher(version);
        if (!m.matches()) return -1;
        long n = 0;
        for (int i = 1; i <= 3; i++) n = n * 10000 + Integer.parseInt(m.group(i));
        return n * 10001 + (m.group(4) == null ? 10000 : Integer.parseInt(m.group(4)));
    }

    /** An APK may be beside the handhelds' files or in an older release, so the releases' own versions do not count. */
    static Answer answer(String list, String installed) throws JSONException {
        JSONArray releases = new JSONArray(list);
        String best = null, found = null, line = null;
        for (int i = 0; i < releases.length(); i++) {
            JSONObject r = releases.getJSONObject(i);
            String tag = r.optString("tag_name");
            JSONArray files = r.optJSONArray("assets");
            if (r.optBoolean("draft") || files == null || !TAG.matcher(tag).matches()) continue;
            for (int j = 0; j < files.length(); j++) {
                JSONObject f = files.getJSONObject(j);
                String name = f.optString("name"), digest = f.optString("digest");
                long size = f.optLong("size");
                Matcher m = NAME.matcher(name);
                if (!m.matches() || !f.optString("state").equals("uploaded") || size < 1 << 20 || size > 1 << 30) continue;
                if (best != null && order(m.group(1)) <= order(best)) continue;
                best = m.group(1);
                found = FILES + tag + "/" + name; // never an address out of the list
                line = "v" + best + " " + size + " " + (DIGEST.matcher(digest).matches() ? digest : "-");
            }
        }
        if (best == null) return new Answer("current -", null);
        // A build with a name of its own is not told about updates.
        if (order(installed) < 0 || order(best) <= order(installed)) return new Answer("current v" + best, null);
        return new Answer("available " + line, found);
    }
}
