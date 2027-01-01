// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.content.Context;
import android.os.Environment;
import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;

/**
 * The folders that the library reads besides roms/3ds: one full path on each line of Peel/game-folders.txt.
 * src/library/game-folders.h reads them. They outlive the app, as the settings of the games do.
 */
class GameFolders {
    /** What came of the last reading: "card state count path" for the roms/3ds of a card, "own state count path" for the others. */
    static volatile String report = "";
    /** Changed since the library was read. */
    static boolean changed;

    private final File list;
    GameFolders(File list) { this.list = list; }

    List<String> all() {
        try { return read(); } catch (IOException e) { return new ArrayList<>(); }
    }

    /** Fails when there is a list that cannot be read, so that no change replaces it. */
    private List<String> read() throws IOException {
        List<String> found = new ArrayList<>();
        try {
            for (String s : new String(Files.readAllBytes(list.toPath()), StandardCharsets.UTF_8).split("\r?\n"))
                if (s.startsWith("/") && !found.contains(s)) found.add(s);
        } catch (java.nio.file.NoSuchFileException e) { /* none yet */ }
        return found;
    }

    private void save(List<String> all) throws IOException {
        File part = new File(list.getPath() + ".new");
        StringBuilder s = new StringBuilder();
        for (String one : all) s.append(one).append('\n');
        Files.write(part.toPath(), s.toString().getBytes(StandardCharsets.UTF_8));
        Files.move(part.toPath(), list.toPath(), StandardCopyOption.REPLACE_EXISTING);
        changed = true;
    }

    static boolean inside(String path, String folder) { return path.equals(folder) || path.startsWith(folder + "/"); }

    /** False when the library reads this folder already. fixed: the roms/3ds of the cards. */
    boolean add(String path, List<String> fixed) throws IOException {
        List<String> all = read();
        for (String s : fixed) if (inside(path, s)) return false;
        for (String s : all) if (inside(path, s)) return false;
        all.add(path);
        save(all);
        return true;
    }

    void remove(String path) throws IOException {
        List<String> all = read();
        if (all.remove(path)) save(all);
    }

    /** State and number of files of a folder when the library was read, or null. */
    static String[] result(String path) {
        for (String line : report.split("\n")) {
            String[] w = line.split(" ", 4);
            if (w.length == 4 && w[3].equals(path)) return new String[] {w[1], w[2]};
        }
        return null;
    }

    /** roms on the first SD card that is there now, or null. */
    static String card(Context c) {
        for (File f : c.getExternalFilesDirs(null)) {
            int cut = f == null ? -1 : f.getPath().indexOf("/Android/");
            try { if (cut >= 0 && Environment.isExternalStorageRemovable(f)) return f.getPath().substring(0, cut) + "/roms"; }
            catch (IllegalArgumentException e) { /* just taken out */ }
        }
        return null;
    }

    /** Tells the library about that card, before each of its starts. */
    static void note(Context c, File run) throws IOException {
        File note = new File(run, "banana/sd2/roms");
        String card = card(c);
        if (card == null) note.delete();
        else Files.write(note.toPath(), (card + "\n").getBytes(StandardCharsets.UTF_8));
    }

    /** roms/3ds on this device and on the SD cards. The library always reads them. card: of card(), which it may not have seen yet. */
    static List<String> fixed(String internal, String card) {
        List<String> all = new ArrayList<>();
        all.add(internal + "/roms/3ds");
        if (card != null) all.add(card + "/3ds");
        for (String line : report.split("\n")) {
            String[] w = line.split(" ", 4);
            if (w.length == 4 && w[0].equals("card") && !all.contains(w[3])) all.add(w[3]);
        }
        return all;
    }

    static boolean game(String name) {
        String n = name.toLowerCase(java.util.Locale.ROOT);
        for (String e : new String[] {".3ds", ".cci", ".cxi", ".3dsx", ".zcci", ".cia"}) if (n.endsWith(e)) return !n.startsWith(".");
        return false;
    }
}
