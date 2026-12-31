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
 * or to the lower panel. The buttons go away while a gamepad is used and come back with a touch beside the panels.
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
        boolean near(float px, float py, float margin) {
            return Math.abs(px - x) <= w / 2 + margin && Math.abs(py - y) <= h / 2 + margin;
        }
    }

    private final boolean game;
    private final List<Button> buttons = new ArrayList<>();
    // x, y, w, h: game upper, game lower, page upper, page lower, a second picture of the game, which one that is,
    // 1 with two displays, 1 with the game's screens changed over
    private final int[] rects = new int[23];
    final Screens screens;
    Runnable openScreens;
    private final String screensLabel;
    private boolean over;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF shape = new RectF();
    private Rect inset = new Rect();
    private boolean shown = true;
    private int panelPointer = -1;

    Controls(Context c, boolean game) {
        super(c);
        this.game = game;
        screens = new Screens(c);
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
        lowerW = w; lowerH = h;
        arrange(inset);
    }
    boolean two() { return lowerW > 0; }

    int pageWidth() { return two() ? Math.min(rects[10], rects[14]) : rects[10]; }
    void arrange() { arrange(inset); }

    void show(boolean on) {
        if (shown == on) return;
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
        if (h >= w) portrait(left, top, w, h);
        else landscape(left, top, w, h);
        if (two()) screens.both(rects, W, H, lowerW, lowerH);
        PanelActivity.layout(rects);
        invalidate();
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
        if (!shown) return;
        for (Button b : buttons) {
            boolean on = b.pointer >= 0;
            shape.set(b.x - b.w / 2, b.y - b.h / 2, b.x + b.w / 2, b.y + b.h / 2);
            paint.setColor(on && b.code >= 0 ? 0xffffa334 : over ? 0x80292a33 : 0xff292a33);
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
                paint.setColor(on ? 0xffffa334 : over ? 0xa04a4b57 : 0xff4a4b57);
                c.drawCircle(b.x + b.dx * b.w * 0.24f, b.y + b.dy * b.w * 0.24f, b.w * 0.26f, paint);
                continue;
            }
            paint.setColor(on ? 0xff121215 : 0xfff9f5ec);
            paint.setTextSize(Math.min(b.h * 0.46f, b.w / Math.max(1, b.label.length()) * 1.25f));
            c.drawText(b.label, b.x, b.y - (paint.ascent() + paint.descent()) / 2, paint);
        }
    }

    private Button at(float x, float y) {
        if (!shown) return null;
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

    private void hold(Button b, int held) {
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
        int i = e.getActionIndex(), id = e.getPointerId(i);
        float x = e.getX(i), y = e.getY(i);
        switch (e.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN: {
                Button b = at(x, y);
                if (b != null) {
                    b.pointer = id;
                    if (b.code >= 0) PanelActivity.key(b.code, true);
                    else move(b, x, y);
                } else if (panelPointer < 0 && panelTouch(x, y, true)) panelPointer = id;
                else if (!shown) show(true);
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
