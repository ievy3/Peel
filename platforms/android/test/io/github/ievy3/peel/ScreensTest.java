// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.content.SharedPreferences;
import java.io.File;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;

/** The layout of one game beside that of all games, and the list of the game folders. */
public class ScreensTest {
    private static void check(boolean ok) { if (!ok) throw new AssertionError(); }

    private static final class Store implements SharedPreferences, SharedPreferences.Editor {
        final Map<String, Object> all = new TreeMap<>();
        @SuppressWarnings("unchecked") private <T> T get(String k, T other) { return all.containsKey(k) ? (T) all.get(k) : other; }
        private Editor put(String k, Object v) { all.put(k, v); return this; }
        @Override public Map<String, ?> getAll() { return all; }
        @Override public String getString(String k, String d) { return get(k, d); }
        @Override public Set<String> getStringSet(String k, Set<String> d) { return get(k, d); }
        @Override public int getInt(String k, int d) { return get(k, d); }
        @Override public long getLong(String k, long d) { return get(k, d); }
        @Override public float getFloat(String k, float d) { return get(k, d); }
        @Override public boolean getBoolean(String k, boolean d) { return get(k, d); }
        @Override public boolean contains(String k) { return all.containsKey(k); }
        @Override public Editor edit() { return this; }
        @Override public void registerOnSharedPreferenceChangeListener(OnSharedPreferenceChangeListener l) {}
        @Override public void unregisterOnSharedPreferenceChangeListener(OnSharedPreferenceChangeListener l) {}
        @Override public Editor putString(String k, String v) { return put(k, v); }
        @Override public Editor putStringSet(String k, Set<String> v) { return put(k, v); }
        @Override public Editor putInt(String k, int v) { return put(k, v); }
        @Override public Editor putLong(String k, long v) { return put(k, v); }
        @Override public Editor putFloat(String k, float v) { return put(k, v); }
        @Override public Editor putBoolean(String k, boolean v) { return put(k, v); }
        @Override public Editor remove(String k) { all.remove(k); return this; }
        @Override public Editor clear() { all.clear(); return this; }
        @Override public boolean commit() { return true; }
        @Override public void apply() {}
    }

    private static void layouts() {
        Store store = new Store();
        Screens s = new Screens(store);
        check(!s.motion);
        s.wide = Screens.SIDE; s.over = false; s.motion = true; s.save();
        check(new Screens(store).motion);
        // Without a key nothing belongs to one game.
        s.own(true);
        check(!s.own());
        int before = store.all.size();
        // The key comes after the first layout.
        Screens.game = "123";
        s.load();
        check(!s.own() && s.wide == Screens.SIDE);
        s.own(true);
        check(s.own() && s.wide == Screens.SIDE && !s.over && store.all.size() == before + 7);
        s.wide = Screens.SINGLE; s.turn = 2; s.swap = true; s.save();
        // A button, the vibration and the second display are for all games. Saving them leaves the other layout alone.
        s.tick = false; s.two = 1; s.move(false, Screens.LARGE, new Screens.Moved(0.1f, 0.2f, 150)); s.save();
        check(store.all.get("wide").equals(Screens.SIDE) && store.all.get("turn").equals(0) && store.all.get("swap").equals(false));
        // Android has replaced the Activity.
        Screens again = new Screens(store);
        check(again.own() && again.wide == Screens.SINGLE && again.turn == 2 && again.swap && !again.tick && again.moved(false));
        // Another game, and the library.
        for (String other : new String[] {"1234", null}) {
            Screens.game = other;
            Screens o = new Screens(store);
            check(!o.own() && o.wide == Screens.SIDE && o.turn == 0 && !o.swap && !o.tick && o.two == 1 && o.moved(false));
        }
        Screens.game = "123";
        again.own(false);
        check(!again.own() && again.wide == Screens.SIDE && again.turn == 0 && !again.swap && !again.tick && store.all.size() == before);
        Screens.game = null;
    }

    private static void folders(File dir) throws Exception {
        File list = new File(dir, "game-folders.txt");
        GameFolders f = new GameFolders(list);
        List<String> fixed = GameFolders.fixed("/storage/emulated/0", null);
        check(f.all().isEmpty() && fixed.equals(Arrays.asList("/storage/emulated/0/roms/3ds")));
        String mine = "/storage/emulated/0/Download/내 게임 (3DS)", card = "/storage/ABCD-1234/Games";
        check(f.add(mine, fixed) && f.add(card, fixed) && GameFolders.changed);
        GameFolders.changed = false;
        check(!f.add(mine, fixed) && !f.add(mine + "/sub", fixed) && !f.add("/storage/emulated/0/roms/3ds/sub", fixed) && !GameFolders.changed);
        check(f.add(mine + " 2", fixed) && f.add("/storage/emulated/0/roms", fixed));
        check(new String(Files.readAllBytes(list.toPath()), StandardCharsets.UTF_8)
            .equals(mine + "\n" + card + "\n" + mine + " 2\n/storage/emulated/0/roms\n"));
        f.remove(card);
        check(f.all().equals(Arrays.asList(mine, mine + " 2", "/storage/emulated/0/roms")));
        GameFolders.report = "card ok 3 /storage/emulated/0/roms/3ds\ncard none 0 /storage/ABCD-1234/roms/3ds\nown part 12 " + mine + "\n";
        check(GameFolders.fixed("/storage/emulated/0", "/storage/ABCD-1234/roms").size() == 2);
        check(GameFolders.fixed("/storage/emulated/0", "/storage/NEW/roms").contains("/storage/NEW/roms/3ds"));
        check(GameFolders.fixed("/storage/emulated/0", null).size() == 2 && Arrays.equals(GameFolders.result(mine), new String[] {"part", "12"}));
        check(GameFolders.result(card) == null);
        check(GameFolders.game("A.3DS") && GameFolders.game("a.zcci") && !GameFolders.game(".a.3ds") && !GameFolders.game("a.txt"));
        // A list that is there but cannot be read must not be replaced.
        Files.delete(list.toPath());
        check(list.mkdir());
        try { f.add(card, fixed); check(false); } catch (java.io.IOException e) { check(list.isDirectory()); }
    }

    public static void main(String[] args) throws Exception {
        layouts();
        folders(new File(args[0]));
        System.out.println("PASS layout of one game and of all games, game folders");
    }
}
