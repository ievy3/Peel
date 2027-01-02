// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.content.ContentResolver;
import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.graphics.Bitmap;
import android.graphics.ColorSpace;
import android.graphics.ImageDecoder;
import android.net.Uri;
import android.os.Environment;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;

/** A still picture for the 3DS's cameras, such as a QR code. Each one takes the place of the last. */
class Picture {
    private static final String NAME = "Peel picture.png"; // PEEL_CAMERA_FILE
    static final int SIDE = 1280; // the 3DS takes 640 by 480
    private static final long BYTES = 128L << 20;

    static File folder() { return new File(Environment.getExternalStorageDirectory(), "Peel/camera"); }

    /** Width and height to decode to, or null for a picture that would need too much memory. */
    static int[] fit(int w, int h, boolean jpeg) {
        // A JPEG is made smaller while it is read. Others may have to be read as a whole.
        if (w < 1 || h < 1 || (long) w * h > (jpeg ? 250_000_000L : 50_000_000L)) return null;
        float k = Math.min(1, SIDE / (float) Math.max(w, h));
        return new int[]{Math.max(1, Math.round(w * k)), Math.max(1, Math.round(h * k))};
    }

    /** Android turns the picture upright as the camera has noted it. */
    static void bring(Context c, Uri from) throws IOException {
        ContentResolver r = c.getContentResolver();
        try (AssetFileDescriptor f = r.openAssetFileDescriptor(from, "r")) {
            if (f == null || f.getLength() > BYTES) throw new IOException("Picture file");
        }
        Bitmap b = ImageDecoder.decodeBitmap(ImageDecoder.createSource(r, from), (d, info, source) -> {
            int[] size = fit(info.getSize().getWidth(), info.getSize().getHeight(), "image/jpeg".equals(info.getMimeType()));
            if (size == null) throw new IllegalArgumentException("Picture of " + info.getSize());
            d.setTargetSize(size[0], size[1]);
            d.setAllocator(ImageDecoder.ALLOCATOR_SOFTWARE);
            d.setTargetColorSpace(ColorSpace.get(ColorSpace.Named.SRGB));
        });
        File to = folder(), part = new File(to, ".picture.part"); // the game's list leaves out names with a dot
        to.mkdirs();
        try {
            try (OutputStream out = new FileOutputStream(part)) {
                if (!b.compress(Bitmap.CompressFormat.PNG, 100, out)) throw new IOException("PNG");
            }
            Files.move(part.toPath(), new File(to, NAME).toPath(), StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING);
        } finally {
            b.recycle();
            part.delete();
        }
    }
}
