// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.content.Context;
import android.content.SharedPreferences;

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
    int two; // the second display: -1 not chosen, 0 no, 1 yes

    Screens(Context c) {
        store = c.getSharedPreferences("screens", Context.MODE_PRIVATE);
        wide = in(store.getInt("wide", LARGE), 5);
        tall = in(store.getInt("tall", 0), 2);
        corner = in(store.getInt("corner", TOP_RIGHT), 4);
        small = in(store.getInt("small", 1), SMALL.length);
        turn = in(store.getInt("turn", 0), 3);
        swap = store.getBoolean("swap", false);
        over = store.getBoolean("over", true);
        two = store.getInt("two", -1);
    }

    private static int in(int v, int count) { return v >= 0 && v < count ? v : 0; }

    void save() {
        store.edit().putInt("wide", wide).putInt("tall", tall).putInt("corner", corner).putInt("small", small)
            .putInt("turn", turn).putBoolean("swap", swap).putBoolean("over", over).putInt("two", two).apply();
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

    /** One screen in each of two windows of W by H, with the page panels in rects[8..15] as well. */
    void both(int[] out, int W0, int H0, int W1, int H1) {
        for (int i = 0; i < 2; i++) {
            int W = i == 0 ? W0 : W1, H = i == 0 ? H0 : H1, panel = swap ? 1 - i : i;
            float w = Math.min(W, H * SHAPE[panel]), h = w / SHAPE[panel];
            put(out, panel * 4, (W - w) / 2, (H - h) / 2, w, h);
            w = Math.min(W, H * 4f / 3);
            put(out, 8 + i * 4, (W - w) / 2, (H - w * 0.75f) / 2, w, w * 0.75f);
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
