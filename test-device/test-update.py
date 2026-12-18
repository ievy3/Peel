#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run on Linux with python3 -B test-update.py. Requires a C++17 compiler. No network or device required."""
import fcntl
import io
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch
import zipfile

import update as u


def release(tag, preview=False, draft=False):
    return dict(tag_name=tag, prerelease=preview, draft=draft, assets=[dict(
        name=f"Peel-3DS-{tag}-BananaOS-aarch64.zip", state="uploaded",
        digest="sha256:" + "a"*64, size=100)])


class Tests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.app = self.root / "app"
        self.work = self.root / "work"
        self.work.mkdir()
        self.new = self.root / "candidate"
        self.previous = self.work / "previous"
        for d, tag in ((self.app, "v0.1.4"), (self.new, "v0.1.5"), (self.previous, "v0.1.3")):
            f = d / u.MANIFEST
            f.parent.mkdir(parents=True)
            f.write_text(json.dumps({"release": tag}))
            exe = d / "library"
            exe.write_text("#!/bin/sh\necho " + tag + " > selected\n")
            exe.chmod(0o755)
        sync = patch.object(u.os, "sync")
        sync.start()
        self.addCleanup(sync.stop)

    def artwork(self):
        files = {}
        for name, data in (("tile.png", b"pixel"), ("logo.png", b"smooth")):
            path = self.new / name
            path.write_bytes(data)
            files["../" + name] = u.sha(path)
        (self.new / u.MANIFEST).write_text(json.dumps({
            "release": "v0.2.9", "standalone_sha256": files}))
        return [self.root / "tiles/media" / k / "Peel 3DS.png" for k in ("box", "label")]

    def test_tile_install_and_legacy_restore(self):
        tiles = self.artwork()
        u.sync_artwork(self.new, self.root, legacy=True)
        self.assertTrue(all(t.read_bytes() == b"smooth" for t in tiles))
        u.sync_artwork(self.new, self.root)
        self.assertTrue(all(t.read_bytes() == b"pixel" for t in tiles))
        with patch.object(u.os, "replace") as replace:
            u.sync_artwork(self.new, self.root)
            replace.assert_not_called()
        u.sync_artwork(self.new, self.root, legacy=True)
        self.assertTrue(all(t.read_bytes() == b"smooth" for t in tiles))

    def test_preserve_custom_tiles_and_links(self):
        box, label = self.artwork()
        u.sync_artwork(self.new, self.root, legacy=True)
        box.write_bytes(b"custom")
        label.unlink()
        label.symlink_to(self.new / "logo.png")
        u.sync_artwork(self.new, self.root)
        self.assertEqual(box.read_bytes(), b"custom")
        self.assertTrue(label.is_symlink())
        self.assertEqual(label.read_bytes(), b"smooth")
        label.unlink()
        label.parent.rmdir()
        label.parent.symlink_to(self.work, target_is_directory=True)
        u.sync_artwork(self.new, self.root)
        self.assertFalse((self.work / label.name).exists())

    def test_bad_or_interrupted_artwork(self):
        tiles = self.artwork()
        u.sync_artwork(self.new, self.root, legacy=True)
        with patch.object(u.os, "replace", side_effect=OSError("no space")), self.assertRaises(OSError):
            u.sync_artwork(self.new, self.root)
        (self.new / "tile.png").write_bytes(b"invalid")
        with self.assertRaises(u.Failure):
            u.sync_artwork(self.new, self.root)
        for t in tiles:
            self.assertEqual(t.read_bytes(), b"smooth")
            self.assertEqual(list(t.parent.iterdir()), [t])

    def test_filter(self):
        items = [release("v0.1.9"), release("v0.1.10", True), release("v1.0.0", draft=True),
                 release("v2.0.0-test"), release("v3.0.0")]
        items[-1]["assets"][0]["digest"] = None
        self.assertEqual(u.resolve(items, True)[0], "v0.1.10")
        self.assertEqual(u.resolve(items, False)[0], "v0.1.9")
        self.assertIsNone(u.resolve([release("v0.1.3", True)], False))
        self.assertLess(u.number("v0.1.4-dev"), u.number("v0.1.4"))

    def test_minor_upgrade_after_double_digit_patch(self):
        items = [release("v0.1.10", True), release("v0.2.0", True), release("v0.2.0-dev")]
        self.assertEqual(u.resolve(items, True)[0], "v0.2.0")
        self.assertIsNone(u.resolve(items, False))
        self.assertLess(u.number("v0.1.10"), u.number("v0.2.0-dev"))
        self.assertLess(u.number("v0.2.0-dev"), u.number("v0.2.0"))

    def test_022_prerelease(self):
        items = [release("v0.2.1", True), release("v0.2.2", True), release("v0.2.3-dev")]
        self.assertEqual(u.resolve(items, True)[0], "v0.2.2")
        self.assertIsNone(u.resolve(items, False))
        for old in ("v0.2.1-dev", "v0.2.1", "v0.2.2-dev"):
            self.assertLess(u.number(old), u.number("v0.2.2"))

    def test_023_prerelease(self):
        items = [release("v0.2.2", True), release("v0.2.3", True), release("v0.2.4-dev")]
        self.assertEqual(u.resolve(items, True)[0], "v0.2.3")
        self.assertIsNone(u.resolve(items, False))
        self.assertLess(u.number("v0.2.2"), u.number("v0.2.3"))

    def test_plugin_development_build(self):
        items = [release("v0.2.3", True), release("v0.2.4", True), release("v0.2.5-dev")]
        self.assertEqual(u.resolve(items, True)[0], "v0.2.4")
        self.assertLess(u.number("v0.2.3"), u.number("v0.2.4-dev"))
        self.assertLess(u.number("v0.2.4-dev"), u.number("v0.2.4"))

    def test_font_development_build(self):
        self.assertLess(u.number("v0.2.2"), u.number("v0.2.3-dev"))
        self.assertLess(u.number("v0.2.3-dev"), u.number("v0.2.3"))

    def test_dev_build_can_upgrade(self):
        self.assertLess(u.number("v0.1.5-dev+local"), u.number("v0.1.5"))
        self.assertLess(u.number("v0.1.4"), u.number("v0.1.5-dev"))

    def test_notes_preview(self):
        import io
        data = b"v0.1.7\nnew\tPreview\n"
        with patch.object(u, "APP", self.app), patch.object(u, "get", return_value=[data]) as fetch, \
                patch.object(u.sys, "stdout", buffer=io.BytesIO()) as output:
            u.run(["notes", "v0.1.7"])
            self.assertEqual(output.buffer.getvalue(), data)
            fetch.assert_called_once_with(f"https://raw.githubusercontent.com/{u.REPO}/v0.1.7/test-device/whats-new.tsv", 16384)
            with self.assertRaisesRegex(u.Failure, "invalid"):
                u.run(["notes", "v0.1.8"])
            for invalid in ("v0.1.3", "v0.1.7/other", "v0.1.8-dev"):
                with self.assertRaisesRegex(u.Failure, "invalid"):
                    u.run(["notes", invalid])
            self.assertEqual(fetch.call_count, 2)
        self.assertEqual(u.version(self.app), "v0.1.4")

    def test_digest(self):
        with patch.object(u, "get", return_value=[b"bad"]):
            with self.assertRaisesRegex(u.Failure, "invalid"):
                u.download(("v0.1.5", 3, "a"*64), self.work)
        self.assertEqual(u.version(self.app), "v0.1.4")

    def test_download_resume(self):
        data = b"abcdef"
        asset = ("v0.2.10",len(data),u.hashlib.sha256(data).hexdigest())
        def interrupted(*args):
            yield data[:3]
            raise u.Failure("network")
        with patch.object(u,"get",interrupted), self.assertRaisesRegex(u.Failure,"network"):
            u.download(asset, self.work)
        partial = self.root / f"download-{asset[2]}.part"
        self.assertEqual(partial.read_bytes(),data[:3])
        with patch.object(u,"get",return_value=[data[3:]]) as fetch, \
             patch.object(u,"extract"), patch.object(u,"validate"):
            u.download(asset,self.work)
        self.assertEqual(fetch.call_args.args[-1],3)
        self.assertFalse(partial.exists())
        self.assertEqual((self.work/"package.zip").read_bytes(),data)

    def test_download_invalid_prefix_and_unsupported_range(self):
        data = b"newzip"
        asset = ("v0.2.10",len(data),u.hashlib.sha256(data).hexdigest())
        partial = self.root / f"download-{asset[2]}.part"
        for reply in [u.Failure("range"),[data[3:]]]:
            partial.write_bytes(b"old")
            with patch.object(u,"get",side_effect=[reply,[data]]) as fetch, \
                 patch.object(u,"extract"), patch.object(u,"validate"):
                u.download(asset,self.work)
            self.assertEqual([call.args[-1] for call in fetch.call_args_list],[3,0])
            self.assertEqual((self.work/"package.zip").read_bytes(),data)

    def test_download_curl_timeouts(self):
        with patch.object(u.subprocess,"Popen") as proc:
            child=proc.return_value.__enter__.return_value
            child.stdout=io.BytesIO(b"def")
            child.wait.return_value=0
            self.assertEqual(b"".join(u.get("https://example.invalid",6,True,3)),b"def")
            args=proc.call_args.args[0]
            self.assertNotIn("--max-time",args)
            self.assertIn("--speed-time",args)
            self.assertEqual(args[args.index("--continue-at")+1],"3")
            child.wait.return_value=33
            with self.assertRaisesRegex(u.Failure,"range"):
                list(u.get("https://example.invalid",6,True,3))

    def test_changed(self):
        with patch.object(u, "APP", self.app), patch.object(u, "WORK", self.work), \
                patch.object(u, "latest", return_value=("v0.1.5", 100, "a"*64)):
            with self.assertRaisesRegex(u.Failure, "changed"):
                u.run(["install", "1", "v0.1.5", "100", "b"*64])

    def test_paths(self):
        for name in ("../oops", "/etc/foo", "runtime/../file", "foo\\bar", "x./f"):
            with zipfile.ZipFile(self.root / "bad.zip", "w") as f:
                f.writestr(u.PREFIX + name, b"test")
            with self.assertRaises(u.Failure):
                u.extract(self.root / "bad.zip", self.root / "output")
        self.assertFalse((self.root / "oops").exists())

    def test_switch_failure(self):
        # Fail just the final rename. The active and previous slots must both survive.
        original = Path.rename
        def inject(src, dst):
            if src == self.new:
                raise OSError("interrupted")
            return original(src, dst)
        with patch.object(Path, "rename", inject), self.assertRaises(OSError):
            u.switch(self.app, self.work, self.new)
        self.assertEqual(u.version(self.app), "v0.1.4")
        self.assertEqual(u.version(self.previous), "v0.1.3")
        self.assertFalse((self.work / "pending").exists())

    def first_frame(self, updated=True):
        helper = self.root / "first-frame"
        if not helper.exists():
            subprocess.run(["c++", "-std=c++17", "-I", str(Path(__file__).resolve().parent),
                            "-x", "c++", "-", "-o", str(helper)], input=(
                '#include "update-backup.h"\n'
                "int main(int argc, char** argv) { peel::finishUpdate(argv[1], argc==3); }"
            ), text=True, check=True)
        subprocess.run([helper, self.work] + (["updated"] if updated else []), check=True)

    def test_one_backup_across_upgrades_and_restore(self):
        retired = self.work / "retired"
        saves = self.root / "save"
        saves.write_text("intact")
        for version in ("v0.1.5", "v0.1.6", "v0.1.7"):
            self.new.mkdir(exist_ok=True)
            (self.new / "library").touch()
            metadata = self.new / u.MANIFEST
            metadata.parent.mkdir(exist_ok=True)
            metadata.write_text(json.dumps({"release": version}))
            old = u.version(self.app)
            u.switch(self.app, self.work, self.new)
            self.assertTrue(retired.is_dir())
            self.first_frame(updated=False)
            self.assertTrue((self.work / "pending").exists())
            self.assertTrue(retired.is_dir())
            self.first_frame()
            self.assertFalse((self.work / "pending").exists())
            self.assertFalse(retired.exists())
            self.assertEqual(u.version(self.previous), old)
        for current, backup in (("v0.1.6","v0.1.7"), ("v0.1.7","v0.1.6")):
            u.switch(self.app, self.work, self.previous)
            self.first_frame()
            self.assertEqual((u.version(self.app), u.version(self.previous)), (current, backup))
            self.assertFalse(retired.exists())
        self.assertEqual(saves.read_text(), "intact")

    def test_cleanup_respects_lock_and_retries(self):
        u.switch(self.app, self.work, self.new)
        retired = self.work / "retired"
        with (self.work / "lock").open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            self.first_frame()
            self.assertFalse((self.work / "pending").exists())
            self.assertTrue(retired.exists())
        self.first_frame(updated=False)
        self.assertFalse(retired.exists())
        self.assertEqual(u.version(self.previous), "v0.1.4")

    def test_cleanup_ignores_unrecognized_directory_and_link(self):
        retired = self.work / "retired"
        retired.mkdir()
        (retired / "unrelated").touch()
        self.first_frame(updated=False)
        self.assertTrue((retired / "unrelated").exists())
        retired.rename(self.root / "other")
        retired.symlink_to(self.app, target_is_directory=True)
        self.first_frame(updated=False)
        self.assertTrue(retired.is_symlink())
        self.assertEqual(u.version(self.app), "v0.1.4")

    def test_tidy_removes_leftovers_and_keeps_installations(self):
        for name in ("stage-abc_1234", "stage-def12345", "failed-1700000000-11", "failed-1700000009-12",
                     "stage-keep", "failed-user-backup"):
            (self.work / name / "runtime").mkdir(parents=True)
            (self.work / name / "runtime" / "big").write_text("x")
        (self.work / "stage-link").symlink_to(self.app, target_is_directory=True)
        (self.work / "stage-file").write_text("keep")
        u.tidy(self.work)
        left = sorted(p.name for p in self.work.iterdir())
        self.assertEqual(left, ["failed-1700000009-12", "failed-user-backup", "previous", "stage-file", "stage-keep", "stage-link"])
        self.assertEqual((u.version(self.app), u.version(self.previous)), ("v0.1.4", "v0.1.3"))

    def test_interrupted_restore_preserves_only_backup(self):
        retired = self.work/"retired"
        self.previous.rename(retired)
        self.first_frame(updated=False)
        self.assertEqual(u.version(self.previous), "v0.1.3")
        self.previous.rename(retired)
        with patch.object(Path, "write_text", side_effect=OSError("full")), self.assertRaises(OSError):
            u.switch(self.app, self.work, self.new)
        self.assertEqual(u.version(self.previous), "v0.1.3")
        self.assertEqual(u.version(self.app), "v0.1.4")

    def test_partial_swap_slot_does_not_block_updates(self):
        # A power cut while the old backup was being deleted leaves a folder
        # that is no longer an installation. The rollback copy is intact.
        retired = self.work/"retired"
        (retired/"runtime").mkdir(parents=True)
        (retired/"runtime"/"left").write_text("x")
        (self.work/"stage-_retired").mkdir()
        u.switch(self.app, self.work, self.new)
        self.first_frame()
        self.assertEqual((u.version(self.app), u.version(self.previous)), ("v0.1.5", "v0.1.4"))
        self.assertFalse(retired.exists() or (self.work/"stage-_retired").exists())
        # A damaged previous beside a complete retired copy must not block
        # updates either. The complete copy becomes the rollback again.
        self.previous.rename(retired)
        (self.work/"previous"/"runtime").mkdir(parents=True)
        u.recover_backup(self.work)
        self.assertEqual(u.version(self.previous), "v0.1.4")
        self.assertFalse(retired.exists() or (self.work/"stage-_retired").exists())
        # With an update still waiting for its first frame nothing is touched.
        self.previous.rename(retired)
        (self.work/"previous").mkdir()
        (self.work/"pending").touch()
        u.recover_backup(self.work)
        self.assertEqual(u.version(retired), "v0.1.4")
        self.assertTrue((self.work/"previous").is_dir())

    def test_check_prunes_partial_downloads_and_artwork_skips_cleanup(self):
        keep, stale = self.work/f"download-{'a'*64}.part", self.work/f"download-{'b'*64}.part"
        other = self.work/"download-notes.part"
        leftover = self.work/"stage-abcdefgh"
        for f in (keep, stale, other):
            f.write_bytes(b"x")
        leftover.mkdir()
        with patch.object(u, "APP", self.app), patch.object(u, "WORK", self.work), \
                patch.object(u, "emit"), patch.object(u, "sync_artwork") as art:
            u.run(["artwork"])
            self.assertTrue(art.called and leftover.is_dir())
            with patch.object(u, "latest", return_value=("v0.1.5", 100, "a"*64)):
                u.run(["check", "1"])
            self.assertTrue(keep.exists() and other.exists() and not stale.exists() and not leftover.exists())
            with patch.object(u, "latest", return_value=("v0.1.4", 100, "a"*64)):
                u.run(["check", "1"])
            self.assertTrue(other.exists() and not keep.exists())

    def test_interrupted_restore_pending(self):
        retired = self.work/"retired"
        self.previous.rename(retired)
        pending = self.work/"pending"
        pending.touch()
        self.first_frame(updated=False)
        self.assertTrue(retired.is_dir())
        pending.unlink()
        u.switch(self.app,self.work,self.previous)
        self.assertEqual(u.version(self.app),"v0.1.3")
        self.assertEqual(u.version(self.previous),"v0.1.4")

    def test_boot_recovery(self):
        u.switch(self.app, self.work, self.new)
        self.assertEqual(u.version(self.app), "v0.1.5")
        self.assertEqual(u.version(self.previous), "v0.1.4")
        tile = Path(__file__).with_name("Peel 3DS.sh").read_text()
        tile = tile.replace("/data/store/apps/peel3ds", str(self.app))
        tile = tile.replace("/data/peel/updates", str(self.work)).replace("/data/peel", str(self.root))
        self.assertNotIn("/data/", tile)
        subprocess.run(["sh", "-ec", tile], check=True)
        self.assertEqual((self.app / "selected").read_text().strip(), "v0.1.4")

    def test_restore(self):
        u.switch(self.app, self.work, self.previous)
        self.assertEqual(u.version(self.app), "v0.1.3")
        self.assertEqual(u.version(self.previous), "v0.1.4")
        self.assertFalse((self.work / "pending").exists())

    def test_rebuilt_package_needs_local_name(self):
        import package as p
        base = self.root / "base.zip"
        with zipfile.ZipFile(base, "w") as z:
            z.writestr("x", b"")
        src = self.root / "src"
        src.mkdir()
        (src / "peel-runtime.json").write_text(json.dumps(
            {"version": "r29", "release": "v0.2.0", "builtin_keyblob": False}))
        name = f"Peel-3DS-{p.RELEASE}-BananaOS-aarch64.zip"
        with patch.object(p, "sha", return_value=p.BASE):
            with self.assertRaisesRegex(SystemExit, "rebuilt"):
                p.package(base, src, self.root / name, rebuilt=True)
            # A release build with the same name gets past the name checks.
            with self.assertRaises(Exception) as caught:
                p.package(base, src, self.root / name)
            self.assertNotIn("name", str(caught.exception))
        self.assertFalse((self.root / name).exists())


if __name__ == "__main__":
    unittest.main()
