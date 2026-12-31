// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.Gravity;
import android.view.MotionEvent;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Moves and resizes the buttons on the glass. Each orientation has its own arrangement. */
class ButtonEditor {
    private static final int LEAST = 60, MOST = 180, STEP = 10;
    private final Controls controls;
    private final Screens screens;
    private final FrameLayout root;
    private final LinearLayout bar;
    private final TextView size;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final float dp;
    private int chosen = Controls.A, pointer = -1;
    private float fromX, fromY;

    ButtonEditor(FrameLayout root, Controls c) {
        this.root = root;
        controls = c;
        screens = c.screens;
        dp = c.getResources().getDisplayMetrics().density;
        bar = new LinearLayout(c.getContext());
        bar.setGravity(Gravity.CENTER);
        // Where the upper screen is, so that no button is under it at first
        button("−", 0xff292a33, () -> resize(-STEP));
        size = text("", 0x00000000);
        size.setMinWidth(Math.round(56 * dp));
        size.setOnClickListener(v -> { chosen = controls.after(chosen); changed(); });
        button("+", 0xff292a33, () -> resize(STEP));
        button(c.getContext().getString(R.string.edit_reset), 0xff292a33, () -> { screens.reset(upright()); screens.save(); changed(); });
        button(c.getContext().getString(R.string.edit_done), 0xffffa334, () -> controls.edit(null));
        FrameLayout.LayoutParams at = new FrameLayout.LayoutParams(-2, Math.round(48 * dp), Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        at.topMargin = Math.round(56 * dp);
        root.addView(bar, at);
        changed();
    }

    private boolean upright() { return controls.getHeight() >= controls.getWidth(); }

    private TextView text(String s, int color) {
        TextView t = new TextView(controls.getContext());
        t.setText(s);
        t.setTextSize(16);
        t.setGravity(Gravity.CENTER);
        t.setTextColor(color == 0xffffa334 ? 0xff121215 : 0xfff9f5ec);
        t.setPadding(Math.round(14 * dp), 0, Math.round(14 * dp), 0);
        t.setMinWidth(Math.round(48 * dp));
        android.graphics.drawable.GradientDrawable d = new android.graphics.drawable.GradientDrawable();
        d.setColor(color);
        d.setCornerRadius(10 * dp);
        t.setBackground(d);
        LinearLayout.LayoutParams at = new LinearLayout.LayoutParams(-2, -1);
        at.leftMargin = at.rightMargin = Math.round(3 * dp);
        bar.addView(t, at);
        return t;
    }
    private void button(String s, int color, Runnable action) { text(s, color).setOnClickListener(v -> action.run()); }

    private Screens.Moved now() {
        Screens.Moved m = screens.moved(upright(), chosen);
        return m != null ? m : new Screens.Moved(0, 0, 100);
    }
    private void changed() {
        controls.arrange();
        size.setText(now().size + "%");
    }
    private void resize(int by) {
        Screens.Moved m = now();
        screens.move(upright(), chosen, new Screens.Moved(m.x, m.y, Math.max(LEAST, Math.min(MOST, m.size + by))));
        screens.save();
        changed();
    }

    void touch(MotionEvent e, Controls c) {
        int i = e.getActionIndex();
        switch (e.getActionMasked()) {
            case MotionEvent.ACTION_DOWN: {
                int hit = c.find(e.getX(), e.getY());
                if (hit == 0) return;
                chosen = hit;
                pointer = e.getPointerId(i);
                RectF r = c.place(hit);
                fromX = e.getX() - r.centerX();
                fromY = e.getY() - r.centerY();
                changed();
                break;
            }
            case MotionEvent.ACTION_MOVE: {
                int at = pointer < 0 ? -1 : e.findPointerIndex(pointer);
                if (at < 0) return;
                float[] o = c.origin(chosen);
                // Not farther than the edge, or the way back would begin with nothing
                RectF r = c.place(chosen);
                float x = Math.max(r.width() / 2, Math.min(c.getWidth() - r.width() / 2, e.getX(at) - fromX));
                float y = Math.max(r.height() / 2, Math.min(c.getHeight() - r.height() / 2, e.getY(at) - fromY));
                screens.move(upright(), chosen, new Screens.Moved((x - o[0]) / c.getWidth(), (y - o[1]) / c.getHeight(), now().size));
                changed();
                break;
            }
            case MotionEvent.ACTION_POINTER_UP:
                if (e.getPointerId(i) != pointer) break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL:
                if (pointer >= 0) { clear(); screens.save(); }
                pointer = -1;
        }
    }

    /** A button that would be under the bar goes below it, or nobody could take it again. */
    private void clear() {
        RectF r = controls.place(chosen), b = new RectF(bar.getLeft(), bar.getTop(), bar.getRight(), bar.getBottom());
        if (r.top < b.top || r.bottom > b.bottom || !RectF.intersects(r, b)) return;
        Screens.Moved m = now();
        screens.move(upright(), chosen, new Screens.Moved(m.x, m.y + (b.bottom + 4 * dp - r.top) / controls.getHeight(), m.size));
        changed();
    }

    /** Under the buttons: the places of the two pictures. */
    void draw(Canvas c, int[] rects) {
        c.drawColor(0xff121215);
        for (int at : new int[]{0, 4, 16}) {
            if (rects[at + 2] <= 0) continue;
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(0xff1c1d24);
            c.drawRect(rects[at], rects[at + 1], rects[at] + rects[at + 2], rects[at + 1] + rects[at + 3], paint);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(dp);
            paint.setColor(0xff393a44);
            c.drawRect(rects[at], rects[at + 1], rects[at] + rects[at + 2], rects[at + 1] + rects[at + 3], paint);
        }
    }

    /** Over them: which ones the bar belongs to. */
    void frame(Canvas c, Controls controls) {
        RectF r = controls.place(chosen);
        if (r == null) return;
        r.inset(-5 * dp, -5 * dp);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(2 * dp);
        paint.setColor(0xffffa334);
        c.drawRoundRect(r, 12 * dp, 12 * dp, paint);
    }

    void closed() { screens.save(); root.removeView(bar); }
}
