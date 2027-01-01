// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.view.View;
import java.util.ArrayList;
import java.util.List;

/**
 * Decides where the two panels are, draws the 3DS buttons beside them and sends touches either to a button
 * or to the panels. The buttons go away while a gamepad is used and come back with a touch beside the panels.
 * The library is made for the finger: it fills the window and has the 3DS buttons only if the player wants them.
 */
class Controls extends View {
    // linux/input-event-codes.h
    static final int B = 0x130, A = 0x131, X = 0x133, Y = 0x134, L = 0x136, R = 0x137, ZL = 0x138, ZR = 0x139,
        SELECT = 0x13a, START = 0x13b, F = 0x13c, L3 = 0x13d, R3 = 0x13e, UP = 0x220;
    private static final int STICK = -1, CROSS = -2, SCREENS = -3;

    private static final class Button {
        int code, pointer = -1, held; // held: the cross's directions, bit 0 up, 1 down, 2 left, 3 right
        float x, y, w, h, dx, dy;
        String label;
        boolean clear; // over a picture
        boolean near(float px, float py, float margin) {
            return Math.abs(px - x) <= w / 2 + margin && Math.abs(py - y) <= h / 2 + margin;
        }
    }

    private final boolean game;
    private final List<Button> buttons = new ArrayList<>();
    // x, y, w, h: game upper, game lower, page upper, page lower, a second picture of the game, which one that is,
    // 1 with two displays, 1 with the game's screens changed over, 1 while there are no buttons at all
    private final int[] rects = new int[24];
    final Screens screens;
    Runnable openScreens;
    private final String screensLabel;
    private boolean over;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF shape = new RectF();
    private Rect inset = new Rect();
    private boolean shown = true, gamepad;
    private int panelPointer = -1;
    private ButtonEditor editor;

    Controls(Context c, boolean game) {
        super(c);
        this.game = game;
        screens = new Screens(c.getSharedPreferences("screens", Context.MODE_PRIVATE));
        // (R is a button in this class)
        screensLabel = c.getString(io.github.ievy3.peel.R.string.screens_key);
        paint.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        paint.setTextAlign(Paint.Align.CENTER);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    }

    /** The size of the second display's window, or 0. */
    private int lowerW, lowerH;
    void lower(int w, int h) {
        // A device with two displays has buttons of its own. A touch on the upper one brings these up.
        if (w > 0 && lowerW == 0) { release(); shown = false; }
        if (w > 0) edit(null);
        else if (lowerW > 0) { shown = true; gamepad = false; }
        lowerW = w; lowerH = h;
        arrange(inset);
    }
    boolean two() { return lowerW > 0; }

    int pageWidth() { return two() ? Math.min(rects[10], rects[14]) : rects[10]; }
    void arrange() { arrange(inset); }

    /** A gamepad is in use, or a finger again. */
    void show(boolean on) {
        if (editor != null || shown == on && gamepad != on) return;
        gamepad = !on;
        shown = on;
        release();
        arrange(inset);
    }

    void release() {
        for (Button b : buttons) if (b.pointer >= 0) { b.pointer = -1; up(b); }
        if (panelPointer >= 0) { panelPointer = -1; PanelActivity.touch(0, 0, 0, 0); }
        invalidate();
    }

    private void panel(int index, int x, int y, int w) {
        rects[index * 4] = x; rects[index * 4 + 1] = y; rects[index * 4 + 2] = w; rects[index * 4 + 3] = w * 3 / 4;
    }

    private void add(int code, String label, float x, float y, float w, float h) {
        Button b = new Button();
        b.code = code; b.label = label; b.x = x; b.y = y; b.w = w; b.h = h;
        buttons.add(b);
    }

    /** The four face buttons are moved together. */
    private static int group(int code) { return code == B || code == X || code == Y ? A : code; }
    private boolean upright() { return getHeight() >= getWidth(); }

    /** x, y, w, h around the buttons that belong together. */
    private RectF around(int group) {
        RectF r = null;
        for (Button b : buttons) if (group(b.code) == group) {
            RectF one = new RectF(b.x - b.w / 2, b.y - b.h / 2, b.x + b.w / 2, b.y + b.h / 2);
            if (r == null) r = one; else r.union(one);
        }
        return r;
    }

    /** Peel's menu covers the game. It needs the places that the buttons were moved to. */
    private boolean page;
    void page(boolean on) {
        page = on;
        if (game && screens.moved(upright())) arrange(inset);
    }

    /** Puts the buttons where the player wants them, inside the window. */
    private void place() {
        for (Button b : new ArrayList<>(buttons)) {
            if (group(b.code) != b.code) continue;
            Screens.Moved m = screens.moved(upright(), b.code);
            if (m == null || page && editor == null) continue;
            RectF r = around(b.code);
            float x = r.centerX(), y = r.centerY(), k = m.size / 100f, hw = r.width() * k / 2, hh = r.height() * k / 2;
            float nx = Math.max(inset.left + hw, Math.min(getWidth() - inset.right - hw, x + m.x * getWidth()));
            float ny = Math.max(inset.top + hh, Math.min(getHeight() - inset.bottom - hh, y + m.y * getHeight()));
            for (Button o : buttons) if (group(o.code) == b.code) {
                o.x = nx + (o.x - x) * k; o.y = ny + (o.y - y) * k;
                o.w *= k; o.h *= k;
            }
        }
        for (Button b : buttons) for (int i = 0; i < 5; i++) {
            int at = i < 2 ? i * 4 : i == 4 ? 16 : -1;
            if (at >= 0 && rects[at + 2] > 0 && b.x + b.w / 2 > rects[at] && b.x - b.w / 2 < rects[at] + rects[at + 2]
                && b.y + b.h / 2 > rects[at + 1] && b.y - b.h / 2 < rects[at + 1] + rects[at + 3]) b.clear = true;
        }
    }

    /** Moving the buttons of a game with the finger. */
    void edit(ButtonEditor e) {
        ButtonEditor before = editor;
        if (before == e) return;
        editor = null;
        if (before != null) before.closed();
        editor = e;
        if (e != null) { gamepad = false; shown = true; }
        arrange(inset);
    }
    /** The next group, for one that lies where it cannot be touched. */
    int after(int group) {
        List<Integer> all = new ArrayList<>();
        for (Button b : buttons) if (group(b.code) == b.code) all.add(b.code);
        return all.get((all.indexOf(group) + 1) % all.size());
    }
    boolean editing() { return editor != null; }
    /** The group of buttons at a place, or 0. */
    int find(float x, float y) {
        int best = 0;
        float least = Float.MAX_VALUE, slack = 8 * getResources().getDisplayMetrics().density;
        for (Button b : buttons) {
            RectF r = around(group(b.code));
            r.inset(-slack, -slack);
            float d = (r.centerX() - x) * (r.centerX() - x) + (r.centerY() - y) * (r.centerY() - y);
            if (r.contains(x, y) && d < least) { least = d; best = group(b.code); }
        }
        return best;
    }
    RectF place(int group) { return around(group); }
    /** The middle of a group in the arrangement that Peel chooses. */
    float[] origin(int group) {
        Screens.Moved m = screens.moved(upright(), group);
        screens.move(upright(), group, null);
        arrange(inset);
        RectF r = around(group);
        screens.move(upright(), group, m);
        arrange(inset);
        return new float[]{r.centerX(), r.centerY()};
    }

    private void faces(float x, float y, float r) {
        float d = r * 0.62f, s = r * 0.7f;
        add(A, "A", x + d, y, s, s);
        add(B, "B", x, y + d, s, s);
        add(X, "X", x, y - d, s, s);
        add(Y, "Y", x - d, y, s, s);
    }

    @Override protected void onSizeChanged(int w, int h, int ow, int oh) { arrange(inset); }

    void arrange(Rect safe) {
        inset = new Rect(safe);
        int W = getWidth(), H = getHeight();
        if (W == 0 || H == 0) return;
        release();
        buttons.clear();
        int left = safe.left, top = safe.top, w = W - left - safe.right, h = H - top - safe.bottom;
        rects[21] = two() ? 1 : 0;
        rects[22] = two() && screens.swap ? 1 : 0;
        boolean only = !game && !(shown && screens.keys);
        rects[23] = only && !gamepad && !two() ? 1 : 0;
        if (only) library(left, top, w, h);
        else if (h >= w) portrait(left, top, w, h);
        else landscape(left, top, w, h);
        if (two()) screens.both(rects, W, H, lowerW, lowerH, !game);
        if (game) place();
        else for (Button b : buttons) b.clear = over;
        PanelActivity.layout(rects);
        invalidate();
    }

    /** The library without buttons. The upper page takes all the space that the lower one leaves. */
    private void library(int left, int top, int w, int h) {
        over = false;
        float dp = getResources().getDisplayMetrics().density, bar = 44 * dp, kh = 32 * dp, kw = 84 * dp;
        if (two()) {
            panel(2, left, top, w); // Screens.both has the real ones
            add(SCREENS, screensLabel, left + kw * 0.62f, top + h - kh * 0.8f, kw, kh);
            return;
        }
        if (h >= w) {
            int p = (int) Math.min(w, (h - bar) * 2 / 3), x = left + (w - p) / 2, low = p * 3 / 4;
            int high = Math.min((int) (h - bar) - low, p * 2);
            int y = top + ((int) (h - bar) - low - high) / 2;
            panel(2, x, y, p);
            rects[11] = high;
            panel(3, x, y + high, p);
            // Below the panels: a swipe that leaves the app begins here and not on a game.
            add(SCREENS, screensLabel, left + w / 2f, y + high + low + bar / 2, kw, kh);
        } else {
            int p = (int) Math.min(w / 2, (h - bar) * 4 / 3), high = Math.min(h, p * 2), x = left + w / 2 - p, low = p * 3 / 4;
            panel(2, x, top + (h - high) / 2, p);
            rects[11] = high;
            int y = top + (int) (h - bar - low) / 2;
            panel(3, x + p, y, p);
            add(SCREENS, screensLabel, x + p * 1.5f, y + low + bar / 2, kw, kh);
        }
    }

    private void portrait(int left, int top, int w, int h) {
        // Both panels above each other, the buttons below them.
        over = false;
        float room = shown ? 0.72f * w : 0;
        int p = (int) Math.min(w, (h - room) * 2 / 3);
        int x = left + (w - p) / 2, y = shown ? top : top + (h - p * 3 / 2) / 2;
        panel(2, x, y, p);
        panel(3, x, y + p * 3 / 4, p);
        screens.portrait(rects, 16, left, top, w, shown ? p * 1.5f : h, true);
        if (!shown) return;
        float t = y + p * 1.5f, u = Math.min(w, (top + h - t) / 0.72f), c = left + w / 2f, l = left, r = left + w;
        t += (top + h - t - 0.72f * u) / 2;
        float sy = t + 0.075f * u, sw = 0.17f * u, sh = 0.085f * u;
        add(L, "L", l + 0.11f * u, sy, sw, sh);
        add(ZL, "ZL", l + 0.30f * u, sy, sw, sh);
        add(ZR, "ZR", r - 0.30f * u, sy, sw, sh);
        add(R, "R", r - 0.11f * u, sy, sw, sh);
        add(STICK, "", l + 0.18f * u, t + 0.29f * u, 0.27f * u, 0.27f * u);
        add(CROSS, "", l + 0.30f * u, t + 0.56f * u, 0.25f * u, 0.25f * u);
        faces(r - 0.21f * u, t + 0.32f * u, 0.17f * u);
        float by = t + 0.61f * u;
        add(SCREENS, screensLabel, l + 0.09f * u, by, 0.14f * u, 0.075f * u);
        add(SELECT, "SELECT", c + 0.07f * u, by, 0.14f * u, 0.075f * u);
        add(START, "START", c + 0.23f * u, by, 0.14f * u, 0.075f * u);
        add(F, "F", c + 0.39f * u, by, 0.14f * u, 0.075f * u);
    }

    private void landscape(int left, int top, int w, int h) {
        // Side by side, the buttons at the edges where the thumbs are.
        float g = shown ? Math.min(0.17f * w, 0.42f * h) : 0;
        float free = w - 2 * g;
        int p = (int) Math.min(free / 2, h * 4f / 3), x = (int) (left + g + free / 2 - p);
        panel(2, x, top + (h - p * 3 / 4) / 2, p);
        panel(3, x + p, top + (h - p * 3 / 4) / 2, p);
        over = shown && (two() || game && screens.over);
        if (over) screens.landscape(rects, 16, left, top, w, h);
        else screens.landscape(rects, 16, left + g, top, free, h);
        if (!shown) return;
        // Over the picture, the buttons make room for a small screen in one of the upper corners.
        float moveL = 0, moveR = 0, lowL = 0, lowR = 0;
        if (over && !two() && screens.wide == Screens.LARGE) {
            int s = screens.swap ? 0 : 4;
            if (screens.corner == Screens.TOP_RIGHT) { moveR = left + w - rects[s]; lowR = rects[s + 1] + rects[s + 3] - top; }
            if (screens.corner == Screens.TOP_LEFT) { moveL = rects[s] + rects[s + 2] - left; lowL = rects[s + 1] + rects[s + 3] - top; }
        }
        float l = left + g / 2, r = left + w - g / 2, u = Math.min(g, h * 0.36f);
        add(ZL, "ZL", moveL + l - 0.23f * g, top + 0.09f * h, 0.42f * g, 0.1f * h);
        add(L, "L", moveL + l + 0.23f * g, top + 0.09f * h, 0.42f * g, 0.1f * h);
        add(R, "R", r - moveR - 0.23f * g, top + 0.09f * h, 0.42f * g, 0.1f * h);
        add(ZR, "ZR", r - moveR + 0.23f * g, top + 0.09f * h, 0.42f * g, 0.1f * h);
        add(STICK, "", l, top + Math.min(0.5f * h, Math.max(0.38f * h, lowL + 0.45f * u)), 0.82f * u, 0.82f * u);
        add(CROSS, "", l, top + 0.76f * h, 0.8f * u, 0.8f * u);
        faces(r, top + Math.min(0.53f * h, Math.max(0.42f * h, lowR + 0.52f * u)), 0.5f * u);
        add(SCREENS, screensLabel, r - 0.24f * g, top + 0.79f * h, 0.42f * g, 0.08f * h);
        add(F, "F", r + 0.24f * g, top + 0.79f * h, 0.42f * g, 0.08f * h);
        add(SELECT, "SELECT", r - 0.24f * g, top + 0.89f * h, 0.42f * g, 0.08f * h);
        add(START, "START", r + 0.24f * g, top + 0.89f * h, 0.42f * g, 0.08f * h);
    }

    @Override protected void onDraw(Canvas c) {
        if (editor != null) editor.draw(c, rects);
        int solid = screens.solid();
        for (Button b : buttons) {
            boolean on = b.pointer >= 0;
            shape.set(b.x - b.w / 2, b.y - b.h / 2, b.x + b.w / 2, b.y + b.h / 2);
            paint.setColor(on && b.code >= 0 ? 0xffffa334 : (b.clear ? solid << 24 : 0xff000000) | 0x292a33);
            if (b.code == CROSS) {
                float a = b.w / 6, round = b.w / 14;
                c.drawRoundRect(b.x - a, shape.top, b.x + a, shape.bottom, round, round, paint);
                c.drawRoundRect(shape.left, b.y - a, shape.right, b.y + a, round, round, paint);
                paint.setColor(0xffffa334);
                float d = b.w / 3;
                if ((b.held & 1) != 0) c.drawCircle(b.x, b.y - d, a / 2, paint);
                if ((b.held & 2) != 0) c.drawCircle(b.x, b.y + d, a / 2, paint);
                if ((b.held & 4) != 0) c.drawCircle(b.x - d, b.y, a / 2, paint);
                if ((b.held & 8) != 0) c.drawCircle(b.x + d, b.y, a / 2, paint);
                continue;
            }
            c.drawRoundRect(shape, b.h / 2, b.h / 2, paint);
            if (b.code == STICK) {
                paint.setColor(on ? 0xffffa334 : (b.clear ? Math.min(255, solid + 32) << 24 : 0xff000000) | 0x4a4b57);
                c.drawCircle(b.x + b.dx * b.w * 0.24f, b.y + b.dy * b.w * 0.24f, b.w * 0.26f, paint);
                continue;
            }
            paint.setColor(on ? 0xff121215 : (b.clear ? Math.min(255, solid + 96) << 24 : 0xff000000) | 0xf9f5ec);
            paint.setTextSize(Math.min(b.h * 0.46f, b.w / Math.max(1, b.label.length()) * 1.25f));
            c.drawText(b.label, b.x, b.y - (paint.ascent() + paint.descent()) / 2, paint);
        }
        if (editor != null) editor.frame(c, this);
    }

    private Button at(float x, float y) {
        Button best = null;
        float least = Float.MAX_VALUE;
        for (Button b : buttons) {
            if (b.pointer >= 0 || !b.near(x, y, b.code == STICK || b.code == CROSS ? b.w * 0.12f : b.h * 0.25f)) continue;
            float d = (b.x - x) * (b.x - x) + (b.y - y) * (b.y - y);
            if (d < least) { least = d; best = b; }
        }
        return best;
    }

    private boolean panelTouch(float x, float y, boolean begin) {
        return PanelActivity.touch(0, begin ? 1 : 2, x, y);
    }

    private void move(Button b, float x, float y) {
        if (b.code >= 0 || b.code == SCREENS) return;
        float dx = (x - b.x) / (b.w / 2), dy = (y - b.y) / (b.w / 2), len = (float) Math.hypot(dx, dy);
        if (b.code == STICK) {
            float k = len > 1 ? 1 / len : 1;
            b.dx = dx * k; b.dy = dy * k;
            PanelActivity.axes(0, b.dx, b.dy);
        } else {
            int held = 0;
            if (len > 0.22f) { // eight directions of the same size
                if (dy < -0.383f * len) held |= 1;
                if (dy > 0.383f * len) held |= 2;
                if (dx < -0.383f * len) held |= 4;
                if (dx > 0.383f * len) held |= 8;
            }
            hold(b, held);
        }
        invalidate();
    }

    /** A short tick under the finger, if the player and Android's own setting allow it. */
    private void tick() {
        if (screens.tick) performHapticFeedback(android.view.HapticFeedbackConstants.VIRTUAL_KEY);
    }

    private void hold(Button b, int held) {
        if ((held & ~b.held) != 0) tick();
        for (int i = 0; i < 4; i++)
            if (((held ^ b.held) >> i & 1) != 0) PanelActivity.key(UP + i, (held >> i & 1) != 0);
        b.held = held;
    }

    private void up(Button b) {
        if (b.code == STICK) { b.dx = b.dy = 0; PanelActivity.axes(0, 0, 0); }
        else if (b.code == CROSS) hold(b, 0);
        else if (b.code == SCREENS) return;
        else PanelActivity.key(b.code, false);
    }

    @Override public boolean onTouchEvent(MotionEvent e) {
        if (editor != null) { editor.touch(e, this); return true; }
        int i = e.getActionIndex(), id = e.getPointerId(i);
        float x = e.getX(i), y = e.getY(i);
        switch (e.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN: {
                Button b = at(x, y);
                if (b != null) {
                    b.pointer = id;
                    if (b.code >= 0) { tick(); PanelActivity.key(b.code, true); }
                    else move(b, x, y);
                } else if (!game && screens.keys && !shown) show(true);
                else if (panelPointer < 0 && panelTouch(x, y, true)) {
                    panelPointer = id;
                    // In the library the finger takes over from the gamepad at once.
                    if (!game && gamepad && !two() && !screens.keys) { gamepad = false; rects[23] = 1; PanelActivity.layout(rects); }
                } else if (!shown || gamepad) show(true);
                break;
            }
            case MotionEvent.ACTION_MOVE:
                for (int k = 0; k < e.getPointerCount(); k++) {
                    int p = e.getPointerId(k);
                    if (p == panelPointer) panelTouch(e.getX(k), e.getY(k), false);
                    else for (Button b : buttons) if (b.pointer == p) move(b, e.getX(k), e.getY(k));
                }
                return true;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                if (id == panelPointer) { panelPointer = -1; PanelActivity.touch(0, 0, 0, 0); }
                boolean open = false;
                for (Button b : buttons) if (b.pointer == id) {
                    b.pointer = -1; up(b);
                    open |= b.code == SCREENS && b.near(x, y, b.h);
                }
                if (open) openScreens.run();
                break;
            case MotionEvent.ACTION_CANCEL:
                release();
        }
        invalidate();
        return true;
    }
}
