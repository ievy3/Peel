#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run on Linux with python3 -B test-update.py. Requires a C++17 compiler. No network or device required."""
import fcntl
import hashlib
import io
import json
import os
from pathlib import Path
import stat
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


TITLE = "00040000001B5100"


def make_set(rev=2, tid=TITLE, **extra):
    items = [dict(id=n, title=f"Step {n}", description="Reach it.", points=5, trigger="0xH0010=1")
             for n in (1, 2, 3)]
    root = dict(format=1, title_id=tid, title="Example Game", revision=rev, achievements=items, **extra)
    return json.dumps(root, ensure_ascii=False, indent=1).encode()


def make_index(data, tid=TITLE, rev=2, **changes):
    entry = dict(title_id=tid, title="Example Game", revision=rev, achievements=3, points=15,
                 file=f"sets/{tid}.json", size=len(data), sha256=hashlib.sha256(data).hexdigest())
    entry.update(changes)
    return json.dumps(dict(format=1, sets=[entry])).encode()


class SetTests(unittest.TestCase):
    """The achievement set action against a made-up site. Nothing here opens a connection."""
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.sets = Path(tmp.name) / "achievements" / "sets"
        self.path = self.sets / f"{TITLE}.json"
        self.site = {}
        self.asked = []
        for name, value in (("SETS", self.sets), ("get", self.fetch)):
            fake = patch.object(u, name, value)
            fake.start()
            self.addCleanup(fake.stop)

    def fetch(self, url, limit, progress=False):
        # Same contract as get(): blocks, "invalid" past the limit, "network" when curl fails.
        self.asked.append((url, limit))
        self.assertTrue(url.startswith(u.SITE) and "?" not in url and "#" not in url)
        data = self.site.get(url[len(u.SITE):])
        if data is None:
            raise u.Failure("network")
        size = 0
        for start in range(0, len(data), 128 * 1024):
            size += len(block := data[start:start + 128 * 1024])
            if size > limit:
                raise u.Failure("invalid")
            yield block

    def publish(self, data=None, **changes):
        data = make_set() if data is None else data
        self.site = {"index.json": make_index(data, **changes), f"sets/{TITLE}.json": data}
        return data

    def ask(self, title=TITLE):
        with patch.object(u.sys, "stdout", io.StringIO()) as output:
            u.run(["ach-set", title])
        return output.getvalue()

    def rejected(self, reason="invalid"):
        # Whatever was installed before a failure is still there, and no temporary file is left.
        before = self.path.read_bytes() if self.path.exists() else None
        with self.assertRaisesRegex(u.Failure, f"^{reason}$"):
            self.ask()
        self.assertEqual(self.path.read_bytes() if self.path.exists() else None, before)
        if self.sets.exists():
            self.assertEqual([f.name for f in self.sets.iterdir()], [self.path.name] if before else [])

    def test_installed(self):
        data = self.publish()
        self.assertFalse(self.sets.exists())
        self.assertEqual(self.ask(), "set installed 2 3 Example Game\n")
        self.assertEqual(self.path.read_bytes(), data)
        self.assertEqual([f.name for f in self.sets.iterdir()], [self.path.name])
        self.assertEqual(self.asked, [(u.SITE + "index.json", u.MIB),
                                      (u.SITE + f"sets/{TITLE}.json", u.MIB)])

    def test_up_to_date(self):
        self.publish()
        self.ask()
        self.asked.clear()
        self.assertEqual(self.ask(), "set current 2\n")
        self.assertEqual(self.asked, [(u.SITE + "index.json", u.MIB)])

    def test_installed_newer_revision_is_kept(self):
        self.sets.mkdir(parents=True)
        mine = make_set(rev=7)
        self.path.write_bytes(mine)
        self.publish()
        self.assertEqual(self.ask(), "set current 7\n")
        self.assertEqual(self.path.read_bytes(), mine)
        self.assertEqual(len(self.asked), 1)

    def test_newer_revision_replaces_whole_file(self):
        self.publish()
        self.ask()
        data = self.publish(make_set(rev=3, note="x" * 4096), rev=3)
        original = u.os.replace
        moves = []
        def watch(src, dst):
            # The new bytes are complete beside the old file before one rename swaps them.
            moves.append((Path(src).parent, Path(dst), Path(src).read_bytes(), Path(dst).read_bytes()))
            return original(src, dst)
        with patch.object(u.os, "replace", watch):
            self.assertEqual(self.ask(), "set installed 3 3 Example Game\n")
        self.assertEqual(moves, [(self.sets, self.path, data, make_set())])
        self.assertEqual(self.path.read_bytes(), data)
        self.assertEqual([f.name for f in self.sets.iterdir()], [self.path.name])

    def test_failed_replace_keeps_installed_set(self):
        self.publish()
        self.ask()
        self.publish(make_set(rev=3), rev=3)
        with patch.object(u.os, "replace", side_effect=OSError(28, "full")), self.assertRaises(OSError):
            self.ask()
        self.assertEqual(self.path.read_bytes(), make_set())
        self.assertEqual([f.name for f in self.sets.iterdir()], [self.path.name])

    def test_unusable_installed_file_is_replaced(self):
        self.sets.mkdir(parents=True)
        data = self.publish()
        for broken in (b"{", b"[]", make_set(rev=9, tid="0004000000000001"), make_set(rev=0)):
            self.path.write_bytes(broken)
            self.assertEqual(self.ask(), "set installed 2 3 Example Game\n")
            self.assertEqual(self.path.read_bytes(), data)

    def test_no_set_for_this_game(self):
        self.publish()
        self.assertEqual(self.ask("0004000000123400"), "set none\n")
        self.site["index.json"] = b'{"format":1,"sets":[]}'
        self.assertEqual(self.ask(), "set none\n")
        self.assertFalse(self.sets.exists())
        self.assertEqual(len(self.asked), 2)

    def test_index_title_id_in_any_case(self):
        data = self.publish()
        self.site["index.json"] = make_index(data, title_id=TITLE.lower())
        self.assertEqual(self.ask(), "set installed 2 3 Example Game\n")
        self.assertTrue(self.path.exists())

    def test_no_connection(self):
        self.rejected("network")
        self.assertFalse(self.sets.exists())
        self.publish()
        del self.site[f"sets/{TITLE}.json"]
        self.rejected("network")
        self.publish()
        self.ask()
        self.publish(make_set(rev=3), rev=3)
        del self.site[f"sets/{TITLE}.json"]
        self.rejected("network")
        self.site = {}
        self.rejected("network")

    def test_size_and_hash_mismatch(self):
        data = self.publish()
        self.ask()
        newer = make_set(rev=3)
        for changes in (dict(size=len(newer) + 1), dict(size=len(newer) - 1), dict(sha256="a" * 64)):
            self.publish(newer, rev=3, **changes)
            self.rejected()
        # The index describes other bytes than the ones served.
        self.publish(newer, rev=3)
        self.site[f"sets/{TITLE}.json"] = newer.replace(b"Reach it.", b"Reach 1t.")
        self.rejected()
        self.assertEqual(self.path.read_bytes(), data)

    def test_wrong_title_inside_file(self):
        for data in (make_set(tid="0004000000123400"), make_set(tid=TITLE.lower()),
                     json.dumps(dict(format=1, revision=2, achievements=[])).encode()):
            self.publish(data)
            self.rejected()
        self.assertFalse(self.path.exists())

    def test_hostile_file_value(self):
        data = make_set()
        for name in ("../../../../store/apps/peel3ds/update.py", "/etc/passwd", f"sets/../{TITLE}.json",
                     f"sets/{TITLE}.json?x=1", f"https://example.com/sets/{TITLE}.json",
                     f"sets/{TITLE.lower()}.json", f"drafts/{TITLE}.json", "", None, 7):
            self.publish(data, file=name)
            self.asked.clear()
            self.rejected()
            # Only the index was asked for. No address is ever made from the value.
            self.assertEqual(self.asked, [(u.SITE + "index.json", u.MIB)])
        self.assertFalse(self.sets.exists())

    def test_title_argument_is_checked_before_any_request(self):
        for title in ("", "../../etc/passwd", TITLE.lower(), TITLE + "0", "0004000000 23400"):
            with self.assertRaisesRegex(u.Failure, "^invalid$"):
                self.ask(title)
        self.assertEqual(self.asked, [])

    def test_oversized_responses(self):
        self.site = {"index.json": b'{"format":1,"sets":[' + b" " * u.MIB + b"]}"}
        self.rejected()
        big = make_set(note="x" * u.MIB)
        self.publish(big)
        self.rejected()
        self.assertEqual(len(self.asked), 2)     # refused on the size the index states
        self.publish(big, size=4096)
        self.rejected()
        self.assertEqual(len(self.asked), 4)     # and when the answer is longer than allowed
        self.assertFalse(self.sets.exists())

    def test_malformed_json(self):
        good = make_set()
        for index in (b"", b"not json", b"\xff\xfe", b"[]", b'{"format":2,"sets":[]}', b'{"format":true,"sets":[]}',
                      b'{"format":1}', b'{"format":1,"sets":{}}', b"[" * 100000,
                      make_index(good, revision=0), make_index(good, revision="2"), make_index(good, revision=None),
                      make_index(good, size="1"), make_index(good, size=0), make_index(good, sha256="A" * 64),
                      make_index(good, sha256=None)):
            self.site = {"index.json": index, f"sets/{TITLE}.json": good}
            self.rejected()
        for data in (b"{", b"[1,2]", b"\xff" * 8, good.replace(b'"format": 1', b'"format": 2'),
                     good.replace(b'"revision": 2', b'"revision": 3'), make_set(achievements_note=1)[:-1],
                     json.dumps(dict(format=1, title_id=TITLE, title="x", revision=2, achievements={})).encode()):
            self.publish(data)
            self.rejected()
        self.assertFalse(self.path.exists())

    def test_set_without_revision_is_revision_one(self):
        # The format lets a set leave its revision out, and the site lists such a set as 1.
        root = json.loads(make_set())
        del root["revision"]
        data = self.publish(json.dumps(root).encode(), rev=1)
        self.assertEqual(self.ask(), "set installed 1 3 Example Game\n")
        self.assertEqual(self.path.read_bytes(), data)
        self.assertEqual(self.ask(), "set current 1\n")     # and it is not fetched again

    def test_revision_limits(self):
        for bad in (True, 1.0, 2**31, -1):
            self.publish(make_set(rev=bad), rev=bad)
            self.rejected()
        self.publish(make_set(rev=2**31 - 1), rev=2**31 - 1)
        self.assertEqual(self.ask(), f"set installed {2**31 - 1} 3 Example Game\n")

    def test_stored_file_is_readable_and_alone(self):
        self.sets.mkdir(parents=True)
        (self.sets / ".set-left").write_bytes(b"cut off")
        self.publish()
        self.ask()
        self.assertEqual([f.name for f in self.sets.iterdir()], [self.path.name])
        if os.name == "posix":
            self.assertEqual(stat.S_IMODE(self.path.stat().st_mode), 0o644)

    def test_folder_that_will_not_sync_still_installs(self):
        data = self.publish()
        real = u.os.fsync
        calls = []
        def sync(fd):
            calls.append(fd)
            if len(calls) > 1:
                raise OSError(5, "sync")
            real(fd)
        with patch.object(u.os, "fsync", sync):
            self.assertEqual(self.ask(), "set installed 2 3 Example Game\n")
        self.assertEqual(self.path.read_bytes(), data)
        self.assertGreaterEqual(len(calls), 1)

    def test_title_is_one_plain_line(self):
        root = json.loads(make_set())
        for title, shown in (("Two\nlines\x1b[2J  here", "Two lines [2J here"), ("포켓 몬스터", "포켓 몬스터"),
                             ("x" * 200, "x" * 80), ("", TITLE), (None, TITLE), (" \t", TITLE)):
            root["title"] = title
            self.publish(json.dumps(root, ensure_ascii=False).encode())
            self.path.unlink(missing_ok=True)
            self.assertEqual(self.ask(), f"set installed 2 3 {shown}\n")


if __name__ == "__main__":
    unittest.main()
