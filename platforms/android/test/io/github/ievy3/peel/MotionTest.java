// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import java.util.Arrays;

/** The axes of Motion against the signs of src/runtime/tilt.h, and the size of an imported picture. */
public class MotionTest {
    private static void check(boolean ok) { if (!ok) throw new AssertionError(); }
    private static final float G = 9.80665f;

    /** What a sensor of the phone gives for a vector in the axes of the picture, which is turned by rotation. */
    private static float[] phone(int rotation, float right, float up, float out) {
        // The side of the picture that is up: 0 the phone's top, 1 its right side, 2 its bottom, 3 its left side.
        double a = Math.toRadians(90 * rotation);
        float c = Math.round(Math.cos(a)), s = Math.round(Math.sin(a));
        return new float[]{c * right + s * up, -s * right + c * up, out};
    }
    private static void expect(boolean turn, float right, float up, float out, float a, float b, float c) {
        for (int r = 0; r < 4; r++) {
            float[] v = new float[3];
            Motion.map(r, turn, phone(r, right, up, out), v);
            float[] want = {a, b, c};
            for (int i = 0; i < 3; i++) if (Math.abs(v[i] - want[i]) > 1e-5) throw new AssertionError(r + Arrays.toString(v));
        }
    }

    public static void main(String[] args) {
        float h = (float) Math.sqrt(0.5);
        // At rest a sensor gives the push that holds the phone: up, seen from the picture.
        expect(false, 0, 0, G, 0, -1, 0);                // flat on a table, as tilt_center
        expect(false, 0, G, 0, 0, 0, -1);                // upright
        expect(false, -h * G, 0, h * G, -h, -h, 0);      // right edge down: X below zero
        expect(false, h * G, 0, h * G, h, -h, 0);        // left edge down
        expect(false, 0, -h * G, h * G, 0, -h, h);       // top edge down: Z above zero
        expect(false, 0, h * G, h * G, 0, -h, -h);       // bottom edge down
        // Turning there, right-handed about the axes of the picture.
        expect(true, 0, 2, 0, 0, 0, 2);                  // right edge goes down: Z above zero
        expect(true, -2, 0, 0, 2, 0, 0);                 // top edge goes down: X above zero
        expect(true, 0, 0, 2, 0, 2, 0);                  // against the clock, seen from above
        // A turn of the phone moves the gravity it feels: d/dt g = -w x g, in the 3DS's axes too.
        for (int r = 0; r < 4; r++) {
            float[] w = new float[3], from = new float[3], to = new float[3];
            float t = 0.001f;
            Motion.map(r, true, phone(r, 0, 1, 0), w);
            Motion.map(r, false, phone(r, 0, 0, G), from);
            Motion.map(r, false, phone(r, (float) -Math.sin(t) * G, 0, (float) Math.cos(t) * G), to);
            float[] d = {-(w[1] * from[2] - w[2] * from[1]), -(w[2] * from[0] - w[0] * from[2]), -(w[0] * from[1] - w[1] * from[0])};
            for (int i = 0; i < 3; i++) check(Math.abs((to[i] - from[i]) / t - d[i]) < 0.01);
        }
        check(Arrays.equals(Picture.fit(640, 480, false), new int[]{640, 480}));
        check(Arrays.equals(Picture.fit(4000, 3000, true), new int[]{1280, 960}));
        check(Arrays.equals(Picture.fit(1080, 2400, false), new int[]{576, 1280}));
        check(Arrays.equals(Picture.fit(1, 40000, false), new int[]{1, 1280}));
        check(Picture.fit(12000, 9000, true) != null && Picture.fit(12000, 9000, false) == null);
        check(Picture.fit(70000, 70000, true) == null && Picture.fit(0, 5, true) == null);
        System.out.println("PASS axes of the phone in four rotations, and the size of a picture");
    }
}
