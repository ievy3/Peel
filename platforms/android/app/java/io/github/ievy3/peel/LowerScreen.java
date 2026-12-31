// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.app.Presentation;
import android.graphics.Point;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.util.DisplayMetrics;
import android.view.Display;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.WindowManager;

/** The second display of a device that has two: the lower panel is there, alone. */
class LowerScreen extends Presentation implements SurfaceHolder.Callback {
    private final PanelActivity activity;
    int width, height;

    LowerScreen(PanelActivity a, Display d) {
        super(a, d, R.style.Peel);
        activity = a;
        Point p = new Point();
        d.getRealSize(p);
        width = p.x; height = p.y;
        setCancelable(false);
    }

    static Display find(PanelActivity a) {
        int own = a.getWindowManager().getDefaultDisplay().getDisplayId();
        if (own != Display.DEFAULT_DISPLAY) return null;
        for (Display d : a.getSystemService(DisplayManager.class).getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION))
            if (d.getDisplayId() != own && d.isValid()) return d;
        return null;
    }

    /** Part of a handheld, and not a television or a projector: at most 10 inches. */
    static boolean builtIn(Display d) {
        DisplayMetrics m = new DisplayMetrics();
        d.getRealMetrics(m);
        // A wireless display has no size. Android then assumes a density that makes it look small.
        int low = Math.min(m.widthPixels, m.heightPixels), high = Math.max(m.widthPixels, m.heightPixels);
        float assumed = low * 320 / 1080f;
        if (Math.abs(m.xdpi - assumed) < 1 && Math.abs(m.ydpi - assumed) < 1 && high >= 1.7f * low) return false;
        return m.xdpi > 0 && m.ydpi > 0 && Math.hypot(m.widthPixels / m.xdpi, m.heightPixels / m.ydpi) <= 10;
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        SurfaceView v = new SurfaceView(getContext());
        v.getHolder().addCallback(this);
        setContentView(v);
        WindowManager.LayoutParams p = getWindow().getAttributes();
        p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        getWindow().setAttributes(p);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setLayout(-1, -1);
        PanelActivity.fullscreen(getWindow());
    }

    @Override public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (focus) PanelActivity.fullscreen(getWindow());
        activity.focusChanged();
    }

    @Override public void surfaceCreated(SurfaceHolder h) {}
    @Override public void surfaceChanged(SurfaceHolder h, int format, int w, int height) {
        width = w; this.height = height;
        activity.lowerReady(h.getSurface());
    }
    @Override public void surfaceDestroyed(SurfaceHolder h) { activity.lowerGone(); }

    // A touch here makes this the display that keys go to.
    @Override public boolean dispatchKeyEvent(KeyEvent e) { return activity.dispatchKeyEvent(e); }
    @Override public boolean dispatchGenericMotionEvent(MotionEvent e) { return activity.dispatchGenericMotionEvent(e); }

    private int pointer = -1;
    @Override public boolean dispatchTouchEvent(MotionEvent e) {
        int i = e.getActionIndex();
        switch (e.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN:
                if (pointer < 0 && PanelActivity.touch(1, 1, e.getX(i), e.getY(i))) pointer = e.getPointerId(i);
                break;
            case MotionEvent.ACTION_MOVE:
                i = e.findPointerIndex(pointer);
                if (pointer >= 0 && i >= 0) PanelActivity.touch(1, 2, e.getX(i), e.getY(i));
                break;
            case MotionEvent.ACTION_POINTER_UP:
                if (e.getPointerId(i) != pointer) break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL:
                if (pointer >= 0) PanelActivity.touch(1, 0, 0, 0);
                pointer = -1;
        }
        return true;
    }
}
