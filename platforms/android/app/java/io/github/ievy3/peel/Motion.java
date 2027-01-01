// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.content.Context;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import java.util.function.IntSupplier;

/** The movement of the phone, as the 3DS in its place would feel it. */
class Motion implements SensorEventListener {
    interface Out { void put(boolean turn, float x, float y, float z); }

    private final SensorManager manager;
    private final Sensor pull, turn;
    private final IntSupplier rotation;
    private final Out out;
    private final float[] v = new float[3];
    private boolean listening;

    /** rotation: that of the picture, asked at each event because half a turn may come without a word from Android. */
    Motion(Context c, IntSupplier rotation, Out out) {
        manager = c.getSystemService(SensorManager.class);
        // Not the gravity sensor: games want to be shaken too.
        pull = manager == null ? null : manager.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
        turn = manager == null ? null : manager.getDefaultSensor(Sensor.TYPE_GYROSCOPE);
        this.rotation = rotation;
        this.out = out;
    }

    boolean exists() { return pull != null; }
    boolean turns() { return turn != null; }

    void listen(boolean on) {
        if (on == listening || pull == null) return;
        listening = on;
        if (!on) { manager.unregisterListener(this); return; }
        manager.registerListener(this, pull, 10000);
        if (turn != null) manager.registerListener(this, turn, 10000);
    }

    /**
     * The phone's axes are x to the right, y up and z out of the screen, for the way it was built to be held. The 3DS's
     * are left, out of the screen and up, for the picture as it is shown. It feels where things fall, in g, and not what
     * holds them, in m/s2. A turn is in rad/s on both.
     */
    static void map(int rotation, boolean turn, float[] in, float[] out) {
        float x, y, z = in[2];
        switch (rotation) { // Surface.ROTATION_...
            case 1: x = -in[1]; y = in[0]; break;
            case 2: x = -in[0]; y = -in[1]; break;
            case 3: x = in[1]; y = -in[0]; break;
            default: x = in[0]; y = in[1];
        }
        final float g = SensorManager.STANDARD_GRAVITY;
        out[0] = turn ? -x : x / g;
        out[1] = turn ? z : -z / g;
        out[2] = turn ? y : -y / g;
    }

    @Override public void onSensorChanged(SensorEvent e) {
        if (!listening || e.values.length < 3) return;
        boolean t = e.sensor.getType() == Sensor.TYPE_GYROSCOPE;
        map(rotation.getAsInt(), t, e.values, v);
        out.put(t, v[0], v[1], v[2]);
    }
    @Override public void onAccuracyChanged(Sensor s, int accuracy) {}
}
