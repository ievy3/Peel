#!/usr/bin/env python3
"""Test tree.py and edit.py, and that state/build-core.sh refuses a wrong patch set.

Usage: test-tree.py <source directory with the current test-device as standalone/>
The source directory is not changed."""
import importlib.util
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = None
spec = importlib.util.spec_from_file_location("tree", HERE / "tree.py")
tree = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tree)


class Listing(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name) / "core"
        (self.root / "src").mkdir(parents=True)
        (self.root / "src/a.cpp").write_bytes(b"one\n")
        (self.root / "src/a.cpp").chmod(0o644)
        (self.root / "link").symlink_to("src/a.cpp")
        self.before = tree.entries(self.root, True), tree.digest(self.root)

    def changed(self):
        self.assertNotEqual(self.before[0], tree.entries(self.root, True))
        return self.before[1] != tree.digest(self.root)

    def test_same(self):
        self.assertEqual(self.before, (tree.entries(self.root, True), tree.digest(self.root)))

    def test_content(self):
        (self.root / "src/a.cpp").write_bytes(b"onE\n")
        self.assertTrue(self.changed())

    def test_line_end(self):
        (self.root / "src/a.cpp").write_bytes(b"one\r\n")
        self.assertTrue(self.changed())

    def test_added_file(self):
        (self.root / "src/a.cpp.orig").write_bytes(b"")
        self.assertTrue(self.changed())

    def test_added_directory(self):
        (self.root / "empty").mkdir()
        self.assertTrue(self.changed())

    def test_removed(self):
        (self.root / "src/a.cpp").unlink()
        self.assertTrue(self.changed())

    def test_renamed(self):
        (self.root / "src/a.cpp").rename(self.root / "src/b.cpp")
        self.assertTrue(self.changed())

    def test_link(self):
        (self.root / "link").unlink()
        (self.root / "link").symlink_to("src")
        self.assertTrue(self.changed())

    def test_link_to_file(self):
        (self.root / "link").unlink()
        (self.root / "link").write_bytes(b"one\n")
        self.assertTrue(self.changed())

    def test_mode_is_listed_but_not_locked(self):
        (self.root / "src/a.cpp").chmod(0o755)
        self.assertFalse(self.changed())

    def test_empty_or_missing(self):
        for path in (self.root / "none", self.root / "new"):
            if path.name == "new":
                path.mkdir()
            with self.assertRaises(SystemExit):
                tree.digest(path)

    def test_check(self):
        with self.assertRaisesRegex(SystemExit, "differ from tree.lock"):
            tree.main(["check", "common", str(self.root)])
        with self.assertRaises(SystemExit):
            tree.main(["check", "other", str(self.root)])


class PatchSet(unittest.TestCase):
    """build-core.sh stops before any compiler runs when the patch set is not right."""

    @classmethod
    def setUpClass(cls):
        # A full copy: build-core.sh copies core/ as it is, so a link would reach the caller's files.
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.work = Path(temp.name)
        cls.source = cls.work / "src"
        shutil.copytree(SOURCE, cls.source, symlinks=True)

    def setUp(self):
        shutil.rmtree(self.source / "standalone")
        shutil.copytree(SOURCE / "standalone", self.source / "standalone", symlinks=True)
        shutil.rmtree(self.work / "out", ignore_errors=True)
        self.patches = self.source / "standalone/patches/core"

    def build(self):
        env = dict(os.environ, PEEL_CHECK_ONLY="1")
        done = subprocess.run(["bash", self.source / "standalone/state/build-core.sh", self.source, self.work / "out"],
                              env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        return done.returncode, done.stdout

    def refused(self, message):
        code, text = self.build()
        self.assertNotEqual(code, 0)
        self.assertIn(message, text)

    def names(self):
        return (self.patches / "series").read_text().split()

    def test_unlisted_patch(self):
        (self.patches / "series").write_text("\n".join(self.names()[:-1]) + "\n")
        self.refused("does not list every patch exactly once")

    def test_missing_patch(self):
        (self.patches / self.names()[0]).unlink()
        self.refused("does not list every patch exactly once")

    def test_last_line_without_newline(self):
        # The last patch is applied all the same.
        (self.patches / "series").write_text("\n".join(self.names()))
        code, text = self.build()
        self.assertEqual(code, 0, text)

    def test_offset(self):
        first = self.patches / self.names()[0]
        data = first.read_bytes()
        # The second hunk of logging/backend.cpp says one line less than it is.
        self.assertEqual(data.count(b"@@ -814,"), 1)
        first.write_bytes(data.replace(b"@@ -814,", b"@@ -813,"))
        self.refused("applies at other lines than it says")

    def test_every_older_header_is_pinned(self):
        root = self.source / "standalone"
        copies = {path.relative_to(root).as_posix() for path in root.rglob("peel_api.h")}
        pinned = [line.split()[1] for line in (self.patches / "headers.sha256").read_text().splitlines()]
        # build-core.sh compares the one in r35net with the patched core.
        self.assertEqual(sorted(copies - {"r35net/peel_api.h"}), sorted(pinned))

    def test_changed_header(self):
        root = self.source / "standalone"
        for name in sorted(path.relative_to(root).as_posix() for path in root.rglob("peel_api.h")):
            with self.subTest(name):
                self.setUp()
                data = (root / name).read_bytes()
                self.assertEqual(data.count(b"PEEL_KIND_DLC = 4"), 1)
                (root / name).write_bytes(data.replace(b"PEEL_KIND_DLC = 4", b"PEEL_KIND_DLC = 99"))
                self.refused("peel_api.h")
                self.assertFalse((self.work / "out/build").exists())

    def test_missing_header(self):
        (self.source / "standalone/r25.2/cia/peel_api.h").unlink()
        self.refused("differs from patches/core/headers.sha256")

    def test_changed_source(self):
        with open(self.source / "standalone/state/peel_state_stream.h", "a", newline="\n") as file:
            file.write("\n")
        self.refused("The common core sources differ from tree.lock")

    def test_changed_scale_controller(self):
        with open(self.source / "standalone/play-card/peel_dynamic.h", "ab") as header:
            header.write(b"\n")
        self.refused("The opengl core sources differ from tree.lock")

    def test_changed_vulkan_controller(self):
        with open(self.source / "standalone/vulkan/peel_vk_scale.h", "ab") as header:
            header.write(b"\n")
        self.refused("The vulkan core sources differ from tree.lock")

    def test_open_and_save_give_the_same_patches(self):
        before = {path.name: path.read_bytes() for path in self.patches.iterdir() if path.is_file()}
        tool = [sys.executable, "-B", self.patches / "edit.py"]
        subprocess.run([*tool, "open", self.source, self.work / "out"], check=True)
        subprocess.run([*tool, "save", self.work / "out"], check=True)
        after = {path.name: path.read_bytes() for path in self.patches.iterdir() if path.is_file()}
        self.assertEqual(before.keys(), after.keys())
        self.assertEqual([], [name for name in before if before[name] != after[name]])


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    SOURCE = Path(sys.argv.pop()).resolve(strict=True)
    unittest.main()
