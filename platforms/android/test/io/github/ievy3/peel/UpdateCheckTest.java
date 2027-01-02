// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.ievy3.peel;

import java.nio.file.Files;
import java.nio.file.Paths;
import org.json.JSONException;

/** Which APK UpdateCheck finds in a list of releases. An argument is a saved list, its answer is only printed. */
public class UpdateCheckTest {
    private static final String HEX = "0123456789abcdef".repeat(4), URL = "https://github.com/ievy3/Peel/releases/download/";

    private static String file(String name, String more) {
        return "{\"name\":\"" + name + "\",\"state\":\"uploaded\",\"size\":31000000,\"browser_download_url\":\"https://elsewhere.test/x.apk\"" + more + "}";
    }
    private static String apk(String version) { return file("Peel-Android-v" + version + ".apk", ",\"digest\":\"sha256:" + HEX + "\""); }
    private static String release(String tag, String... files) { return "{\"tag_name\":\"" + tag + "\",\"draft\":false,\"assets\":[" + String.join(",", files) + "]}"; }
    private static void check(String installed, String line, String link, String... releases) throws JSONException {
        UpdateCheck.Answer a = UpdateCheck.answer("[" + String.join(",", releases) + "]", installed);
        if (!a.line.equals(line) || !String.valueOf(link).equals(String.valueOf(a.link)))
            throw new AssertionError(a.line + " " + a.link + " instead of " + line + " " + link);
    }

    public static void main(String[] args) throws Exception {
        final String none = null, size = " 31000000 sha256:" + HEX;
        String now = release("v0.3.6", file("Peel-3DS-v0.3.6-BananaOS-aarch64.zip", ""));
        String old = release("v0.3.5", file("Peel-3DS-v0.3.5-BananaOS-aarch64.zip", ""), apk("0.3.5-beta1"));
        check("0.3.5-beta1", "current v0.3.5-beta1", none, now, old);
        check("0.3.4", "available v0.3.5-beta1" + size, URL + "v0.3.5/Peel-Android-v0.3.5-beta1.apk", now, old);
        check("0.3.6-beta1", "current v0.3.5-beta1", none, now, old);
        check("0.3.5-beta1", "current -", none, now);
        check("0.3.5-beta1", "current -", none);
        // A final version is above its betas, and numbers are not text. The newest one may be anywhere.
        check("0.3.6-beta1", "available v0.3.6-beta2" + size, URL + "a/Peel-Android-v0.3.6-beta2.apk", release("b", apk("0.3.6-beta1")), release("a", apk("0.3.6-beta2")));
        check("0.3.6-beta9", "available v0.3.6" + size, URL + "a/Peel-Android-v0.3.6.apk", release("a", apk("0.3.6-beta10"), apk("0.3.6")));
        check("0.3.6", "current v0.3.6-beta2", none, release("a", apk("0.3.6-beta2")));
        check("0.3.9", "available v0.3.10" + size, URL + "a/Peel-Android-v0.3.10.apk", release("a", apk("0.3.10"), apk("0.3.9")));
        check("dev", "current v0.3.10", none, release("a", apk("0.3.10")));
        // Everything that is not a finished public APK.
        check("0.1.0", "current -", none, release("a", apk("0.3.6-debug"), apk("0.3.6-x86_64"), apk("0.3.6-beta1-unsigned"),
            file("Peel-Android-v0.3.6-source.tar.gz", ""), file("SHA256SUMS-Android", ""), file("xPeel-Android-v0.3.6.apk", "")));
        check("0.1.0", "current -", none, release("a", apk("0.3.6")).replace("uploaded", "starter"));
        check("0.1.0", "current -", none, release("a", apk("0.3.6")).replace("31000000", "12"));
        check("0.1.0", "current -", none, release("a", apk("0.3.6")).replace("\"draft\":false", "\"draft\":true"));
        check("0.1.0", "current -", none, release("../../other", apk("0.3.6")));
        for (String digest : new String[] {"", ",\"digest\":null", ",\"digest\":\"a b\""})
            check("0.1.0", "available v0.3.6 31000000 -", URL + "a/Peel-Android-v0.3.6.apk", release("a", file("Peel-Android-v0.3.6.apk", digest)));
        for (String broken : new String[] {"", "{}", "[{]", "[1]"}) {
            try { UpdateCheck.answer(broken, "0.1.0"); } catch (JSONException e) { continue; }
            throw new AssertionError(broken);
        }
        System.out.println("PASS newest APK: versions, other files, drafts, unfinished uploads, missing digest and broken lists");
        if (args.length > 0) System.out.println(UpdateCheck.answer(Files.readString(Paths.get(args[0])), args[1]).line);
    }
}
