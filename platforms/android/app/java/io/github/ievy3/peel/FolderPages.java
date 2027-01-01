// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.content.Context;
import android.os.Build;
import android.os.Environment;
import android.os.storage.StorageManager;
import android.os.storage.StorageVolume;
import android.view.View;
import android.widget.Toast;
import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * The pages of ScreenSheet with the game folders, and the way to a new one. Android's own folder picker refuses
 * Download and the top of the storage, and the library needs a path and not a URI.
 */
class FolderPages {
    private static final int MOST = 500; // rows
    private final ScreenSheet sheet;
    private final GameFolders folders = new GameFolders(new File(Environment.getExternalStorageDirectory(), "Peel/game-folders.txt"));
    private final File internal = Environment.getExternalStorageDirectory();
    private final Map<String, String> volumes = new LinkedHashMap<>(); // path and name
    private boolean browsing;
    private File at; // null: the list of the volumes
    private String removing;

    FolderPages(ScreenSheet s) { sheet = s; }

    private String string(int id, Object... with) { return sheet.getContext().getString(id, with); }

    private void findVolumes() {
        volumes.clear();
        volumes.put(internal.getPath(), string(R.string.folder_internal));
        StorageManager m = sheet.getContext().getSystemService(StorageManager.class);
        List<File> found = new ArrayList<>();
        if (Build.VERSION.SDK_INT >= 30) for (StorageVolume v : m.getStorageVolumes()) found.add(v.getDirectory());
        for (File f : sheet.getContext().getExternalFilesDirs(null)) {
            int cut = f == null ? -1 : f.getPath().indexOf("/Android/");
            if (cut > 0) found.add(new File(f.getPath().substring(0, cut)));
        }
        for (File f : found) {
            if (f == null || volumes.containsKey(f.getPath())) continue;
            StorageVolume v = m.getStorageVolume(f);
            if (v != null && v.isPrimary()) continue;
            String name = v == null ? null : v.getDescription(sheet.getContext());
            volumes.put(f.getPath(), name == null ? f.getName() : name);
        }
    }

    private List<String> fixed() { return GameFolders.fixed(internal.getPath(), GameFolders.card(sheet.getContext())); }

    private String shown(String path) {
        for (Map.Entry<String, String> v : volumes.entrySet())
            if (GameFolders.inside(path, v.getKey())) return v.getValue() + path.substring(v.getKey().length());
        return path;
    }

    private String state(String path) {
        String[] r = GameFolders.result(path);
        if (r == null) return string(R.string.folder_new);
        switch (r[0]) {
            case "missing": return string(R.string.folder_missing);
            case "unread": return string(R.string.folder_unread);
            case "part": return string(R.string.folder_part, r[1]);
            default: return string(R.string.folder_count, r[1]);
        }
    }

    void open() { browsing = false; removing = null; findVolumes(); }

    /** One step back. False when this was the first page. */
    boolean back() {
        removing = null;
        if (!browsing) return false;
        if (at == null) browsing = false;
        else if (!volumes.containsKey(at.getPath())) at = at.getParentFile();
        else if (volumes.size() > 1) at = null;
        else browsing = false;
        return true;
    }

    void fill() {
        if (browsing) { browse(); return; }
        sheet.title(R.string.folders);
        sheet.note(string(R.string.folders_about), false);
        for (String f : fixed()) sheet.told(shown(f), state(f), null);
        for (String f : folders.all()) {
            boolean ask = f.equals(removing);
            View v = sheet.told(ask ? string(R.string.folder_remove) : shown(f), ask ? "✕" : state(f), () -> {
                if (ask) try { folders.remove(f); } catch (IOException e) { failed(e); }
                removing = null;
            });
            v.setOnLongClickListener(x -> { removing = f; sheet.fill(); return true; });
        }
        sheet.path(string(R.string.folder_add), "", () -> {
            findVolumes();
            browsing = true;
            at = volumes.size() > 1 ? null : internal;
        });
        sheet.path(string(R.string.folders_again), "", () -> GameFolders.changed = true);
        if (GameFolders.changed) sheet.note(string(R.string.folders_changed), true);
        sheet.note(string(R.string.folders_moved), false);
    }

    private void browse() {
        sheet.title(R.string.folder_add);
        if (at == null) {
            for (Map.Entry<String, String> v : volumes.entrySet()) sheet.path(v.getValue(), "", () -> at = new File(v.getKey()));
            return;
        }
        sheet.note(shown(at.getPath()), false);
        File[] all = at.listFiles();
        if (all == null) sheet.note(string(R.string.folder_closed), true);
        else if (at.equals(internal)) sheet.note(string(R.string.folder_inside), false);
        else {
            int games = 0;
            for (File f : all) if (GameFolders.game(f.getName())) games++;
            sheet.path(string(R.string.folder_use), games > 0 ? string(R.string.folder_count, String.valueOf(games)) : "", this::use);
        }
        sheet.path(string(R.string.folder_up), "", this::back);
        if (all == null) return;
        List<File> inner = new ArrayList<>();
        for (File f : all)
            if (!f.getName().startsWith(".") && f.getName().indexOf('\n') < 0 && !GameFolders.game(f.getName()) && f.isDirectory()) inner.add(f);
        inner.sort((a, b) -> a.getName().compareToIgnoreCase(b.getName()));
        for (File f : inner.subList(0, Math.min(MOST, inner.size()))) sheet.path(f.getName(), "", () -> at = f);
        if (inner.size() > MOST) sheet.note(string(R.string.folder_most, MOST), true);
    }

    private void use() {
        try {
            // Settings and saved states belong to the text of the path: one folder must not have two.
            if (!folders.add(at.getCanonicalPath(), fixed())) {
                Toast.makeText(sheet.getContext(), R.string.folder_known, Toast.LENGTH_LONG).show();
                return;
            }
            browsing = false;
        } catch (IOException e) { failed(e); }
    }

    private void failed(IOException e) {
        android.util.Log.w("Peel", e);
        Toast.makeText(sheet.getContext(), R.string.folder_failed, Toast.LENGTH_LONG).show();
    }
}
