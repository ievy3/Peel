#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run on Linux with python3 -B test-update.py. No network or device required."""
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

    def test_filter(self):
        items = [release("v0.1.9"), release("v0.1.10", True), release("v1.0.0", draft=True),
                 release("v2.0.0-test"), release("v3.0.0")]
        items[-1]["assets"][0]["digest"] = None
        self.assertEqual(u.resolve(items, True)[0], "v0.1.10")
        self.assertEqual(u.resolve(items, False)[0], "v0.1.9")
        self.assertIsNone(u.resolve([release("v0.1.3", True)], False))
        self.assertLess(u.number("v0.1.4-dev"), u.number("v0.1.4"))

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


if __name__ == "__main__":
    unittest.main()
