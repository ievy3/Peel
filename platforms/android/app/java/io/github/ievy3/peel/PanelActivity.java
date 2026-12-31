// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.app.Activity;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.ServiceConnection;
import android.content.pm.ActivityInfo;
import android.content.res.Configuration;
import android.graphics.Rect;
import android.hardware.display.DisplayManager;
import android.hardware.input.InputManager;
import android.media.AudioManager;
import android.os.BatteryManager;
import android.os.Bundle;
import android.os.IBinder;
import android.util.Log;
import android.view.Display;
import android.view.DisplayCutout;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.Toast;
import java.io.File;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;

/** One window with both panels of the handheld. The program in it is started by host/host.cpp. */
abstract class PanelActivity extends Activity implements SurfaceHolder.Callback {
    static native void start(PanelActivity self, String socket, String run, boolean library, int w, int h, float hz);
    /** The running program belongs to this Activity from now on. */
    static native void adopt(PanelActivity self);
    static native void window(int which, Surface surface);
    static native void layout(int[] rects);
    static native void key(int code, boolean down);
    static native void axes(int first, float x, float y);
    /** Window coordinates, window 1 is on the second display. what: 0 up, 1 down, 2 moved. False when a new touch is beside the lower screen. */
    static native boolean touch(int window, int what, float x, float y);
    static native void release();
    /** Without a visible window the sound stops, so that the phone can sleep. */
    static native void shown(boolean on);
    static native void command(String line);

    abstract String library();
    abstract boolean game();

    private Controls controls;
    private FrameLayout root;
    private ScreenSheet sheet;
    private boolean started, bound;
    private final Rect cutout = new Rect();
    // A process runs one program and ends with it. Android may replace the Activity in between, for
    // example when the system's colours or the bold text setting change.
    private static PanelActivity owner;
    private static String running;
    private File run;

    private final ServiceConnection host = new ServiceConnection() {
        @Override public void onServiceConnected(android.content.ComponentName n, IBinder b) {}
        @Override public void onServiceDisconnected(android.content.ComponentName n) {}
    };
    private final BroadcastReceiver battery = new BroadcastReceiver() {
        @Override public void onReceive(Context c, Intent i) {
            int level = i.getIntExtra(BatteryManager.EXTRA_LEVEL, -1), scale = i.getIntExtra(BatteryManager.EXTRA_SCALE, 100);
            if (level < 0 || scale <= 0) return;
            write("power/battery/capacity", String.valueOf(level * 100 / scale));
            write("power/battery/type", "Battery");
        }
    };

    private void write(String name, String text) {
        try {
            File f = new File(run, name), t = new File(run, name + ".new");
            Files.write(t.toPath(), (text + "\n").getBytes());
            Files.move(t.toPath(), f.toPath(), StandardCopyOption.REPLACE_EXISTING);
        } catch (java.io.IOException e) { Log.w("Peel", e); }
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(null);
        String socket = getIntent().getStringExtra("socket");
        // Android opened an Activity again whose program has ended.
        final boolean adopts = socket != null && socket.equals(running);
        if (!adopts && (state != null || socket == null || !new File(socket).exists())) { finish(); return; }
        run = new File(getIntent().getStringExtra("run"));
        System.loadLibrary(library());
        bound = bindService(new Intent(this, HostService.class), host, BIND_AUTO_CREATE | BIND_IMPORTANT);
        if (game()) getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        setVolumeControlStream(AudioManager.STREAM_MUSIC);
        registerReceiver(battery, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
        FrameLayout root = new FrameLayout(this);
        SurfaceView panels = new SurfaceView(this);
        panels.getHolder().addCallback(this);
        controls = new Controls(this, game());
        root.addView(panels);
        root.addView(controls);
        this.root = root;
        controls.openScreens = this::openSheet;
        root.setOnApplyWindowInsetsListener((v, insets) -> {
            DisplayCutout c = insets.getDisplayCutout();
            if (c == null) cutout.setEmpty();
            else cutout.set(c.getSafeInsetLeft(), c.getSafeInsetTop(), c.getSafeInsetRight(), c.getSafeInsetBottom());
            controls.arrange(cutout);
            return insets;
        });
        setContentView(root);
        fullscreen();
        final PanelActivity before = owner;
        owner = this;
        if (adopts) {
            adopt(this);
            started = true;
            if (before != null) before.finish();
        }
        if (!game()) {
            String failed = new Drivers(this).dropFailed();
            if (failed != null) say(getString(R.string.driver_failed, failed));
        }
    }

    private LowerScreen lower;
    private final DisplayManager.DisplayListener displays = new DisplayManager.DisplayListener() {
        @Override public void onDisplayAdded(int id) { second(); }
        @Override public void onDisplayRemoved(int id) { second(); }
        @Override public void onDisplayChanged(int id) {}
    };
    private final InputManager.InputDeviceListener inputs = new InputManager.InputDeviceListener() {
        @Override public void onInputDeviceAdded(int id) {}
        @Override public void onInputDeviceChanged(int id) {}
        // A gamepad that is gone does not let go of its sticks.
        @Override public void onInputDeviceRemoved(int id) { letGo(); }
    };
    private void letGo() {
        if (!started) return;
        leftPull = rightPull = false;
        controls.release();
        release();
    }

    /** Shows or leaves the second display, as the device and the player's choice are now. */
    private void second() {
        Display d = visible ? LowerScreen.find(this) : null;
        int choice = controls.screens.two;
        if (d != null && (choice == 0 || choice < 0 && !LowerScreen.builtIn(d))) d = null;
        if (lower != null && (d == null || lower.getDisplay().getDisplayId() != d.getDisplayId())) {
            lower.dismiss();
            lower = null;
            if (visible) controls.lower(0, 0);
        }
        if (d != null && lower == null) {
            LowerScreen l = new LowerScreen(this, d);
            // Android closes it by itself when the display changes its size.
            l.setOnDismissListener(x -> { if (lower == l) { lower = null; second(); } });
            try { l.show(); lower = l; controls.lower(l.width, l.height); }
            catch (WindowManager.InvalidDisplayException e) { Log.w("Peel", e); }
        }
        if (visible && lower == null && controls.two()) controls.lower(0, 0);
        turn();
    }

    void lowerReady(Surface s) {
        controls.lower(lower.width, lower.height);
        if (owner != this) return;
        window(1, s);
        begin();
    }
    void lowerGone() { if (owner == this) window(1, null); }

    // A touch moves the focus from one of the two windows to the other. For a moment neither has it.
    void focusChanged() {
        if (root == null) return;
        root.removeCallbacks(unfocused);
        root.postDelayed(unfocused, 60);
    }
    private final Runnable unfocused = () -> {
        if (!hasWindowFocus() && (lower == null || !lower.getWindow().getDecorView().hasWindowFocus())) letGo();
    };

    private boolean visible;
    @Override protected void onStart() {
        super.onStart();
        if (controls == null) return;
        visible = true;
        if (owner == this) shown(true);
        getSystemService(DisplayManager.class).registerDisplayListener(displays, null);
        getSystemService(InputManager.class).registerInputDeviceListener(inputs, null);
        second();
    }

    @Override protected void onStop() {
        if (controls != null) {
            visible = false;
            if (owner == this) shown(false);
            getSystemService(DisplayManager.class).unregisterDisplayListener(displays);
            getSystemService(InputManager.class).unregisterInputDeviceListener(inputs);
            second();
        }
        super.onStop();
    }

    private void turn() {
        if (controls.two()) setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_USER_LANDSCAPE);
        else if (!game()) setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_FULL_USER);
        else setRequestedOrientation(new int[]{ActivityInfo.SCREEN_ORIENTATION_FULL_USER,
            ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE, ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT}[controls.screens.turn]);
    }

    private boolean keys;
    private void openSheet() {
        if (closeSheet()) return;
        keys = controls.screens.keys;
        sheet = new ScreenSheet(this, controls.screens, LowerScreen.find(this) != null, controls.two(),
            game() || !Drivers.possible() ? null : this::pickDriver, () -> {
            boolean two = controls.two();
            if (keys != controls.screens.keys && controls.screens.keys) controls.show(true);
            keys = controls.screens.keys;
            second();
            controls.arrange();
            if (two != controls.two()) { closeSheet(); openSheet(); }
        }, this::closeSheet, game() && !controls.two() ? () -> {
            closeSheet();
            command("MENU_OPEN"); // the game waits meanwhile
            controls.edit(new ButtonEditor(root, controls));
        } : null, !game());
        int width = Math.min(Math.round(320 * getResources().getDisplayMetrics().density), root.getWidth() * 9 / 10);
        // From the top: a row stays under the finger when the number of rows changes.
        FrameLayout.LayoutParams at = new FrameLayout.LayoutParams(width, -2, Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        at.topMargin = cutout.top + Math.round(8 * getResources().getDisplayMetrics().density);
        root.addView(sheet, at);
    }

    private static final int DRIVER = 1;
    private void pickDriver(android.net.Uri file) {
        if (file != null) { installDriver(file); return; }
        try {
            startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), DRIVER);
        } catch (android.content.ActivityNotFoundException e) { Log.w("Peel", e); }
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request == DRIVER && result == RESULT_OK && data != null && data.getData() != null) installDriver(data.getData());
    }

    private static final java.util.concurrent.atomic.AtomicBoolean installing = new java.util.concurrent.atomic.AtomicBoolean();
    private void installDriver(android.net.Uri file) {
        if (!installing.compareAndSet(false, true)) return;
        Toast.makeText(this, R.string.driver_installing, Toast.LENGTH_SHORT).show();
        new Thread(() -> {
            String said;
            Drivers d = new Drivers(this);
            try {
                String name = d.install(this, file);
                d.choose(name);
                said = getString(R.string.driver_ready, d.title(name));
            } catch (Drivers.Refused e) { said = getString(e.why); }
            catch (java.io.IOException | RuntimeException e) { Log.w("Peel", e); said = getString(R.string.driver_bad); }
            finally { installing.set(false); }
            String text = said;
            runOnUiThread(() -> { say(text); if (sheet != null) sheet.showDrivers(); });
        }).start();
    }

    private void say(String text) { Toast.makeText(this, text, Toast.LENGTH_LONG).show(); }

    private boolean closeSheet() {
        if (sheet == null) return false;
        root.removeView(sheet);
        sheet = null;
        return true;
    }

    @Override public void onConfigurationChanged(Configuration c) {
        super.onConfigurationChanged(c);
        if (sheet != null) sheet.fill();
        controls.edit(null);
    }

    private void fullscreen() { fullscreen(getWindow()); }
    static void fullscreen(Window w) {
        w.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
            | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }

    @Override public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (focus) fullscreen();
        else focusChanged();
    }

    @Override protected void onPause() {
        // The game waits in Peel's own menu until the player is back.
        if (started && game() && owner == this) command("MENU_OPEN");
        super.onPause();
    }

    @Override protected void onDestroy() {
        if (bound) { unregisterReceiver(battery); unbindService(host); bound = false; }
        if (owner == this) owner = null;
        super.onDestroy();
    }

    @Override public void surfaceCreated(SurfaceHolder h) {}
    @Override public void surfaceChanged(SurfaceHolder h, int format, int w, int height) {
        if (owner != this) return;
        controls.arrange(cutout);
        window(0, h.getSurface());
        ready = true;
        begin();
    }

    private boolean ready;
    private void begin() {
        // With two displays the panels get the size that fits both, so wait for the lower one.
        if (started || !ready || lower != null && !lower.isShowing()) return;
        started = true;
        running = getIntent().getStringExtra("socket");
        // Peel's panels are 4:3. Text and the game's frame are drawn at the size they have on this screen.
        int panel = Math.max(640, Math.min(1280, controls.pageWidth())) & ~15;
        float hz = getWindowManager().getDefaultDisplay().getRefreshRate();
        start(this, getIntent().getStringExtra("socket"), run.getPath(), !game(), panel, panel * 3 / 4, hz);
    }
    @Override public void surfaceDestroyed(SurfaceHolder h) { if (owner == this) window(0, null); }

    /** Called on the program's thread right before the process ends. */
    void onExit() {
        window(0, null);
        window(1, null);
        finish();
        overridePendingTransition(0, 0);
    }

    /** Peel's menu or another page has covered the game, or has gone. */
    void onPage(boolean on) { runOnUiThread(() -> { if (controls != null) controls.page(on); }); }

    /** Peel's volume row: percent of the media volume after a step up, down or none. */
    int onVolume(int step) {
        AudioManager a = getSystemService(AudioManager.class);
        if (step != 0) a.adjustStreamVolume(AudioManager.STREAM_MUSIC,
            step > 0 ? AudioManager.ADJUST_RAISE : AudioManager.ADJUST_LOWER, 0);
        return Math.round(100f * a.getStreamVolume(AudioManager.STREAM_MUSIC) / a.getStreamMaxVolume(AudioManager.STREAM_MUSIC));
    }

    // Gamepads. The letters count, not the places: "A" is A, as on the 3DS and in Peel's hints.
    private static int button(int code) {
        switch (code) {
            case KeyEvent.KEYCODE_BUTTON_A: case KeyEvent.KEYCODE_ENTER: case KeyEvent.KEYCODE_DPAD_CENTER: return Controls.A;
            case KeyEvent.KEYCODE_BUTTON_B: case KeyEvent.KEYCODE_ESCAPE: return Controls.B;
            case KeyEvent.KEYCODE_BUTTON_X: return Controls.X;
            case KeyEvent.KEYCODE_BUTTON_Y: return Controls.Y;
            case KeyEvent.KEYCODE_BUTTON_L1: return Controls.L;
            case KeyEvent.KEYCODE_BUTTON_R1: return Controls.R;
            case KeyEvent.KEYCODE_BUTTON_L2: return Controls.ZL;
            case KeyEvent.KEYCODE_BUTTON_R2: return Controls.ZR;
            case KeyEvent.KEYCODE_BUTTON_SELECT: return Controls.SELECT;
            case KeyEvent.KEYCODE_BUTTON_START: return Controls.START;
            case KeyEvent.KEYCODE_BUTTON_MODE: case KeyEvent.KEYCODE_MENU: return Controls.F;
            case KeyEvent.KEYCODE_BUTTON_THUMBL: return Controls.L3;
            case KeyEvent.KEYCODE_BUTTON_THUMBR: return Controls.R3;
            case KeyEvent.KEYCODE_DPAD_UP: return Controls.UP;
            case KeyEvent.KEYCODE_DPAD_DOWN: return Controls.UP + 1;
            case KeyEvent.KEYCODE_DPAD_LEFT: return Controls.UP + 2;
            case KeyEvent.KEYCODE_DPAD_RIGHT: return Controls.UP + 3;
        }
        return 0;
    }

    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        if (!started) return super.dispatchKeyEvent(e);
        boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
        // The system's Back gesture. A gamepad's B arrives as BUTTON_B first and is not repeated here.
        if (e.getKeyCode() == KeyEvent.KEYCODE_BACK) {
            if (e.getRepeatCount() > 0) return true;
            if (sheet != null) { if (!down) closeSheet(); return true; }
            if (controls.editing()) { if (!down) controls.edit(null); return true; }
            if (!game()) key(Controls.B, down);
            else if (!down) command("MENU_TOGGLE");
            return true;
        }
        int code = button(e.getKeyCode());
        if (code == 0) return super.dispatchKeyEvent(e);
        if (e.getRepeatCount() == 0) {
            if (e.isFromSource(InputDevice.SOURCE_GAMEPAD)) controls.show(false);
            key(code, down);
        }
        return true;
    }

    private boolean leftPull, rightPull;
    @Override public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if (!started || !e.isFromSource(InputDevice.SOURCE_JOYSTICK) || e.getActionMasked() != MotionEvent.ACTION_MOVE)
            return super.dispatchGenericMotionEvent(e);
        float x = e.getAxisValue(MotionEvent.AXIS_X), y = e.getAxisValue(MotionEvent.AXIS_Y);
        float rx = e.getAxisValue(MotionEvent.AXIS_Z), ry = e.getAxisValue(MotionEvent.AXIS_RZ);
        if (Math.abs(x) + Math.abs(y) + Math.abs(rx) + Math.abs(ry) > 0.5f) controls.show(false);
        axes(0x00, x, y);
        axes(0x03, rx, ry);
        axes(0x10, Math.round(e.getAxisValue(MotionEvent.AXIS_HAT_X)), Math.round(e.getAxisValue(MotionEvent.AXIS_HAT_Y)));
        boolean l = Math.max(e.getAxisValue(MotionEvent.AXIS_LTRIGGER), e.getAxisValue(MotionEvent.AXIS_BRAKE)) > 0.4f;
        boolean r = Math.max(e.getAxisValue(MotionEvent.AXIS_RTRIGGER), e.getAxisValue(MotionEvent.AXIS_GAS)) > 0.4f;
        if (l != leftPull) key(Controls.ZL, leftPull = l);
        if (r != rightPull) key(Controls.ZR, rightPull = r);
        return true;
    }
}
