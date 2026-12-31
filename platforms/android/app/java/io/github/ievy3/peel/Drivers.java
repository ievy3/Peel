// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.content.Context;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.util.Log;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;
import java.util.zip.ZipInputStream;
import org.json.JSONException;
import org.json.JSONObject;

/** GPU drivers for Vulkan that the player installed from a file. host/driver.cpp opens the chosen one. */
class Drivers {
    /** Why a file was refused, as a string resource. */
    static class Refused extends Exception {
        final int why;
        Refused(int why) { this.why = why; }
    }
    private static final long MOST = 256L << 20;
    private final File dir;

    Drivers(Context c) { dir = new File(c.getFilesDir(), "driver"); }

    /** Replacing the driver works on Qualcomm's Adreno only. */
    static boolean possible() {
        return Arrays.asList(Build.SUPPORTED_64_BIT_ABIS).contains("arm64-v8a") && new File("/dev/kgsl-3d0").exists();
    }

    List<String> names() {
        List<String> found = new ArrayList<>();
        File[] all = dir.listFiles();
        if (all != null) for (File f : all) if (new File(f, "library").isFile()) found.add(f.getName());
        found.sort(null);
        return found;
    }

    private static String read(File f) {
        try { return new String(Files.readAllBytes(f.toPath())).trim(); } catch (IOException e) { return ""; }
    }

    /** The chosen driver, "" for the system's. */
    String current() {
        String name = read(new File(dir, "current"));
        return names().contains(name) ? name : "";
    }

    void choose(String name) throws IOException {
        File mark = new File(dir, "current");
        if (name.isEmpty()) mark.delete();
        else Files.write(mark.toPath(), name.getBytes());
    }

    String title(String name) {
        String t = read(new File(new File(dir, name), "title"));
        return t.isEmpty() ? name : t;
    }

    void remove(String name) throws IOException {
        if (current().equals(name)) choose("");
        clear(new File(dir, name));
    }

    /** A driver whose last game never showed a picture is not used again by itself. Returns its title or null. */
    String dropFailed() {
        File trying = new File(dir, "trying");
        if (!trying.exists()) return null;
        String name = read(trying);
        trying.delete();
        if (name.isEmpty() || !name.equals(current())) return null;
        new File(dir, "current").delete();
        return title(name);
    }

    private static void clear(File f) {
        File[] all = f.listFiles();
        if (all != null) for (File x : all) x.delete(); // a driver's folder has files only
        f.delete();
    }

    private static String title(JSONObject meta) {
        String title = meta.optString("name").trim(), version = meta.optString("driverVersion").trim();
        if (title.isEmpty()) title = meta.optString("libraryName");
        if (!version.isEmpty() && !title.contains(version)) title += " " + version;
        title = title.replaceAll("\\s+", " ");
        return title.length() > 60 ? title.substring(0, 60) : title;
    }

    private static String folder(String title) {
        String name = title.replaceAll("[^A-Za-z0-9._-]+", "_").replaceAll("^[._]+", "");
        return name.isEmpty() ? "driver" : name;
    }

    /** Driver packages in Download and Peel/drivers that are not installed yet, by title. */
    Map<String, File> waiting() {
        Map<String, File> found = new TreeMap<>();
        List<String> have = names();
        File card = Environment.getExternalStorageDirectory();
        for (File d : new File[] {new File(card, "Peel/drivers"), Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS)}) {
            File[] all = d.listFiles((x, n) -> n.toLowerCase(java.util.Locale.ROOT).endsWith(".zip"));
            if (all != null) for (File f : all) {
                if (f.length() > MOST) continue;
                try (ZipFile zip = new ZipFile(f, java.nio.charset.StandardCharsets.ISO_8859_1)) {
                    ZipEntry e = zip.getEntry("meta.json");
                    if (e == null || e.getSize() > 65536) continue;
                    byte[] b = new byte[65536];
                    int size = 0;
                    try (InputStream in = zip.getInputStream(e)) {
                        for (int n; size < b.length && (n = in.read(b, size, b.length - size)) > 0; ) size += n;
                    }
                    JSONObject meta = new JSONObject(new String(b, 0, size));
                    if (meta.optString("libraryName").isEmpty()) continue;
                    String title = title(meta);
                    if (!have.contains(folder(title))) found.putIfAbsent(title, f);
                } catch (IOException | JSONException | RuntimeException e) { Log.i("Peel", "Not a driver package: " + f, e); }
            }
        }
        return found;
    }

    /** Unpacks a driver package: a ZIP with the libraries and meta.json. Returns its folder name. */
    String install(Context c, Uri from) throws IOException, Refused {
        File fresh = new File(dir, ".new");
        clear(fresh);
        if (!fresh.mkdirs()) throw new IOException("no folder");
        try {
            JSONObject meta = null;
            long total = 0;
            try (InputStream in = c.getContentResolver().openInputStream(from)) {
                if (in == null) throw new IOException("not readable");
                // No name fails in this character set. The names that count are ASCII.
                ZipInputStream zip = new ZipInputStream(in, java.nio.charset.StandardCharsets.ISO_8859_1);
                byte[] b = new byte[65536];
                for (ZipEntry e; (e = zip.getNextEntry()) != null; ) {
                    // The last part of the name only, so nothing lands outside the folder.
                    String name = e.getName().substring(e.getName().replace('\\', '/').lastIndexOf('/') + 1);
                    if (e.isDirectory() || name.isEmpty() || name.startsWith(".")) continue;
                    boolean info = name.equals("meta.json");
                    if (!info && !name.endsWith(".so")) continue;
                    try (OutputStream out = info ? new ByteArrayOutputStream() : Files.newOutputStream(new File(fresh, name).toPath())) {
                        for (int n; (n = zip.read(b)) > 0; ) {
                            if ((total += n) > MOST || info && ((ByteArrayOutputStream) out).size() > 65536) throw new Refused(R.string.driver_bad);
                            out.write(b, 0, n);
                        }
                        if (info) meta = new JSONObject(out.toString());
                    }
                }
            } catch (JSONException | IllegalArgumentException e) { throw new Refused(R.string.driver_bad); }
            if (meta == null) throw new Refused(R.string.driver_bad);
            String library = meta.optString("libraryName");
            if (library.isEmpty() || library.contains("/") || library.indexOf(0) >= 0 || !arm64(new File(fresh, library))) throw new Refused(R.string.driver_bad);
            if (meta.optInt("minApi", 0) > Build.VERSION.SDK_INT) throw new Refused(R.string.driver_android);
            String title = title(meta), name = folder(title);
            Files.write(new File(fresh, "title").toPath(), title.getBytes());
            Files.write(new File(fresh, "library").toPath(), library.getBytes());
            for (File f : fresh.listFiles()) f.setReadOnly(); // Android refuses to load what the app could still change
            File place = new File(dir, name);
            clear(place);
            if (!fresh.renameTo(place)) throw new IOException("rename");
            return name;
        } finally { clear(fresh); }
    }

    private static boolean arm64(File f) throws IOException {
        byte[] h = new byte[20];
        try (InputStream in = Files.newInputStream(f.toPath())) { if (in.read(h) != h.length) return false; }
        catch (java.nio.file.NoSuchFileException e) { return false; }
        return h[0] == 0x7f && h[1] == 'E' && h[2] == 'L' && h[3] == 'F' && h[4] == 2 && (h[18] & 255) == 183;
    }
}
