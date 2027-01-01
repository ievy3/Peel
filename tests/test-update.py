#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run on Linux with python3 -B tests/test-update.py. Requires a C++17 compiler and OpenSSL 3. No network or device required."""
import base64
import fcntl
import io
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch
import zipfile

ROOT = Path(__file__).resolve().parents[1]
APP_DIR = ROOT / "test-device"
sys.path.insert(0, str(APP_DIR))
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

    def test_launcher_title_only_replaces_stock_name(self):
        other = b'<game><path>./Other.sh</path><name>Peel 3DS</name></game>'
        data = (b'<?xml version="1.0" encoding="UTF-8"?>\r\n<gameList><!-- shared -->\r\n'
                + other + b'<game><name>Peel 3DS</name><path>./Peel 3DS.sh</path>'
                b'<desc>one &amp; two</desc></game>\r\n</gameList>')
        expected = data.replace(b'Peel 3DS</name><path>', b'Peel</name><path>')
        self.assertEqual(u.launcher_xml(data), expected)
        self.assertEqual(u.launcher_xml(expected), expected)
        custom = data.replace(b'Peel 3DS</name>', b'Personal &amp; private</name>')
        self.assertEqual(u.launcher_xml(custom), custom)
        duplicate = data.replace(b'Other.sh', b'Peel 3DS.sh')
        self.assertEqual(u.launcher_xml(duplicate), duplicate)

    def test_launcher_missing_metadata(self):
        from xml.etree import ElementTree as ET
        for data in (None, b'<gameList/>', b'<gameList></gameList>',
                     b'<gameList><game><path>Peel 3DS.sh</path><name /></game></gameList>',
                     b'<gameList><game><path>./Peel 3DS.sh</path></game></gameList>'):
            with self.subTest(data=data):
                result = u.launcher_xml(data)
                self.assertEqual(u.launcher_xml(result), result)
                game, = ET.fromstring(result).findall("game")
                self.assertEqual(game.findtext("name"), "Peel")
                self.assertIn(game.findtext("path"), ("./Peel 3DS.sh", "Peel 3DS.sh"))

    def test_launcher_title_first_frame(self):
        store = self.root / "store"
        app = store / "apps/peel3ds"
        app.mkdir(parents=True)
        (app / u.MANIFEST).parent.mkdir()
        (app / u.MANIFEST).write_text(json.dumps({"release": "v0.3.1"}))
        folder = store / "tiles"
        folder.mkdir()
        script = folder / "Peel 3DS.sh"
        script.write_bytes(b"original")
        xml = folder / "gamelist.xml"
        stamp = self.work / "launcher-title-v1"
        with patch.object(u, "APP", app), patch.object(u, "WORK", self.work), patch.object(u, "sync_artwork") as art:
            (self.work / "pending").touch()
            with self.assertRaises(u.Failure):
                u.run(["launcher-title"])
            self.assertFalse(xml.exists() or stamp.exists())
            (self.work / "pending").unlink()
            u.run(["launcher-title"])
            art.assert_not_called()
            self.assertIn(b"<name>Peel</name>", xml.read_bytes())
            self.assertTrue(stamp.is_file())
            xml.write_bytes(xml.read_bytes().replace(b"Peel</", b"Peel 3DS</"))
            u.run(["artwork"])
            art.assert_called_once()
            self.assertIn(b"<name>Peel</name>", xml.read_bytes())
            self.assertEqual(script.read_bytes(), b"original")

    def test_launcher_title_preserves_shared_file_on_failure(self):
        folder = self.root / "tiles"
        folder.mkdir()
        path = folder / "gamelist.xml"
        (folder / "Peel 3DS.sh").touch()
        for bad in (b"<gameList>", b"<not-a-list/>", b'<!DOCTYPE gameList><gameList/>'):
            path.write_bytes(bad)
            u.sync_launcher_title(self.root, self.work)
            self.assertEqual(path.read_bytes(), bad)
        path.write_bytes(b"<gameList/>")
        with patch.object(u.os, "replace", side_effect=OSError("no space")), self.assertRaises(OSError):
            u.sync_launcher_title(self.root, self.work)
        self.assertEqual(path.read_bytes(), b"<gameList/>")
        self.assertEqual(len(list(folder.iterdir())), 2)
        path.rename(self.root / "other")
        path.symlink_to(self.root / "other")
        u.sync_launcher_title(self.root, self.work)
        self.assertTrue(path.is_symlink())
        self.assertEqual(path.read_bytes(), b"<gameList/>")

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

    def test_published_notes_path(self):
        # Installed versions fetch this exact path from the selected Git tag.
        import package
        tag = package.RELEASE.removesuffix("-dev")
        notes = (ROOT / "test-device/whats-new.tsv").read_bytes()
        self.assertLessEqual(len(notes), 16384)
        self.assertEqual(notes.decode("utf-8").splitlines()[0], tag)
        with patch.object(u, "APP", self.app), patch.object(u, "get", return_value=[notes]) as fetch, \
                patch.object(u.sys, "stdout", buffer=io.BytesIO()) as output:
            u.run(["notes", tag])
            fetch.assert_called_once_with(f"https://raw.githubusercontent.com/{u.REPO}/{tag}/test-device/whats-new.tsv", 16384)
            self.assertEqual(output.buffer.getvalue(), notes)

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

    def test_channels_choose_from_mixed_releases(self):
        items = [release("v0.2.9"), release("v0.2.10", True), release("v0.3.0", True),
                 release("v0.2.11"), release("v0.4.0", draft=True)]
        self.assertEqual(u.resolve(items, True)[0], "v0.3.0")    # Beta: newest of all
        self.assertEqual(u.resolve(items, False)[0], "v0.2.11")  # Stable: full releases only
        only_pre = [release("v0.2.9", True), release("v0.2.10", True)]
        self.assertIsNone(u.resolve(only_pre, False))
        self.assertEqual(u.resolve(only_pre, True)[0], "v0.2.10")

    def check(self, current, best, channel):
        (self.app / u.MANIFEST).write_text(json.dumps({"release": current}))
        lines = []
        with patch.object(u, "APP", self.app), patch.object(u, "WORK", self.work), \
                patch.object(u, "emit", side_effect=lambda *a: lines.append(a)), \
                patch.object(u, "latest", return_value=best) as fetch:
            u.run(["check", channel])
        fetch.assert_called_once_with(channel == "1")
        return lines

    def test_check_reports_channel_results_without_downgrade(self):
        newer = ("v0.2.11", 100, "a"*64)
        self.assertEqual(self.check("v0.2.10", newer, "0"), [("available", "v0.2.11", 100, "a"*64)])
        # Stable has no full release yet: say so instead of a network error or another channel.
        self.assertEqual(self.check("v0.2.10", None, "0"), [("current", "-", "none")])
        self.assertEqual(self.check("v0.2.10", None, "1"), [("current", "-", "none")])
        # Beta -> Stable while the installed beta is newer: nothing offered, the reason is "older".
        self.assertEqual(self.check("v0.3.0", ("v0.2.11", 100, "a"*64), "0"),
                         [("current", "v0.2.11", "older")])
        self.assertEqual(self.check("v0.2.11", newer, "0"), [("current", "v0.2.11", "same")])
        self.assertEqual(self.check("v0.2.11-dev", newer, "0"), [("available", "v0.2.11", 100, "a"*64)])

    def test_missing_update_zip_is_not_an_empty_channel(self):
        for key, value in (("assets", []), ("state", "new"), ("name", "source.zip"),
                           ("digest", None), ("size", None), ("size", u.LIMIT+1)):
            item = release("v0.2.11")
            if key == "assets":
                item[key] = value
            else:
                item["assets"][0][key] = value
            for channel in ("0", "1"):
                with self.subTest(key=key, channel=channel), patch.object(u, "APP", self.app), \
                        patch.object(u, "WORK", self.work), patch.object(u, "get", return_value=[json.dumps([item]).encode()]), \
                        patch.object(u, "emit") as emit, patch.object(u, "download") as download:
                    with self.assertRaisesRegex(u.Failure, "unavailable"):
                        u.run(["check", channel])
                    emit.assert_not_called()
                    with self.assertRaisesRegex(u.Failure, "unavailable"):
                        u.run(["install", channel, "v0.2.11", "100", "a"*64])
                    download.assert_not_called()

    def test_empty_channel_and_mixed_assets(self):
        preview = release("v0.2.12", True)
        with patch.object(u, "get", return_value=[json.dumps([release("v0.3.0", draft=True), preview]).encode()]):
            self.assertIsNone(u.latest(False))
            self.assertEqual(u.latest(True)[0], "v0.2.12")
        bad = dict(release("v0.2.11"), assets=[])
        with patch.object(u, "get", return_value=[json.dumps([bad, preview]).encode()]):
            with self.assertRaisesRegex(u.Failure, "unavailable"):
                u.latest(False)
            self.assertEqual(u.latest(True)[0], "v0.2.12")
        with patch.object(u, "get", return_value=[json.dumps([bad, release("v0.2.10")]).encode()]):
            self.assertEqual(u.latest(False)[0], "v0.2.10")

    def test_install_recheck_refuses_same_or_lower_on_either_channel(self):
        for channel in ("0", "1"):
            for best in (("v0.1.4", 100, "a"*64), ("v0.1.3", 100, "a"*64), None):
                with patch.object(u, "APP", self.app), patch.object(u, "WORK", self.work), \
                        patch.object(u, "latest", return_value=best) as fetch, \
                        patch.object(u, "download") as download:
                    args = ["install", channel] + ([str(x) for x in best] if best else ["v0.1.5", "100", "a"*64])
                    with self.assertRaisesRegex(u.Failure, "changed"):
                        u.run(args)
                    fetch.assert_called_once_with(channel == "1")
                    download.assert_not_called()

    def test_install_recheck_uses_the_confirmed_channel(self):
        # Confirmed on Beta, but the same request on Stable no longer finds that pre-release.
        pre = [release("v0.1.5", True)]
        with patch.object(u, "APP", self.app), patch.object(u, "WORK", self.work), \
                patch.object(u, "get", return_value=iter([json.dumps(pre).encode()])), \
                patch.object(u, "download") as download:
            with self.assertRaisesRegex(u.Failure, "changed"):
                u.run(["install", "0", "v0.1.5", "100", "a"*64])
            download.assert_not_called()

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
            subprocess.run(["c++", "-std=c++17", "-I", str(ROOT / "src/library"),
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
        tile = (ROOT / "platforms/rgds/Peel 3DS.sh").read_text()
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
        src = self.root / "src"
        src.mkdir()
        (src / "peel-runtime.json").write_text(json.dumps(
            {"version": "r29", "release": "v0.2.0", "builtin_keyblob": False}))
        name = f"Peel-3DS-{p.RELEASE}-BananaOS-aarch64.zip"
        with self.assertRaisesRegex(SystemExit, "rebuilt"):
            p.package(src, self.root / name, rebuilt=True)
        # A release build with the same name gets past the name checks.
        with self.assertRaises(Exception) as caught:
            p.package(src, self.root / name)
        self.assertNotIn("name", str(caught.exception))
        self.assertFalse((self.root / name).exists())


    def cheat_app(self):
        app = self.root / "cheat-app"
        names = ("library", "run-peel", "runtime/peel", "runtime/azahar_libretro.so",
                 "runtime/azahar_dynamic_libretro.so", "runtime/mesa/libgallium-26.3.1.so", "tile.png", "logo.png",
                 "play.sh", "runtime/peel-cia", "runtime/menutrim", "runtime/core-options.cfg", "update.py",
                 "probe.3dsx", "runtime/mesa/libGLESv2.so.2", "NotoSansKR-600.ttf",
                 "runtime/licenses/Sharkive-GPL-3.0.txt")
        for name in names:
            (app / name).parent.mkdir(parents=True, exist_ok=True)
            (app / name).write_bytes(b"#!/bin/sh\nexit 0\n" if name == "library" else name.encode())
        (app / "library").chmod(0o755)
        db = app / "runtime/cheats.db"
        db.write_bytes(b"PEELCHT1" + bytes([1, 0, 0, 0]) + bytes(8) + b"20261219.1".ljust(16, b"\0") + bytes(76))
        h = lambda name: u.sha(app / name)
        standalone = {"../" + n: h(n) for n in ("library", "run-peel", "tile.png", "logo.png", "play.sh", "update.py")}
        standalone.update({n: h("runtime/" + n) for n in ("peel-cia", "menutrim", "core-options.cfg", "cheats.db",
                                                          "licenses/Sharkive-GPL-3.0.txt")})
        meta = {"release": "v0.2.10", "standalone_sha256": standalone, "frontend_sha256": {"light": h("runtime/peel")},
                "core_sha256": h("runtime/azahar_libretro.so"), "dynamic_core": {"sha256": h("runtime/azahar_dynamic_libretro.so")},
                "mesa": {"libgallium_sha256": h("runtime/mesa/libgallium-26.3.1.so")},
                "cheat_db": {"schema": 1, "version": "20261219.1", "sha256": h("runtime/cheats.db"), "titles": 0, "cheats": 0}}
        return app, meta

    def test_renderer_core_layout(self):
        import package as p
        app, meta = self.cheat_app()
        def check():
            (app / u.MANIFEST).write_text(json.dumps(meta))
            u.validate(app, meta["release"])
        check()
        dynamic = app / "runtime/azahar_dynamic_libretro.so"
        dynamic.unlink()
        with self.assertRaises(u.Failure):
            check()
        del meta["dynamic_core"]
        with self.assertRaises(u.Failure):
            check()
        meta.update(release="v0.3.0-dev", launcher_environment={"PEEL_DYNAMIC_CORE": dynamic.name})
        files = {}
        p.set_core_layout(meta, files)
        self.assertNotIn("PEEL_DYNAMIC_CORE", meta["launcher_environment"])
        self.assertEqual(meta["core_layout"], "per-renderer")
        dynamic.write_bytes(files[p.RUNTIME + dynamic.name])
        self.assertEqual(dynamic.read_bytes(), b"retired\n")
        self.assertEqual(meta["dynamic_core"], {"retired": True, "sha256": u.sha(dynamic)})
        # A compatibility marker cannot replace the Vulkan core.
        with self.assertRaises(u.Failure):
            check()
        runtime = app / "runtime"
        vk = runtime / "azahar_vulkan_libretro.so"
        vk.write_bytes(b"vulkan")
        meta["vulkan_core"] = {"sha256": u.sha(vk)}
        (runtime / "vulkan.sh").write_bytes(b"helper")
        meta["standalone_sha256"]["vulkan.sh"] = u.sha(runtime / "vulkan.sh")
        check()
        for path in (runtime / "azahar_libretro.so", vk, runtime / "vulkan.sh", dynamic):
            original = path.read_bytes()
            path.write_bytes(b"changed")
            with self.assertRaises(u.Failure):
                check()
            path.write_bytes(original)
        marker = meta.pop("dynamic_core")
        with self.assertRaises(u.Failure):
            check()
        for invalid in (None, {"sha256": marker["sha256"]}, dict(marker, retired=False),
                        dict(marker, retired=1), dict(marker, sha256="0"*64)):
            meta["dynamic_core"] = invalid
            with self.subTest(dynamic_core=invalid), self.assertRaises(u.Failure):
                check()
        meta["dynamic_core"] = marker
        dynamic.unlink()
        with self.assertRaises(u.Failure):
            check()
        dynamic.write_bytes(b"old dynamic core")
        meta["dynamic_core"] = dict(marker, sha256=u.sha(dynamic))
        with self.assertRaises(u.Failure):
            check()
        dynamic.write_bytes(b"retired\n")
        meta["dynamic_core"] = marker
        del meta["core_layout"]
        with self.assertRaises(u.Failure):
            check()

    def test_cheat_db_validation(self):
        app, meta = self.cheat_app()
        def check(change):
            data = json.loads(json.dumps(meta))
            change(data)
            (app / u.MANIFEST).write_text(json.dumps(data))
            u.validate(app, "v0.2.10")
        check(lambda d: None)
        for change in (lambda d: d["cheat_db"].update(version="20261220.1"),
                       lambda d: d["cheat_db"].update(sha256="0"*64),
                       lambda d: d["cheat_db"].update(schema=2),
                       lambda d: d["standalone_sha256"].pop("cheats.db"),
                       lambda d: d["standalone_sha256"].pop("licenses/Sharkive-GPL-3.0.txt")):
            with self.assertRaisesRegex(u.Failure, "invalid"):
                check(change)
        db = app / "runtime/cheats.db"
        db.write_bytes(b"PEELCHTX" + db.read_bytes()[8:])
        def resign(d):
            d["standalone_sha256"]["cheats.db"] = d["cheat_db"]["sha256"] = u.sha(db)
        with self.assertRaisesRegex(u.Failure, "invalid"):
            check(resign)
        # A later release may raise the schema: header and manifest agree, so this updater accepts it.
        db.write_bytes(b"PEELCHT1" + bytes([2]) + db.read_bytes()[9:])
        check(lambda d: (resign(d), d["cheat_db"].update(schema=2)))
        for schema in (1, 0, "2", True):
            with self.assertRaisesRegex(u.Failure, "invalid"):
                check(lambda d: (resign(d), d["cheat_db"].update(schema=schema)))
        # The Vulkan core and its driver helper are checked when a release has them.
        (app / "runtime/azahar_vulkan_libretro.so").write_bytes(b"core")
        (app / "runtime/vulkan.sh").write_bytes(b"helper")
        def vulkan(d):
            resign(d)
            d["cheat_db"]["schema"] = 2
            d["vulkan_core"] = {"sha256": u.sha(app / "runtime/azahar_vulkan_libretro.so")}
            d["standalone_sha256"]["vulkan.sh"] = u.sha(app / "runtime/vulkan.sh")
        check(vulkan)
        for change in (lambda d: d["vulkan_core"].update(sha256="0"*64), lambda d: d["vulkan_core"].clear(),
                       lambda d: d["standalone_sha256"].pop("vulkan.sh")):
            with self.assertRaisesRegex(u.Failure, "invalid"):
                check(lambda d: (vulkan(d), change(d)))
        # So is every file of the GPU driver.
        module = app / "runtime/vulkan/d/mali_kbase.ko"
        module.parent.mkdir(parents=True)
        module.write_bytes(b"module")
        def driver(d):
            vulkan(d)
            d["vulkan_driver"] = {"path": "vulkan/d/", "sha256": {"mali_kbase.ko": u.sha(module)}}
        check(driver)
        with self.assertRaisesRegex(u.Failure, "invalid"):
            check(lambda d: (driver(d), d["vulkan_driver"]["sha256"].update({"lib/libmali.so.1": "0"*64})))
        module.write_bytes(b"damaged")
        with self.assertRaisesRegex(u.Failure, "invalid"):
            check(lambda d: (driver(d), d["vulkan_driver"]["sha256"].update({"mali_kbase.ko": "0"*64})))
        # BananaOS shows its own module in this place while Peel runs on another kernel.
        system = app / "system.ko"
        system.write_bytes(b"damaged")
        with patch.object(u, "SYSTEM_MODULE", system):
            check(lambda d: (driver(d), d["vulkan_driver"]["sha256"].update({"mali_kbase.ko": "0"*64})))
            system.write_bytes(b"another")
            with self.assertRaisesRegex(u.Failure, "invalid"):
                check(lambda d: (driver(d), d["vulkan_driver"]["sha256"].update({"mali_kbase.ko": "0"*64})))
        system.unlink()
        # And of the second driver.
        library = app / "runtime/vulkan/malisx2/lib/libvulkan_malisx2.so"
        library.parent.mkdir(parents=True)
        library.write_bytes(b"library")
        def second(d):
            vulkan(d)
            d["malisx2_driver"] = {"path": "vulkan/malisx2/", "sha256": {"lib/libvulkan_malisx2.so": u.sha(library)}}
        check(second)
        with self.assertRaisesRegex(u.Failure, "invalid"):
            check(lambda d: (second(d), d["malisx2_driver"]["sha256"].update({"LICENSES.txt": "0"*64})))
        # Releases without a cheat DB keep validating as before.
        db.unlink()
        check(lambda d: d.pop("cheat_db"))

    def test_manifest_lists_present_sources(self):
        import package as p
        src = self.root / "src"
        (src / "standalone/state").mkdir(parents=True)
        (src / "standalone/state/build-core.sh").write_text("")
        entries = ["r22/05-gles-mods.patch", "patches/core-r14-to-8.1.patch (= a, b)",
                   "standalone/state/build-core.sh", "standalone/r35net/core-0210-stability.patch",
                   "standalone/play-card/front.patch"]
        self.assertEqual(p.present(entries, src), entries[:3])

    def test_package_cheat_db_gate(self):
        import package as p
        here = Path(p.__file__).resolve().parent
        with patch.object(p, "CHEAT_DB_SHA256", "0"*64), self.assertRaisesRegex(SystemExit, "Wrong cheat DB"):
            p.cheat_db(here)
        alone = self.root / "source/standalone"
        (alone / "vendor").mkdir(parents=True)
        for name in ("cheats.db", "Sharkive-GPL-3.0.txt", "THIRD-PARTY-NOTICES.txt"):
            (alone / "vendor" / name).write_bytes((ROOT / "vendor" / name).read_bytes())
        with self.assertRaisesRegex(SystemExit, "cheats/"):
            p.cheat_db(alone)
        (self.root / "source/cheats/tools").mkdir(parents=True)
        (self.root / "source/cheats/tools/cheatdb.py").write_text("import sys\nsys.exit(1)\n")
        with self.assertRaisesRegex(SystemExit, "cheats/"):
            p.cheat_db(alone)
        (self.root / "source/cheats/upstream").mkdir()
        (self.root / "source/cheats/upstream/SHA256SUMS").write_text("")
        with self.assertRaisesRegex(SystemExit, "check failed"):
            p.cheat_db(alone)


class SignatureTests(unittest.TestCase):
    """Throwaway keys are made for each run. No private key, test or release, is stored in the repository."""
    cheat_app = Tests.cheat_app

    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.keys = []
        for name in ("main", "spare", "stranger"):
            pem = Path(tmp.name) / name
            subprocess.run(["openssl", "genpkey", "-algorithm", "ed25519", "-out", pem], check=True)
            der = subprocess.run(["openssl", "pkey", "-in", pem, "-pubout", "-outform", "DER"],
                                 check=True, stdout=subprocess.PIPE).stdout
            cls.keys.append((pem, der[-32:]))

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.app, self.work = self.root / "app", self.root / "work"
        for d, tag in ((self.app, "v0.2.10"), (self.work / "previous", "v0.2.9")):
            (d / "runtime").mkdir(parents=True)
            (d / u.MANIFEST).write_text(json.dumps({"release": tag}))
            (d / "library").write_text(tag)
        (self.root / "save").write_text("progress")
        (self.root / "settings.conf").write_text("theme=dark")
        self.trusted = tuple(public.hex() for _, public in self.keys[:2])
        for name, value in (("APP", self.app), ("WORK", self.work), ("KEYS", self.trusted)):
            change = patch.object(u, name, value)
            change.start()
            self.addCleanup(change.stop)
        sync = patch.object(u.os, "sync")
        sync.start()
        self.addCleanup(sync.stop)

    def signature(self, body, key=0):
        with tempfile.NamedTemporaryFile() as f:
            f.write(body)
            f.flush()
            raw = subprocess.run(["openssl", "pkeyutl", "-sign", "-rawin", "-inkey", self.keys[key][0], "-in", f.name],
                                 check=True, stdout=subprocess.PIPE).stdout
        return b"sig " + u.key_id(self.keys[key][1]).encode() + b" " + base64.b64encode(raw) + b"\n"

    def package(self, tag="v0.2.11"):
        app, meta = self.cheat_app()
        meta["release"] = tag
        (app / u.MANIFEST).write_text(json.dumps(meta))
        stream = io.BytesIO()
        with zipfile.ZipFile(stream, "w") as z:
            for path in sorted(app.rglob("*")):
                if path.is_file():
                    z.write(path, u.PREFIX + path.relative_to(app).as_posix())
        shutil.rmtree(app)
        return stream.getvalue()

    def asset(self, data, tag="v0.2.11"):
        return tag, len(data), u.hashlib.sha256(data).hexdigest()

    def snapshot(self):
        # The lock and a resumable .part file are the only things a refused install may leave.
        return {str(p.relative_to(self.root)): p.read_bytes() if p.is_file() else None
                for p in sorted(self.root.rglob("*")) if p.name != "lock" and p.suffix != ".part"}

    def install(self, data, sig, channel="1", preview=False, zip_reply=None, sig_code=b"200"):
        """Run the real install with only the network replaced. Returns the status lines and fetched URLs."""
        asset = self.asset(data)
        item = release(asset[0], preview)
        item["assets"][0].update(size=asset[1], digest="sha256:" + asset[2])
        urls, lines = [], []

        def get(url, limit, progress=False, offset=0, status=False):
            urls.append(url)
            if url.startswith("https://api.github.com/"):
                yield json.dumps([item]).encode()
            elif url.endswith(".zip.sig"):
                self.assertTrue(status)
                self.assertEqual(limit, u.SIGNATURE_LIMIT)
                if len(sig or b"") > limit:
                    raise u.Failure("invalid")
                yield (sig or b"") + b"\n" + sig_code
                if sig_code != b"200":
                    raise u.Failure("network")
            else:
                reply = data if zip_reply is None else zip_reply
                if isinstance(reply, Exception):
                    yield data[:10]
                    raise reply
                yield reply[offset:]

        with patch.object(u, "get", get), patch.object(u, "emit", side_effect=lambda *a: lines.append(a)):
            u.run(["install", channel, *map(str, asset)])
        return lines, urls

    def refused(self, why, *args, fetched_zip=False, **kwargs):
        before = self.snapshot()
        with self.assertRaises(u.Failure) as caught:
            try:
                with patch.object(u, "download", wraps=u.download) as download:
                    self.install(*args, **kwargs)
            finally:
                self.assertEqual(download.called, fetched_zip)
        self.assertEqual(str(caught.exception), why)
        self.assertEqual(self.snapshot(), before)
        self.assertEqual(u.version(self.app), "v0.2.10")

    def test_known_answer(self):
        # RFC 8032, 7.1, TEST 3.
        key = bytes.fromhex("fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025")
        good = bytes.fromhex("6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac"
                             "18ff9b538d16f290ae67f760984dc6594a7c15e9716ed28dc027beceea1ec40a")
        self.assertTrue(u.ed25519(key, good, b"\xaf\x82"))
        self.assertFalse(u.ed25519(key, good, b"\xaf\x83"))
        for i in (0, 31, 32, 63):
            self.assertFalse(u.ed25519(key, good[:i] + bytes([good[i] ^ 1]) + good[i+1:], b"\xaf\x82"))
        for bad in (b"", good[:63], good + b"\0", bytes(64)):
            self.assertFalse(u.ed25519(key, bad, b"\xaf\x82"))
        self.assertFalse(u.ed25519(self.keys[0][1], good, b"\xaf\x82"))
        self.assertFalse(u.ed25519(key[:31], good, b"\xaf\x82"))

    def test_statement_is_fixed(self):
        # Installed updaters rebuild these bytes. Changing them would strand every signed version.
        self.assertEqual(u.statement("v0.2.11", 100, "a"*64),
                         b"peel3ds-release-v1\ntag v0.2.11\nasset Peel-3DS-v0.2.11-BananaOS-aarch64.zip\n"
                         b"size 100\nsha256 " + b"a"*64 + b"\n")

    def test_signed_install_on_both_channels_then_restore(self):
        data = self.package()
        body = u.statement(*self.asset(data))
        for channel, preview, key in (("0", False, 0), ("1", True, 0), ("1", False, 1)):
            with self.subTest(channel=channel, key=key):
                lines, urls = self.install(data, body + self.signature(body, key), channel, preview)
                self.assertEqual(lines[-1], ("restart",))
                self.assertIn(("verify",), lines)
                # The signature is settled before the first byte of the ZIP is requested.
                self.assertTrue(urls[-2].endswith(".zip.sig") and urls[-1].endswith(".zip"))
                self.assertEqual((u.version(self.app), u.version(self.work / "previous")), ("v0.2.11", "v0.2.10"))
                self.assertTrue((self.work / "pending").exists())
                (self.work / "pending").unlink()
                # The unsigned v0.2.10 comes back offline, without asking for a signature.
                with patch.object(u, "get", side_effect=AssertionError("network used")), \
                        patch.object(u, "validate") as validate, patch.object(u, "emit"), patch.object(u, "sync_artwork"):
                    u.run(["restore", "v0.2.10"])
                validate.assert_called_once()
                self.assertEqual((u.version(self.app), u.version(self.work / "previous")), ("v0.2.10", "v0.2.11"))
                self.assertEqual((self.root / "save").read_text(), "progress")
                self.assertEqual((self.root / "settings.conf").read_text(), "theme=dark")
                (self.work / "pending").unlink()

    def test_bad_signatures_never_reach_the_zip(self):
        data = self.package()
        tag, size, digest = self.asset(data)
        body = u.statement(tag, size, digest)
        good = self.signature(body)
        flipped = bytearray(base64.b64decode(good.split()[2]))
        flipped[5] ^= 1
        head = good.rsplit(b" ", 1)[0] + b" "
        def resigned(*fields):
            other = u.statement(*fields)
            return other + self.signature(other)
        cases = {
            "empty": b"", "statement only": body, "cut short": body + good[:-10],
            "not base64": body + head + b"!"*88 + b"\n",
            "wrong length": body + head + base64.b64encode(bytes(63)) + b"\n",
            "altered": body + head + base64.b64encode(flipped) + b"\n",
            "binary": bytes(range(256)),
            "untrusted key": body + self.signature(body, 2),
            "untrusted key under a trusted id": body + head + self.signature(body, 2).split()[2] + b"\n",
            "other version": resigned("v0.2.12", size, digest),
            "older version": resigned("v0.2.9", size, digest),
            "other size": resigned(tag, size+1, digest),
            "other digest": resigned(tag, size, "0"*64),
            "signature of another statement": body + self.signature(u.statement("v0.2.9", size, digest)),
            "text before": b"\n" + body + good, "indented": body + b" " + good,
            "windows line ends": (body + good).replace(b"\n", b"\r\n"),
            "oversized": body + good + b"#"*u.SIGNATURE_LIMIT,
        }
        for name, sig in cases.items():
            for channel in ("0", "1"):
                with self.subTest(name, channel=channel):
                    self.refused("signature", data, sig, channel)

    def test_changed_zip_and_digest(self):
        # Someone replaces the ZIP on the release, so GitHub reports a matching digest for it.
        data, other = self.package(), self.package() + b"changed"
        body = u.statement(*self.asset(data))
        self.refused("signature", other, body + self.signature(body))
        # The bytes served differ from the digest that was signed: the SHA-256 check still refuses them.
        swapped = bytes([data[0] ^ 1]) + data[1:]
        self.refused("invalid", data, body + self.signature(body), zip_reply=swapped, fetched_zip=True)

    def test_missing_signature_and_network_errors(self):
        data = self.package()
        body = u.statement(*self.asset(data))
        self.refused("unsigned", data, None, sig_code=b"404")
        for code in (b"403", b"429", b"500", b"503", b"000"):
            with self.subTest(code):
                self.refused("network", data, None, sig_code=code)
        self.refused("network", data, body + self.signature(body), zip_reply=u.Failure("network"), fetched_zip=True)
        # The partial download resumes, after the signature is checked again.
        self.assertEqual(len(list(self.work.glob("download-*.part"))), 1)
        self.refused("signature", data, body)
        lines, _ = self.install(data, body + self.signature(body))
        self.assertEqual(lines[-1], ("restart",))

    def test_refusal_leaves_interrupted_backups_alone(self):
        # An earlier power cut can leave a backup that still needs repair. A refused install must not start
        # on it: that is left to an accepted install, a restore or the next start of the library.
        data = self.package()
        body = u.statement(*self.asset(data))
        good = body + self.signature(body)
        swapped = bytes([data[0] ^ 1]) + data[1:]
        previous, retired = self.work / "previous", self.work / "retired"
        app = self.root / "good-backup"
        shutil.copytree(previous, app)

        def state(name):
            for path in (previous, retired):
                shutil.rmtree(path, ignore_errors=True)
            if name in ("previous only", "both"):
                shutil.copytree(app, previous)
            if name != "previous only":
                shutil.copytree(app, retired)
            if name == "damaged previous":
                (previous / "runtime").mkdir(parents=True)
                (previous / "runtime/left").write_text("x")

        for name in ("previous only", "both", "retired only", "damaged previous"):
            for why, sig, options in (("unsigned", None, dict(sig_code=b"404")), ("signature", body, {}),
                                      ("invalid", good, dict(zip_reply=swapped, fetched_zip=True))):
                with self.subTest(name, why=why):
                    state(name)
                    with patch.object(u, "switch") as switch:
                        self.refused(why, data, sig, **options)
                    switch.assert_not_called()
            with self.subTest(name, why="pending"):
                state(name)
                (self.work / "pending").touch()
                self.refused("busy", data, good)
                (self.work / "pending").unlink()
            with self.subTest(name, why="accepted"):
                state(name)
                shutil.copytree(self.app, self.root / "old-app")
                lines, _ = self.install(data, good)
                self.assertEqual(lines[-1], ("restart",))
                self.assertEqual((u.version(self.app), u.version(previous)), ("v0.2.11", "v0.2.10"))
                (self.work / "pending").unlink()
                shutil.rmtree(self.app)
                (self.root / "old-app").rename(self.app)

    def test_signature_size_limit(self):
        # Through the real get(), with curl's output replaced. The status code must not count as content.
        data = self.package()
        asset = self.asset(data)
        body = u.statement(*asset)
        good = body + self.signature(body)
        self.assertEqual(u.SIGNATURE_LIMIT, 4096)
        for size in (len(good), 4092, 4093, 4096, 4097, 5000):
            content = good.ljust(size, b"\n")
            for code, exit_code in ((b"200", 0), (b"404", 22)):
                # With -f curl prints no page for an error, only the code.
                shown = (content if code == b"200" else b"") + b"\n" + code
                with self.subTest(size, code=code), patch.object(u.subprocess, "Popen") as proc:
                    child = proc.return_value.__enter__.return_value
                    child.stdout = io.BytesIO(shown)
                    child.wait.return_value = exit_code
                    if code == b"404":
                        with self.assertRaisesRegex(u.Failure, "unsigned"):
                            u.verify_release(asset)
                    elif size > 4096:
                        with self.assertRaisesRegex(u.Failure, "signature"):
                            u.verify_release(asset)
                    else:
                        u.verify_release(asset)
                        u.check_signature(content, asset)

    def test_curl_reports_a_missing_file(self):
        with patch.object(u.subprocess, "Popen") as proc:
            child = proc.return_value.__enter__.return_value
            child.wait.return_value = 22
            for reply, why in ((b"\n404", "unsigned"), (b"\n503", "network"), (b"", "network")):
                child.stdout = io.BytesIO(reply)
                with self.assertRaisesRegex(u.Failure, why):
                    u.verify_release(("v0.2.11", 100, "a"*64))
            args = proc.call_args.args[0]
            self.assertIn("-fsSL", args)
            self.assertEqual(args[args.index("--write-out")+1], "\n%{http_code}")
            self.assertEqual(args[-1], f"https://github.com/{u.REPO}/releases/download/v0.2.11/"
                                       "Peel-3DS-v0.2.11-BananaOS-aarch64.zip.sig")

    def test_no_keys_or_no_openssl_refuses(self):
        data = self.package()
        body = u.statement(*self.asset(data))
        sig = body + self.signature(body)
        with patch.object(u, "KEYS", ()):
            self.refused("crypto", data, sig)
        import ctypes
        with patch.object(ctypes, "CDLL", side_effect=OSError("not found")), patch.object(u.sys, "stderr", io.StringIO()):
            self.refused("crypto", data, sig)
        with patch.object(ctypes, "CDLL", return_value=object()), patch.object(u.sys, "stderr", io.StringIO()):
            self.refused("crypto", data, sig)

    def test_openssl_errors_are_never_valid(self):
        data = self.package()
        body = u.statement(*self.asset(data))
        sig = body + self.signature(body)
        import ctypes
        with patch.dict(sys.modules, {"ctypes": None}), patch.object(u.sys, "stderr", io.StringIO()):
            self.refused("crypto", data, sig)
        # EVP_DigestVerify returns 0 for a bad signature and may return a negative number for other errors.
        for change, why in ((dict(verify=-1), "signature"), (dict(verify=0), "signature"), (dict(verify=2), "signature"),
                            (dict(begin=0), "crypto"), (dict(begin=-2), "crypto"),
                            (dict(key=None), "crypto"), (dict(context=None), "crypto")):
            reply = dict(dict(key=1, context=1, begin=1, verify=1), **change)
            lib = Mock()
            lib.EVP_PKEY_new_raw_public_key.return_value = reply["key"]
            lib.EVP_MD_CTX_new.return_value = reply["context"]
            lib.EVP_DigestVerifyInit.return_value = reply["begin"]
            lib.EVP_DigestVerify.return_value = reply["verify"]
            with self.subTest(change), patch.object(ctypes, "CDLL", return_value=lib):
                self.refused(why, data, sig)
                lib.EVP_PKEY_free.assert_called_once_with(reply["key"])
                lib.EVP_MD_CTX_free.assert_called_once_with(reply["context"])

    def test_key_replacement(self):
        main, spare, next_key = (public.hex() for _, public in self.keys)
        asset = ("v0.3.0", 100, "a"*64)
        body = u.statement(*asset)
        # The spare signs the release that swaps the lost key, so old and new updaters both accept it.
        by_spare = body + self.signature(body, 1)
        for keys in ((main, spare), (spare, next_key)):
            self.assertEqual(u.check_signature(by_spare, asset, keys), u.key_id(self.keys[1][1]))
        # Once removed, the old key is worthless to updaters that have the new set.
        with self.assertRaisesRegex(u.Failure, "signature"):
            u.check_signature(body + self.signature(body, 0), asset, (spare, next_key))
        # Two signatures bridge versions that share no key. Order does not matter.
        for order in ((0, 2), (2, 0)):
            both = body + b"".join(self.signature(body, k) for k in order)
            for keys in ((main,), (next_key,)):
                u.check_signature(both, asset, keys)

    def test_older_updaters_ignore_the_signature_file(self):
        item = release("v0.2.11", True)
        extra = dict(item["assets"][0], name=item["assets"][0]["name"] + ".sig", size=500, digest="sha256:" + "b"*64)
        for assets in ([item["assets"][0], extra], [extra, item["assets"][0]]):
            self.assertEqual(u.resolve([dict(item, assets=assets)], True), ("v0.2.11", 100, "a"*64))

    def test_package_needs_two_public_keys(self):
        import package as p
        a, b = self.trusted
        self.assertEqual(p.release_keys(f'KEYS = ("{a}", "{b}")\n'), (a, b))
        for text in ("KEYS = ()", f'KEYS = ("{a}",)', f'KEYS = ("{a}", "{a}")', f'KEYS = ("{a}", "{b[:-1]}")',
                     f'KEYS = ("{a}", "{b.upper()}x")', f'KEYS = ["{a}", "{b}"]', "OTHER = 1"):
            with self.subTest(text), self.assertRaisesRegex(SystemExit, "public key"):
                p.release_keys(text + "\n")

    def test_signing_tool(self):
        tool = ROOT / "tools/release/sign-update.py"
        if not tool.is_file():
            self.skipTest("source archive without tools/")
        # A copy of the checkout layout, with the throwaway public keys in update.py.
        repo = self.root / "repo"
        (repo / "tools/release").mkdir(parents=True)
        (repo / "test-device").mkdir()
        shutil.copy(tool, repo / "tools/release")
        here = APP_DIR
        shutil.copy(here / "package.py", repo / "test-device")
        text = (here / "update.py").read_text()
        text, n = re.subn(r"(?ms)^KEYS = \(.*?\)$", lambda _: "KEYS = " + repr(self.trusted), text)
        self.assertEqual(n, 1)
        (repo / "test-device/update.py").write_text(text)
        name = "Peel-3DS-v0.2.11-BananaOS-aarch64.zip"
        path = self.root / name
        with zipfile.ZipFile(path, "w") as z:
            z.writestr(u.PREFIX + u.MANIFEST, json.dumps({"release": "v0.2.11"}))
            z.writestr(u.PREFIX + "update.py", text)
        locked = []
        for i, (pem, _) in enumerate(self.keys):
            out = self.root / f"key{i}.pem"
            subprocess.run(["openssl", "pkcs8", "-topk8", "-in", pem, "-passout", "pass:test", "-out", out], check=True)
            locked.append(out)
        # The tool lets OpenSSL ask for the passphrase. Tests answer through a wrapper instead of a terminal.
        wrapper = self.root / "bin/openssl"
        wrapper.parent.mkdir()
        wrapper.write_text(f'#!/bin/sh\nexec {shutil.which("openssl")} "$@" -passin pass:test\n')
        wrapper.chmod(0o755)
        def run(*args, ok=True):
            done = subprocess.run([sys.executable, "-B", repo / "tools/release/sign-update.py", *args, path],
                                  env={"PATH": f"{wrapper.parent}:/usr/bin:/bin"}, stdin=subprocess.DEVNULL,
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            self.assertEqual(done.returncode == 0, ok, done.stdout)
            return done.stdout
        sig = path.with_name(name + ".sig")
        self.assertIn("passphrase", run("--key", self.keys[0][0], ok=False))
        self.assertIn("trusted", run("--key", locked[2], ok=False))
        inside = repo / "key.pem"
        shutil.copy(locked[0], inside)
        self.assertIn("outside", run("--key", inside, ok=False))
        self.assertFalse(sig.exists())
        self.assertIn("valid for v0.2.11", run("--key", locked[0], "--previous", path))
        self.assertIn("already exists", run("--key", locked[0], ok=False))
        self.assertIn("valid for v0.2.11", run("--check"))
        # What the tool writes is what the updater accepts.
        asset = ("v0.2.11", path.stat().st_size, u.sha(path))
        self.assertEqual(u.check_signature(sig.read_bytes(), asset), u.key_id(self.keys[0][1]))
        # An earlier release with other keys: --check alone cannot notice that its users are stranded.
        old = self.root / "old.zip"
        stranger = self.keys[2][1].hex()
        with zipfile.ZipFile(old, "w") as z:
            z.writestr(u.PREFIX + "update.py", f'KEYS = ("{stranger}", "{"0"*64}")\n')
        self.assertIn("NOT checked", run("--check"))
        self.assertIn("not valid for old.zip", run("--check", "--previous", old, ok=False))
        sig.unlink()
        self.assertIn("not valid for old.zip", run("--key", locked[0], "--previous", old, ok=False))
        self.assertFalse(sig.exists())
        run("--key", locked[0], "--key", locked[2], "--previous", old)
        self.assertNotIn("NOT checked", run("--check", "--previous", old))
        with path.open("ab") as f:
            f.write(b"x")
        self.assertIn("not valid", run("--check", ok=False))


if __name__ == "__main__":
    unittest.main()
