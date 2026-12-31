// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.res.AssetManager;
import android.graphics.Color;
import android.net.LocalServerSocket;
import android.net.LocalSocket;
import android.net.LocalSocketAddress;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.system.Os;
import android.util.Log;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayDeque;
import java.util.Map;

/**
 * The dark page under the library and the game. It installs the scripts, starts them as the handheld's
 * menu would, and opens an Activity whenever they start the library or the frontend (host/proxy.c).
 */
public class HostActivity extends Activity {
    private static final String TAG = "Peel";
    // One launcher for the whole process, whatever Android does with this Activity.
    private static HostActivity current;
    private static Process launcher;
    private static boolean serving;
    private static LocalSocket listener;
    // The Activity that a script waits for. The socket goes away as soon as it has answered.
    private static String[] wanted;
    private static int tries;
    private static String failure; // the end of the log, until the player starts Peel again

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        // Android may open the app a second time over its running library or game.
        if (launcher != null && !isTaskRoot()) { finish(); return; }
        current = this;
    }

    @Override protected void onResume() {
        super.onResume();
        if (isFinishing()) return;
        current = this;
        resumed = true;
        // The app's folders are fixed to those of the device's first user.
        if (android.os.Process.myUid() / 100000 != 0) page(R.string.user_title, getString(R.string.user_text), R.string.close, this::finishAndRemoveTask);
        else if (!storage()) askStorage();
        else if (launcher == null && failure != null) stopped();
        else if (launcher == null) start();
        else open();
    }

    private void stopped() { page(R.string.stopped_title, failure, R.string.retry, this::start); }

    private boolean resumed;
    @Override protected void onPause() {
        resumed = false;
        super.onPause();
    }

    @Override protected void onDestroy() {
        if (current == this) current = null;
        super.onDestroy();
    }

    private void open() {
        // Android refuses this from the background, and a failed Activity leaves the script waiting.
        if (wanted == null || !new File(wanted[1]).exists()) return;
        if (++tries > 3) {
            launcher.destroyForcibly();
            return;
        }
        startActivity(new Intent(this, wanted[0].equals("ui") ? UiActivity.class : GameActivity.class)
            .putExtra("socket", wanted[1])
            .putExtra("run", new File(getFilesDir(), "run").getPath())
            .addFlags(Intent.FLAG_ACTIVITY_NO_ANIMATION));
    }

    private boolean storage() {
        if (Build.VERSION.SDK_INT >= 30) return Environment.isExternalStorageManager();
        return checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
    }

    private void askStorage() {
        page(R.string.storage_title, getString(R.string.storage_text), R.string.storage_button, () -> {
            if (Build.VERSION.SDK_INT < 30) {
                requestPermissions(new String[] {Manifest.permission.READ_EXTERNAL_STORAGE,
                    Manifest.permission.WRITE_EXTERNAL_STORAGE}, 1);
                return;
            }
            try {
                startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + getPackageName())));
            } catch (android.content.ActivityNotFoundException e) {
                startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
            }
        });
    }

    @Override public void onRequestPermissionsResult(int request, String[] names, int[] results) {
        super.onRequestPermissionsResult(request, names, results);
        // After "Don't ask again" Android refuses without a word. Only its settings can change that.
        if (names.length > 0 && !storage() && !shouldShowRequestPermissionRationale(Manifest.permission.WRITE_EXTERNAL_STORAGE))
            startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:" + getPackageName())));
    }

    private void page(int title, String text, int action, Runnable run) {
        float d = getResources().getDisplayMetrics().density;
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.CENTER);
        box.setPadding((int) (32 * d), (int) (32 * d), (int) (32 * d), (int) (32 * d));
        TextView head = new TextView(this), body = new TextView(this);
        head.setText(title);
        head.setTextSize(22);
        head.setTextColor(Color.rgb(0xf9, 0xf5, 0xec));
        body.setText(text);
        body.setTextSize(15);
        body.setTextColor(Color.rgb(0xb5, 0xb4, 0xbd));
        body.setPadding(0, (int) (12 * d), 0, (int) (24 * d));
        Button button = new Button(this);
        button.setText(action);
        button.setAllCaps(false);
        button.setOnClickListener(v -> run.run());
        box.addView(head);
        box.addView(body);
        box.addView(button, new LinearLayout.LayoutParams(-2, -2));
        setContentView(box);
        button.requestFocus();
    }

    private void start() {
        failure = null;
        setContentView(new android.view.View(this));
        final File app = new File(getFilesDir(), "app"), run = new File(getFilesDir(), "run");
        try {
            install(app);
            clear(run);
            for (String s : new String[] {"", "power/battery", "backlight", "banana/sd2"}) new File(run, s).mkdirs();
            sdCard(new File(run, "banana/sd2/roms"));
            for (String s : new String[] {"Peel", "roms/3ds"}) new File(Environment.getExternalStorageDirectory(), s).mkdirs();
            language(new File(Environment.getExternalStorageDirectory(), "Peel/system-settings"));
            serve(new File(run, "host"));
            ProcessBuilder b = new ProcessBuilder("/system/bin/sh", "-c", "exec ./library").directory(app);
            Map<String, String> env = b.environment();
            env.put("PEEL_ANDROID_RUN", run.getPath());
            env.put("TMPDIR", run.getPath());
            env.put("PATH", "/system/bin");
            env.remove("LD_LIBRARY_PATH");
            env.remove("LD_PRELOAD");
            final File log = new File(Environment.getExternalStorageDirectory(), "Peel/launcher.log");
            b.redirectErrorStream(true).redirectOutput(log).redirectInput(new File("/dev/null"));
            launcher = b.start();
            new Thread(() -> {
                int status = -1;
                try { status = launcher.waitFor(); } catch (InterruptedException e) { Log.w(TAG, e); }
                Log.i(TAG, "Launcher ended with " + status);
                final int result = status;
                runOnUiThread(() -> {
                    launcher = null;
                    if (result != 0) failure = tail(log);
                    HostActivity a = current;
                    if (a == null) return;
                    if (result == 0) a.finishAndRemoveTask();
                    else a.stopped();
                });
            }, "launcher").start();
        } catch (Exception e) {
            Log.e(TAG, "Start", e);
            failure = e.toString();
            stopped();
        }
    }

    private static String tail(File log) {
        ArrayDeque<String> lines = new ArrayDeque<>();
        try (BufferedReader r = Files.newBufferedReader(log.toPath(), StandardCharsets.ISO_8859_1)) {
            for (String s; (s = r.readLine()) != null; ) {
                lines.add(s);
                if (lines.size() > 8) lines.remove();
            }
        } catch (IOException e) { lines.add(e.toString()); }
        return String.join("\n", lines);
    }

    /** Each connection is one line of host/proxy.c: which Activity, and the socket it should call back. */
    private static synchronized void serve(File path) throws IOException {
        if (serving) return;
        final LocalSocket s = new LocalSocket();
        listener = s; // it closes the socket when it is collected
        s.bind(new LocalSocketAddress(path.getPath(), LocalSocketAddress.Namespace.FILESYSTEM));
        final LocalServerSocket server = new LocalServerSocket(s.getFileDescriptor());
        serving = true;
        new Thread(() -> {
            while (true) {
                try (LocalSocket c = server.accept()) {
                    String line = new BufferedReader(new InputStreamReader(c.getInputStream())).readLine();
                    if (line == null) continue;
                    final String[] words = line.split(" ", 2);
                    new android.os.Handler(android.os.Looper.getMainLooper()).post(() -> {
                        wanted = words;
                        tries = 0;
                        if (current != null && current.resumed) current.open(); // otherwise onResume does
                    });
                } catch (IOException e) { Log.w(TAG, "Activity request", e); }
            }
        }, "activities").start();
    }

    /** BananaOS keeps its language in this file. Here it is Android's. */
    private void language(File dir) throws IOException {
        java.util.Locale l = getResources().getConfiguration().getLocales().get(0);
        String name = "en";
        if (l.getLanguage().equals("ko")) name = "ko";
        if (l.getLanguage().equals("zh")) {
            boolean hant = l.getScript().equals("Hant") || l.getScript().isEmpty() && (l.getCountry().equals("TW") || l.getCountry().equals("HK"));
            name = hant ? "zh-hant" : "zh-cn";
        }
        dir.mkdirs();
        Files.write(new File(dir, "settings.conf").toPath(), ("language = " + name + "\n").getBytes());
    }

    private void sdCard(File note) throws IOException {
        for (File f : getExternalFilesDirs(null)) {
            if (f == null || !Environment.isExternalStorageRemovable(f)) continue;
            int cut = f.getPath().indexOf("/Android/");
            if (cut < 0) continue;
            Files.write(note.toPath(), (f.getPath().substring(0, cut) + "/roms\n").getBytes(StandardCharsets.UTF_8));
            return;
        }
    }

    private static void clear(File f) throws IOException {
        if (!Files.isSymbolicLink(f.toPath())) {
            File[] all = f.listFiles();
            if (all != null && !(serving && f.getName().equals("host"))) for (File c : all)
                if (!(serving && c.getName().equals("host"))) clear(c);
        }
        f.delete();
    }

    /** Copies the assets once per installed version. The programs are links into the app's library directory. */
    private void install(File app) throws Exception {
        long stamp = getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime;
        File mark = new File(getFilesDir(), "installed");
        String want = stamp + " " + getApplicationInfo().nativeLibraryDir;
        if (mark.exists() && new String(Files.readAllBytes(mark.toPath())).equals(want)) return;
        clear(app);
        copy(getAssets(), "app", app);
        String lib = getApplicationInfo().nativeLibraryDir + "/";
        new File(app, "runtime").mkdirs();
        Os.symlink(lib + "libpeel_proxy.so", app + "/library");
        Os.symlink(lib + "libpeel_proxy.so", app + "/runtime/peel");
        Os.symlink(lib + "libazahar_libretro.so", app + "/runtime/azahar_libretro.so");
        if (new File(lib + "libazahar_vulkan_libretro.so").exists())
            Os.symlink(lib + "libazahar_vulkan_libretro.so", app + "/runtime/azahar_vulkan_libretro.so");
        Files.write(mark.toPath(), want.getBytes());
    }

    private static void copy(AssetManager assets, String from, File to) throws IOException {
        String[] names = assets.list(from);
        if (names != null && names.length > 0) {
            to.mkdirs();
            for (String n : names) copy(assets, from + "/" + n, new File(to, n));
            return;
        }
        try (InputStream in = assets.open(from); OutputStream out = new FileOutputStream(to)) {
            byte[] b = new byte[65536];
            for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n);
        }
    }
}
