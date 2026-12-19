#!/usr/bin/env python3
"""Tests for the pinned Mesa sources, the driver checks and the packager's use of them.

Needs Git, GNU patch and Bash. No network, no compiler and no real driver.
"""
import contextlib
import importlib.util
import io
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent


def load(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


d = load(HERE / "driver.py", "mesa_driver")
p = load(HERE.parent / "package.py", "peel_package")


def library(soname, code=b"code", machine=183, needed=("libc.so.6",), runpath=None, exports=("f",), build_id=b"\1" * 20):
    """A minimal ELF file with the sections driver.py reads."""
    strings = bytearray(b"\0")

    def text(value):
        at = len(strings)
        strings.extend(value.encode() + b"\0")
        return at

    dynamic = [(1, text(n)) for n in needed] + [(14, text(soname))]
    if runpath is not None:
        dynamic.append((29, text(runpath)))
    symbols = bytes(24) + b"".join(struct.pack("<IBBHQQ", text(n), 0x12, 0, 1, 0, 0) for n in exports)
    sections = {"": b"", ".text": code, ".dynsym": symbols, ".dynstr": bytes(strings),
                ".dynamic": b"".join(struct.pack("<qQ", *x) for x in [*dynamic, (0, 0)])}
    if build_id:
        sections[".note.gnu.build-id"] = struct.pack("<III", 4, 20, 3) + b"GNU\0" + build_id
    names = b"".join(n.encode() + b"\0" for n in [*sections, ".shstrtab"])
    sections[".shstrtab"] = names
    body, headers = bytearray(64), b""
    for name, data in sections.items():
        at = names.index(name.encode() + b"\0") if name else names.index(b"\0")
        headers += struct.pack("<IIQQQQIIQQ", at, 1 if name else 0, 0, 0, len(body), len(data), 0, 0, 1, 0)
        body += data
    head = b"\x7fELF\2\1\1" + bytes(9) + struct.pack("<HHIQQQIHHHHHH", 3, machine, 1, 0, 0, len(body), 0, 64, 0, 0,
                                                    64, len(sections), len(sections) - 1)
    body[:64] = head
    return bytes(body) + headers


class Temp(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def driver(self, name="driver", **changes):
        """A complete fake driver with its build record. changes: file name -> library() arguments."""
        folder = self.root / name
        (folder / "gbm").mkdir(parents=True)
        for file, soname in d.SONAMES.items():
            (folder / file).write_bytes(library(soname, **changes.get(soname, {})))
        pins = d.lock()
        files = d.read(folder)
        info = {"schema": 1, "source": {k: pins[k] for k in ("url", "tag", "commit", "tree", "patched", "patches")},
                "build_id": d.Elf(files[d.GALLIUM]).build_id, "files": {n: d.sha(b) for n, b in files.items()}}
        (folder / "build.json").write_text(json.dumps(info))
        return folder


class DriverTests(Temp):
    def test_lock(self):
        pins = d.lock()
        self.assertRegex(pins["commit"], "^[0-9a-f]{40}$")
        self.assertEqual(len(pins["patches"]), 10)
        for item in pins["patches"]:
            self.assertEqual(d.sha((HERE.parent / item["path"]).read_bytes()), item["sha256"], item["path"])
        listed = {Path(i["path"]).name for i in pins["patches"] if i["path"].startswith("mesa/")}
        self.assertEqual(listed, {f.name for f in (HERE / "patches").iterdir()})

    def test_verify(self):
        self.assertEqual(d.verify(self.driver())["build_id"], "01" * 20)

    def test_verify_refuses(self):
        def edit(folder, change):
            path = folder / "build.json"
            info = json.loads(path.read_text())
            change(info)
            path.write_text(json.dumps(info))

        cases = {
            "changed file": lambda f: (f / "libgbm.so").write_bytes(library("libgbm.so.1", b"other")),
            "missing file": lambda f: (f / "gbm/dri_gbm.so").unlink(),
            "extra file": lambda f: (f / "libvulkan.so").write_bytes(b"x"),
            "no record": lambda f: (f / "build.json").unlink(),
            "other commit": lambda f: edit(f, lambda i: i["source"].update(commit="0" * 40)),
            "other patch": lambda f: edit(f, lambda i: i["source"]["patches"].pop()),
            "empty source": lambda f: edit(f, lambda i: i["source"].clear()),
            "other build ID": lambda f: edit(f, lambda i: i.update(build_id="02" * 20)),
        }
        for number, (name, change) in enumerate(cases.items()):
            folder = self.driver(f"d{number}")
            change(folder)
            with self.subTest(name), self.assertRaises((ValueError, OSError)):
                d.verify(folder)

    def test_elf_rules(self):
        for number, change in enumerate((dict(machine=62), dict(soname="libother.so"), dict(build_id=None),
                                         dict(runpath="$ORIGIN/../gallium"))):
            values = dict(change)
            soname = values.pop("soname", "libEGL.so.1")
            files = d.read(self.driver(f"e{number}"))
            for name in ("libEGL.so", "libEGL.so.1", "libEGL.so.1.0.0"):
                files[name] = library(soname, **values)
            with self.subTest(change), self.assertRaises(ValueError):
                d.check(files)
        # Meson overwrites a build run path with X when it installs.
        d.check(d.read(self.driver("cleared", **{"libEGL.so.1": dict(runpath="XXXX")})))

    def test_compare(self):
        old = self.driver("old")

        def run(**changes):
            folder = self.driver("new", **{d.GALLIUM: changes} if changes else {})
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                broken = d.compare(old, folder)
            shutil.rmtree(folder)
            return broken, out.getvalue()

        broken, text = run()
        self.assertFalse(broken)
        self.assertEqual(text.count("identical"), 5)
        broken, text = run(code=b"c0de", build_id=b"\2" * 20)
        self.assertFalse(broken)
        self.assertIn("section .text: 4 -> 4 bytes, 1 differ", text)
        self.assertIn("section .note.gnu.build-id", text)
        for changes in (dict(exports=("g",)), dict(exports=("f", "g")), dict(needed=("libc.so.6", "libLLVM.so"))):
            broken, text = run(**changes)
            self.assertTrue(broken, changes)
            self.assertIn("DIFFERENT", text)


class PackageTests(Temp):
    def test_release_needs_the_pinned_files(self):
        folder = self.driver()
        (self.root / "SHA256SUMS").write_text("".join(f"{d.sha(b)}  {n}\n" for n, b in d.read(folder).items()))
        here = self.root / "test-device"
        (here / "mesa/patches").mkdir(parents=True)
        for name in ("driver.py", "sources.lock"):
            shutil.copy(HERE / name, here / "mesa")
        shutil.copy(self.root / "SHA256SUMS", here / "mesa")
        with patch.object(p, "HERE", here):
            for rebuilt in (False, True):
                files, info = p.mesa_driver(folder, rebuilt)
                self.assertEqual((set(files), info["build_id"]), (set(d.SONAMES), "01" * 20))
            other = self.driver("other", **{d.GALLIUM: dict(code=b"x")})
            p.mesa_driver(other, True)
            with self.assertRaisesRegex(SystemExit, "differs from mesa/SHA256SUMS"):
                p.mesa_driver(other, False)
            (other / d.GALLIUM).write_bytes(b"damaged")
            for rebuilt in (False, True):
                with self.assertRaisesRegex(SystemExit, "Wrong Mesa driver"):
                    p.mesa_driver(other, rebuilt)

    def test_pins_cover_every_file(self):
        names = [line.split("  ", 1)[1] for line in (HERE / "SHA256SUMS").read_text().splitlines()]
        self.assertEqual(sorted(names), sorted(d.SONAMES))


class SourceTests(Temp):
    """source.sh against a small local repository instead of Mesa."""

    def setUp(self):
        super().setUp()
        self.repo, self.td = self.root / "upstream", self.root / "test-device"
        (self.td / "mesa").mkdir(parents=True)
        shutil.copy(HERE / "source.sh", self.td / "mesa")
        self.repo.mkdir()
        self.lines = [f"line {n}" for n in range(40)]
        (self.repo / "a.c").write_text("\n".join(self.lines) + "\n")
        self.git("init", "-q")
        self.git("config", "core.autocrlf", "false")
        self.git("add", "-A")
        self.git("-c", "user.name=t", "-c", "user.email=t@example.invalid", "commit", "-q", "-m", "x")
        self.commit, self.tree = self.git("rev-parse", "HEAD"), self.git("rev-parse", "HEAD^{tree}")
        self.git("config", "uploadpack.allowAnySHA1InWant", "true")

    def git(self, *args):
        return subprocess.run(["git", "-C", str(self.repo), *args], check=True, capture_output=True, text=True).stdout.strip()

    def hunk(self, at, context=None, shift=0):
        body = [" " + self.lines[at - 1], "-" + self.lines[at], "+changed", " " + self.lines[at + 1]]
        if context:
            body[0] = " " + context
        return f"--- a/a.c\n+++ b/a.c\n@@ -{at + shift},3 +{at + shift},3 @@\n" + "\n".join(body) + "\n"

    def run_source(self, text, ok, patched=None, **pins):
        (self.td / "one.patch").write_text(text)
        want = self.root / "want"
        shutil.rmtree(want, ignore_errors=True)
        want.mkdir()
        lines = list(self.lines)
        lines[20] = "changed"
        (want / "a.c").write_text("\n".join(lines) + "\n")
        digest = d.sha(f"{d.sha((want / 'a.c').read_bytes())}  ./a.c\n".encode())
        pins = {"url": self.repo.as_uri(), "commit": self.commit, "tree": self.tree, "patched": patched or digest, **pins}
        sha = pins.pop("patch", d.sha(text.encode()))
        (self.td / "mesa/sources.lock").write_text("".join(f"{k} {v}\n" for k, v in pins.items()) + f"patch {sha} one.patch\n")
        out = self.root / "out"
        shutil.rmtree(out, ignore_errors=True)
        env = {k: v for k, v in os.environ.items() if k != "PEEL_MESA_GIT"}
        done = subprocess.run(["bash", str(self.td / "mesa/source.sh"), str(out)], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode == 0, ok, done.stdout + done.stderr)
        self.assertEqual(out.exists(), ok)
        if ok:
            self.assertEqual((out / "a.c").read_bytes(), (want / "a.c").read_bytes())
            self.assertFalse((out / ".git").exists())
        return done.stdout + done.stderr

    def test_exact_patch(self):
        self.run_source(self.hunk(20), True)

    def test_stops(self):
        good = self.hunk(20)
        self.assertIn("offset", self.run_source(self.hunk(20, shift=3), False))
        self.assertIn("does not apply exactly", self.run_source(self.hunk(20, context="unknown"), False))
        self.assertIn("one.patch", self.run_source(good, False, patch="0" * 64))
        self.assertIn("Wrong Mesa tree", self.run_source(good, False, tree="0" * 40))
        self.run_source(good, False, commit="0" * 40)
        self.assertIn("Wrong patched sources", self.run_source(good, False, patched="0" * 64))

    def test_existing_output_is_kept(self):
        self.run_source(self.hunk(20), True)
        (self.root / "out/mine").write_text("x")
        done = subprocess.run(["bash", str(self.td / "mesa/source.sh"), str(self.root / "out")], capture_output=True, text=True)
        self.assertNotEqual(done.returncode, 0)
        self.assertTrue((self.root / "out/mine").exists())


if __name__ == "__main__":
    unittest.main()
