// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.content.SharedPreferences;
import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;

/** The player's choice of how the two 3DS screens share the window, and the places that follow from it. */
class Screens {
    static final int LARGE = 0, SIDE = 1, STACKED = 2, SINGLE = 3, HYBRID = 4;
    static final int TOP_RIGHT = 0, BOTTOM_RIGHT = 1, TOP_LEFT = 2, BOTTOM_LEFT = 3;
    /** Width by height of the upper and the lower screen. */
    static final float[] SHAPE = {5f / 3, 4f / 3};
    static final int[] SMALL = {25, 33, 40, 50};

    private final SharedPreferences store;
    int wide, tall, corner, small, turn; // turn: 0 automatic, 1 landscape, 2 portrait
    boolean swap, over;
    boolean keys; // the 3DS buttons in the library too
    boolean tick; // a short vibration under a button
    boolean motion; // the phone moves the 3DS
    int clear;    // how much of a picture shows through a button on it
    static final int[] SOLID = {25, 50, 75, 100};
    int solid() { return SOLID[clear] * 255 / 100; }
    int two; // the second display: -1 not chosen, 0 no, 1 yes

    /**
     * The running game, as the name of its settings, or null. A process runs one game, and Android may replace the
     * Activity meanwhile: the next one has to know it from the start.
     */
    static volatile String game;
    private boolean own; // the layout is this game's and not the one of all games

    Screens(SharedPreferences store) {
        this.store = store;
        load();
        two = store.getInt("two", -1);
        keys = store.getBoolean("keys", false);
        tick = store.getBoolean("tick", true);
        motion = store.getBoolean("motion", false);
        clear = in(store.getInt("clear", 1), SOLID.length);
        for (int i = 0; i < 2; i++) read(moves.get(i), store.getString(MOVES[i], ""));
    }

    private static final String[] LAYOUT = {"wide", "tall", "corner", "small", "turn", "swap", "over"};
    private String prefix() { return own ? "g." + game + "." : ""; }

    /** The layout of the running game, or the one of all games. */
    void load() {
        own = game != null && store.contains("g." + game + ".wide");
        String p = prefix();
        wide = in(store.getInt(p + "wide", LARGE), 5);
        tall = in(store.getInt(p + "tall", 0), 2);
        corner = in(store.getInt(p + "corner", TOP_RIGHT), 4);
        small = in(store.getInt(p + "small", 1), SMALL.length);
        turn = in(store.getInt(p + "turn", 0), 3);
        swap = store.getBoolean(p + "swap", false);
        over = store.getBoolean(p + "over", true);
    }

    boolean own() { return own; }
    /** From now on this game has its own layout, which begins as the present one, or that of all games again. */
    void own(boolean on) {
        if (game == null || on == own) return;
        if (on) { own = true; save(); return; }
        SharedPreferences.Editor e = store.edit();
        for (String name : LAYOUT) e.remove(prefix() + name);
        e.apply();
        load();
    }

    /** Where the player has put a button: how far from Peel's own place, in parts of the window, and its size in percent. */
    static final class Moved {
        final float x, y;
        final int size;
        Moved(float x, float y, int size) { this.x = x; this.y = y; this.size = size; }
    }
    private static final String[] MOVES = {"buttons_wide", "buttons_tall"};
    private final List<Map<Integer, Moved>> moves = Arrays.asList(new TreeMap<>(), new TreeMap<>());
    Moved moved(boolean upright, int code) { return moves.get(upright ? 1 : 0).get(code); }
    void move(boolean upright, int code, Moved m) {
        if (m == null) moves.get(upright ? 1 : 0).remove(code);
        else moves.get(upright ? 1 : 0).put(code, m);
    }
    boolean moved(boolean upright) { return !moves.get(upright ? 1 : 0).isEmpty(); }
    void reset(boolean upright) { moves.get(upright ? 1 : 0).clear(); }

    private static void read(Map<Integer, Moved> out, String text) {
        for (String one : text.split(";")) {
            String[] v = one.split(",");
            if (v.length != 4) continue;
            try {
                float x = Float.parseFloat(v[1]), y = Float.parseFloat(v[2]);
                if (Math.abs(x) <= 1 && Math.abs(y) <= 1)
                    out.put(Integer.parseInt(v[0]), new Moved(x, y, Math.max(50, Math.min(200, Integer.parseInt(v[3])))));
            } catch (NumberFormatException e) { /* this one stays where Peel puts it */ }
        }
    }
    private static String text(Map<Integer, Moved> all) {
        StringBuilder s = new StringBuilder();
        for (Map.Entry<Integer, Moved> e : all.entrySet())
            s.append(e.getKey()).append(',').append(e.getValue().x).append(',').append(e.getValue().y).append(',').append(e.getValue().size).append(';');
        return s.toString();
    }

    private static int in(int v, int count) { return v >= 0 && v < count ? v : 0; }

    void save() {
        // The buttons, the vibration, the phone's motion and the second display are the same for all games.
        String p = prefix();
        store.edit().putInt(p + "wide", wide).putInt(p + "tall", tall).putInt(p + "corner", corner).putInt(p + "small", small)
            .putInt(p + "turn", turn).putBoolean(p + "swap", swap).putBoolean(p + "over", over).putInt("two", two)
            .putBoolean("keys", keys).putBoolean("tick", tick).putBoolean("motion", motion).putInt("clear", clear)
            .putString(MOVES[0], text(moves.get(0))).putString(MOVES[1], text(moves.get(1))).apply();
    }

    private static void put(int[] out, int at, float x, float y, float w, float h) {
        out[at] = Math.round(x); out[at + 1] = Math.round(y); out[at + 2] = Math.round(w); out[at + 3] = Math.round(h);
    }

    /** Window held upright: x, y, w, h is the free part above the buttons. Returns the height that is used. */
    float portrait(int[] out, int extra, float x, float y, float w, float h, boolean middle) {
        out[extra + 2] = 0;
        int main = swap ? 1 : 0;
        if (tall == 1) {
            float W = Math.min(w, h * SHAPE[main]), H = W / SHAPE[main], t = middle ? y + (h - H) / 2 : y;
            put(out, main * 4, x + (w - W) / 2, t, W, H);
            put(out, (1 - main) * 4, 0, 0, 0, 0);
            return H;
        }
        float W = Math.min(w, h / (1 / SHAPE[0] + 1 / SHAPE[1])), first = W / SHAPE[main], second = W / SHAPE[1 - main];
        float t = middle ? y + (h - first - second) / 2 : y;
        put(out, main * 4, x + (w - W) / 2, t, W, first);
        put(out, (1 - main) * 4, x + (w - W) / 2, t + first, W, second);
        return first + second;
    }

    /** One screen in each of two windows of W by H, with the page panels in rects[8..15] as well. The library fills the upper one. */
    void both(int[] out, int W0, int H0, int W1, int H1, boolean library) {
        for (int i = 0; i < 2; i++) {
            int W = i == 0 ? W0 : W1, H = i == 0 ? H0 : H1, panel = swap ? 1 - i : i;
            float w = Math.min(W, H * SHAPE[panel]), h = w / SHAPE[panel];
            put(out, panel * 4, (W - w) / 2, (H - h) / 2, w, h);
            w = Math.min(W, H * 4f / 3);
            put(out, 8 + i * 4, (W - w) / 2, (H - w * 0.75f) / 2, w, w * 0.75f);
            if (library && i == 0) put(out, 8, 0, 0, W, H);
        }
        out[18] = 0;
    }

    void landscape(int[] out, int extra, float x, float y, float w, float h) {
        int main = swap ? 1 : 0, other = 1 - main;
        float a = SHAPE[main], b = SHAPE[other];
        out[extra + 2] = 0;
        switch (wide) {
            case SINGLE: {
                float H = Math.min(h, w / a);
                put(out, main * 4, x + (w - H * a) / 2, y + (h - H) / 2, H * a, H);
                put(out, other * 4, 0, 0, 0, 0);
                break;
            }
            case SIDE: {
                float H = Math.min(h, w / (a + b)), l = x + (w - H * (a + b)) / 2, t = y + (h - H) / 2;
                put(out, main * 4, l, t, H * a, H);
                put(out, other * 4, l + H * a, t, H * b, H);
                break;
            }
            case STACKED: {
                float H = Math.min(h / 2, w / Math.max(a, b)), t = y + (h - 2 * H) / 2;
                put(out, main * 4, x + (w - H * a) / 2, t, H * a, H);
                put(out, other * 4, x + (w - H * b) / 2, t + H, H * b, H);
                break;
            }
            case HYBRID: {
                // The large screen, and beside it both of them in a column that is as high.
                float c = 1 / (1 / SHAPE[0] + 1 / SHAPE[1]), H = Math.min(h, w / (a + c)), C = H * c;
                float l = x + (w - H * a - C) / 2, t = y + (h - H) / 2, r = l + H * a, first = C / SHAPE[0];
                put(out, extra, l, t, H * a, H);
                out[extra + 4] = main;
                put(out, 0, r, t, C, first);
                put(out, 4, r, t + first, C, H - first);
                break;
            }
            default: {
                float s = SMALL[small] / 100f, H = Math.min(h, w / (a + s * b));
                float W = H * a, sw = H * s * b, sh = H * s, l = x + (w - W - sw) / 2, t = y + (h - H) / 2;
                boolean left = corner == TOP_LEFT || corner == BOTTOM_LEFT, low = corner == BOTTOM_RIGHT || corner == BOTTOM_LEFT;
                put(out, main * 4, left ? l + sw : l, t, W, H);
                put(out, other * 4, left ? l : l + W, low ? t + H - sh : t, sw, sh);
            }
        }
    }
}
