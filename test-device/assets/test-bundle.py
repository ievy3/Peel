#!/usr/bin/env python3
"""Tests for bundle.py and for the file list of package.py."""
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent


def module(name, file):
    spec = importlib.util.spec_from_file_location(name, file)
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


b = module("bundle", HERE / "bundle.py")
p = module("peel_package", HERE.parent / "package.py")


class BundleTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.td = Path(tmp.name) / "standalone"
        self.assets = self.td / "assets"
        shutil.copytree(HERE, self.assets)
        self.entries, self.digest = b.lock()
        for _, source, _, _ in self.entries:
            (self.td / source).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(b.source_file(HERE, source), self.td / source)
        self.lock = self.assets / "assets.lock"

    def load(self):
        return b.load(p.ASSETS_SHA256, self.assets)

    def refused(self, text):
        with self.assertRaisesRegex(ValueError, text):
            self.load()

    def test_repository(self):
        self.assertEqual(self.digest, p.ASSETS_SHA256)
        files = b.load(p.ASSETS_SHA256)
        self.assertEqual(files, self.load())
        self.assertEqual(len(files), len(self.entries))
        self.assertEqual(p.app_assets(), files)
        # Every notice is listed as one, so it cannot be dropped as an ordinary file.
        notices = {n for n in files if n.startswith("runtime/licenses/")}
        marked = {line.split("\t")[2] for line in self.lock.read_text(encoding="utf-8").splitlines() if "\tnotice\t" in line}
        self.assertEqual(notices, marked)
        self.assertEqual(len(notices), 12)

    def test_each_file_missing_or_changed(self):
        for _, source, _, _ in self.entries:
            file = self.td / source
            good = file.read_bytes()
            changes = {"missing": None, "empty": b"", "cut off": good[:-1], "longer": good + b"\n",
                       "one bit": good[:len(good) // 2] + bytes([good[len(good) // 2] ^ 1]) + good[len(good) // 2 + 1:],
                       "line ends": good.replace(b"\n", b"\r\n")}
            for name, data in changes.items():
                with self.subTest(source, change=name):
                    file.unlink(missing_ok=True)
                    if data is not None:
                        file.write_bytes(data)
                    self.refused("missing" if data is None else "differs")
            file.write_bytes(good)
        self.load()

    def test_unexpected_files(self):
        for name in ("new.txt", "licenses/new.txt", ".hidden", "sub/deep/new"):
            file = self.assets / "files" / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_bytes(b"x")
            with self.subTest(name):
                self.refused("not in assets.lock")
            file.unlink()
        for target in ("logo.png", "nowhere", "licenses"):
            link = self.assets / "files/link"
            link.symlink_to(target)
            with self.subTest(link=target):
                self.refused("not in assets.lock")
            link.unlink()

    def test_links(self):
        logo = self.assets / "files/logo.png"
        logo.rename(self.td / "logo.png")
        logo.symlink_to(self.td / "logo.png")
        self.refused("is a link")
        logo.unlink()
        (self.td / "logo.png").rename(logo)
        (self.td / "vendor").rename(self.td / "other")
        (self.td / "vendor").symlink_to("other")
        self.refused("is a link")

    def test_changed_list(self):
        good = self.lock.read_text(encoding="utf-8")
        head = [line for line in good.splitlines() if line.startswith("#")]
        lines = [line for line in good.splitlines() if not line.startswith("#")]
        swap = lambda i, a, c: [line.replace(a, c) if n == i else line for n, line in enumerate(lines)]
        digest, size, _ = lines[1].split("\t", 2)
        changed_digest = ("1" if digest[0] == "0" else "0") + digest[1:]
        cases = {
            "entry removed": lines[1:], "notice removed": [x for x in lines if "Azahar.txt" not in x],
            "entry repeated": lines + lines[-1:], "other order": lines[::-1], "no entries": [],
            "other license": swap(0, "OFL-1.1", "MIT"), "other origin": swap(0, "Adobe", "nobody"),
            "other size": swap(1, f"\t{size}\t", f"\t{int(size)+1}\t"),
            "other hash": swap(1, digest, changed_digest),
            "field missing": [lines[0].rsplit("\t", 1)[0]] + lines[1:],
            "outside": swap(0, "vendor/NotoSansKR", "../NotoSansKR"),
            "absolute": swap(0, "vendor/NotoSansKR", "/vendor/NotoSansKR"),
            "app path outside": swap(3, "\tprobe.3dsx\t", "\t../probe.3dsx\t"),
            "app path with a dot": swap(0, "\tNotoSansKR-600.ttf\t", "\t./NotoSansKR-600.ttf\t"),
            "dot inside": swap(4, "\truntime/licenses/", "\truntime/./licenses/"),
            "source with a dot": swap(0, "\tvendor/", "\tvendor/./"),
        }
        for name, changed in cases.items():
            self.lock.write_text("\n".join(head + changed) + "\n", encoding="utf-8")
            with self.subTest(name):
                self.assertNotEqual(changed, lines)
                self.refused("assets.lock")
        self.lock.write_text(good, encoding="utf-8")
        self.load()
        # A correct new hash in the list still needs the new pin in package.py.
        logo = self.assets / "files/logo.png"
        old = logo.read_bytes()
        logo.write_bytes(old + b"x")
        self.lock.write_text(good.replace(b.sha(old), b.sha(old + b"x")).replace(str(len(old)), str(len(old) + 1)),
                             encoding="utf-8")
        b.load(None, self.assets)
        self.refused("bundle SHA-256")

    def test_paths(self):
        for text in ("a", "a/b.txt", ".hidden", "a..b/c", "Peel-3DS_1.png"):
            self.assertEqual(b.path(text), text)
        # The updater refuses these in a package, so the list must not hold them.
        for text in ("", ".", "..", "./a", "a/.", "a/./b", "../a", "a/../b", "a/..", "/a", "a/", "a//b", "a\\b", "a b",
                     "C:/a", "a\n"):
            with self.subTest(text), self.assertRaisesRegex(ValueError, "has the path"):
                b.path(text)

    def test_command(self):
        run = lambda: subprocess.run([sys.executable, "-B", str(self.assets / "bundle.py")], capture_output=True, text=True)
        self.assertEqual(run().stdout.split()[0], p.ASSETS_SHA256)
        (self.assets / "files/probe.3dsx").unlink()
        done = run()
        self.assertNotEqual(done.returncode, 0)
        self.assertIn("probe.3dsx is missing", done.stderr)


class PackageTests(unittest.TestCase):
    def test_file_list(self):
        names = (HERE.parent / "package-files.txt").read_text(encoding="utf-8").splitlines()
        self.assertEqual(names, sorted(set(names)))
        p.check_names(names)
        for change in (names[1:], names + ["store/apps/peel3ds/new"]):
            with self.assertRaisesRegex(SystemExit, "package-files.txt"):
                p.check_names(change)
        # Every asset reaches the package.
        self.assertLessEqual({p.APP + n for n in b.load()}, set(names))

    def test_no_release_zip_is_an_input(self):
        for name in ("build.sh", "build-updater.sh"):
            text = (HERE.parent / name).read_text(encoding="utf-8")
            self.assertNotRegex(text, r"unzip|BananaOS-aarch64\.zip|installation ZIP")
            done = subprocess.run(["bash", str(HERE.parent / name), "old.zip", "source", "new.zip", "inputs"],
                                  capture_output=True, text=True)
            self.assertEqual(done.returncode, 2)
            self.assertIn("Usage", done.stderr)


if __name__ == "__main__":
    unittest.main()
