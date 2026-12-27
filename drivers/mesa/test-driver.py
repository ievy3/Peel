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
APP = HERE.parent.parent / "test-device" if HERE.parent.name == "drivers" else HERE.parent


def load(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


d = load(HERE / "driver.py", "mesa_driver")
p = load(APP / "package.py", "peel_package")


def library(soname, code=b"code", machine=183, needed=("libc.so.6",), runpath=None, rpath=None, cleared=None, exports=("f",), build_id=b"\1" * 20):
    """A minimal ELF file with the sections driver.py reads."""
    strings = bytearray(b"\0")

    def text(value):
        at = len(strings)
        strings.extend(value.encode() + b"\0")
        return at

    dynamic = [(1, text(n)) for n in needed] + [(14, text(soname))]
    if runpath is not None:
        dynamic.append((29, text(runpath)))
    if rpath is not None:
        dynamic.append((15, text(rpath)))
    if cleared is not None:
        text(cleared)  # What Meson leaves behind: the string without a tag.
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


SOURCE = ("url", "tag", "commit", "tree", "patched", "patches")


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
        info = {"schema": 1, "source": {k: pins[k] for k in SOURCE},
                "build_id": d.Elf(files[d.GALLIUM]).build_id, "files": {n: d.sha(b) for n, b in files.items()}}
        (folder / "build.json").write_text(json.dumps(info))
        return folder


class DriverTests(Temp):
    def test_lock(self):
        pins = d.lock()
        self.assertRegex(pins["commit"], "^[0-9a-f]{40}$")
        self.assertEqual(len(pins["patches"]), 10)
        for item in pins["patches"]:
            root = HERE.parent if item["path"].startswith("mesa/") else APP
            self.assertEqual(d.sha((root / item["path"]).read_bytes()), item["sha256"], item["path"])
        listed = {Path(i["path"]).name for i in pins["patches"] if i["path"].startswith("mesa/")}
        self.assertEqual(listed, {f.name for f in (HERE / "patches").iterdir()})

    def test_verify(self):
        self.assertEqual(d.verify(self.driver())["build_id"], "01" * 20)

    def edit(self, folder, change):
        path = folder / "build.json"
        info = json.loads(path.read_text())
        change(info)
        path.write_text(json.dumps(info))

    def broken_sources(self):
        """Every way to get the source entry wrong: each key missing or changed, the patches reordered."""
        yield "no source", lambda i: i.pop("source")
        yield "source is a list", lambda i: i.update(source=list(SOURCE))
        yield "extra key", lambda i: i["source"].update(note="x")
        for key in SOURCE:
            yield "missing " + key, lambda i, key=key: i["source"].pop(key)
            yield "empty " + key, lambda i, key=key: i["source"].update({key: None})
        for key in SOURCE[:-1]:
            yield "changed " + key, lambda i, key=key: i["source"].update({key: i["source"][key][:-1] + "x"})
        yield "only patched", lambda i: i.update(source={"patched": i["source"]["patched"]})
        yield "patch missing", lambda i: i["source"]["patches"].pop()
        yield "patches reordered", lambda i: i["source"]["patches"].reverse()
        yield "patch hash", lambda i: i["source"]["patches"][3].update(sha256="0" * 64)
        yield "patch path", lambda i: i["source"]["patches"][3].update(path="other.patch")

    def test_verify_needs_the_whole_source_entry(self):
        folder = self.driver()
        good = (folder / "build.json").read_text()
        for name, change in self.broken_sources():
            (folder / "build.json").write_text(good)
            self.edit(folder, change)
            with self.subTest(name), self.assertRaisesRegex(ValueError, "pinned sources"):
                d.verify(folder)
            # The packager applies the same rule to a release and to a local build.
            for rebuilt in (False, True):
                with self.subTest(name, rebuilt=rebuilt), self.assertRaisesRegex(SystemExit, "pinned sources"):
                    p.mesa_driver(folder, rebuilt)
        (folder / "build.json").write_text("[]")
        with self.assertRaises(ValueError):
            d.verify(folder)

    def test_verify_refuses(self):
        edit = self.edit
        cases = {
            "changed file": lambda f: (f / "libgbm.so").write_bytes(library("libgbm.so.1", b"other")),
            "missing file": lambda f: (f / "gbm/dri_gbm.so").unlink(),
            "extra file": lambda f: (f / "libvulkan.so").write_bytes(b"x"),
            "no record": lambda f: (f / "build.json").unlink(),
            "no file list": lambda f: edit(f, lambda i: i.pop("files")),
            "no build ID": lambda f: edit(f, lambda i: i.pop("build_id")),
            "other schema": lambda f: edit(f, lambda i: i.update(schema=2)),
            "other build ID": lambda f: edit(f, lambda i: i.update(build_id="02" * 20)),
        }
        for number, (name, change) in enumerate(cases.items()):
            folder = self.driver(f"d{number}")
            change(folder)
            with self.subTest(name), self.assertRaises((ValueError, OSError)):
                d.verify(folder)

    def test_elf_rules(self):
        for number, change in enumerate((dict(machine=62), dict(soname="libother.so"), dict(build_id=None),
                                         dict(runpath="$ORIGIN/../gallium"), dict(rpath="/usr/lib"),
                                         dict(runpath="XXXX"), dict(rpath="XXXX"), dict(runpath=""))):
            values = dict(change)
            soname = values.pop("soname", "libEGL.so.1")
            files = d.read(self.driver(f"e{number}"))
            for name in ("libEGL.so", "libEGL.so.1", "libEGL.so.1.0.0"):
                files[name] = library(soname, **values)
            with self.subTest(change), self.assertRaises(ValueError):
                d.check(files)
        # Meson removes the tag when it installs. The X string that stays in .dynstr is not a run path.
        d.check(d.read(self.driver("cleared", **{"libEGL.so.1": dict(cleared="XXXX")})))

    def test_compare_refuses_run_paths(self):
        clean = self.driver("clean", **{"libEGL.so.1": dict(cleared="XXXX")})
        for number, change in enumerate((dict(runpath="XXXX"), dict(rpath="XXXX"), dict(runpath="/build/src/gallium"))):
            tagged = self.driver(f"t{number}", **{"libEGL.so.1": change})
            for old, new in ((clean, tagged), (tagged, clean), (tagged, tagged)):
                with self.subTest(change), contextlib.redirect_stdout(io.StringIO()), \
                        self.assertRaisesRegex(ValueError, "run path"):
                    d.compare(old, new)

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


class InstallTests(Temp):
    def content(self, folder):
        return {f.relative_to(folder).as_posix(): f.read_bytes() for f in folder.rglob("*") if f.is_file()}

    def setUp(self):
        super().setUp()
        self.new = self.driver("input", **{d.GALLIUM: dict(code=b"new")})
        self.dest = self.root / "build/runtime/mesa"

    def old(self):
        self.dest.parent.mkdir(parents=True)
        self.driver("build/runtime/mesa")
        return self.content(self.dest)

    def clean(self):
        self.assertEqual([f.name for f in self.dest.parent.iterdir()], ["mesa"])

    def test_install(self):
        want = self.content(self.new)
        d.install(self.new, self.dest)
        self.assertEqual(self.content(self.dest), want)
        self.driver("input2")
        d.install(self.root / "input2", self.dest)
        self.assertEqual(self.content(self.dest), self.content(self.root / "input2"))
        self.assertEqual(self.content(self.new), want)
        self.clean()

    def test_input_is_the_destination(self):
        want = self.old()
        (self.root / "link").symlink_to(self.dest, target_is_directory=True)
        for name in (self.dest, self.dest / "../mesa", self.root / "link"):
            d.install(name, self.dest)
            self.assertEqual(self.content(self.dest), want)
        self.clean()

    def test_destination_is_a_link(self):
        self.dest.parent.mkdir(parents=True)
        self.dest.symlink_to(self.new, target_is_directory=True)
        want = self.content(self.new)
        d.install(self.new, self.dest)
        self.assertEqual(self.content(self.new), want)
        # A link to another folder is replaced. The folder behind it stays.
        other = self.driver("other")
        d.install(other, self.dest)
        self.assertFalse(self.dest.is_symlink())
        self.assertEqual(self.content(self.new), want)
        self.clean()

    def test_nested_paths(self):
        inner = self.new / "inner/mesa"
        with self.assertRaisesRegex(ValueError, "inside each other"):
            d.install(self.new, inner)
        self.assertFalse(inner.parent.exists())
        self.dest.mkdir(parents=True)
        nested = self.driver("build/runtime/mesa/nested")
        want = self.content(self.dest)
        with self.assertRaisesRegex(ValueError, "inside each other"):
            d.install(nested, self.dest)
        self.assertEqual(self.content(self.dest), want)

    def test_failures_keep_the_old_driver(self):
        want = self.old()
        copytree, rename = shutil.copytree, os.rename

        def half(source, target, *args, **kwargs):
            copytree(source, target, *args, **kwargs)
            if Path(target).name == "new":  # copytree calls itself for gbm/.
                (target / "libEGL.so").write_bytes(b"cut off")

        def full(source, target):
            target.mkdir()
            raise OSError("disk full")

        def second(source, target):
            if Path(source).name == "new":
                raise OSError("no rename")
            rename(source, target)

        for name, where, what, error in (("copytree", d.shutil, half, ValueError), ("copytree", d.shutil, full, OSError),
                                         ("rename", d.os, second, OSError)):
            with self.subTest(what.__name__), patch.object(where, name, what), self.assertRaises(error):
                d.install(self.new, self.dest)
            self.assertEqual(self.content(self.dest), want)
            self.clean()
        (self.new / "libgbm.so").unlink()
        with self.assertRaises(ValueError):
            d.install(self.new, self.dest)
        self.assertEqual(self.content(self.dest), want)

    def test_build_script(self):
        # Run the step of build.sh itself, with MESA_DRIVER set to the folder it installs to.
        script = (APP / "build.sh").read_text(encoding="utf-8")
        self.assertNotIn("rm -rf build/runtime/mesa", script)
        step, = [line for line in script.splitlines() if "driver.py install" in line]
        want = self.old()
        (self.root / "standalone").symlink_to(HERE.parent, target_is_directory=True)
        for driver in (self.dest, self.new):
            subprocess.run(["bash", "-euc", step], cwd=self.root, env={**os.environ, "driver": str(driver)}, check=True)
            self.assertEqual(self.content(self.dest), want if driver == self.dest else self.content(self.new))
        self.clean()


class BuildTests(Temp):
    """build.sh of this folder with stand-ins for the compiler tools."""

    def setUp(self):
        super().setUp()
        self.td, tools = self.root / "test-device", self.root / "tools"
        shutil.copytree(APP / "r24u", self.td / "r24u", ignore=lambda _, names: [n for n in names if not n.endswith(".ini")])
        (self.td / "mesa").mkdir()
        shutil.copy(HERE / "build.sh", self.td / "mesa")
        (self.td / "mesa/source.sh").write_text('mkdir "$1"\n')
        (self.td / "mesa/driver.py").write_text("import os, sys\nsys.exit(int(os.environ.get('FAIL', 0)))\n")
        tools.mkdir()
        for name, text in {
            "meson": """case $1 in --version) echo 1.12.1 ;; setup) mkdir -p "$2" ;;
install) p=$DESTDIR/data/3ds-dev/mesa26/lib; mkdir -p "$p/gbm"
for f in libgallium-26.3.1.so libEGL.so.1.0.0 libGLESv2.so.2.0.0 libgbm.so.1.0.0 gbm/dri_gbm.so; do echo "$f" >"$p/$f"; done ;; esac""",
            "ninja": """[ "$2" = host-build ] || exit 0; shift 4; for f; do mkdir -p "host-build/${f%/*}"; echo x >"host-build/$f"; done""",
            "aarch64-linux-gnu-strip": ":",
        }.items():
            (tools / name).write_text("#!/bin/sh\nset -e\n" + text + "\n")
            (tools / name).chmod(0o755)
        (self.root / "tmp").mkdir()
        self.env = {**os.environ, "PATH": f"{tools}:{os.environ['PATH']}", "TMPDIR": str(self.root / "tmp")}
        self.env.pop("MESA_WORK", None)
        self.place = self.root / "place"
        # Folders of someone else next to the output.
        for name in ("out.part", ".mesa-build.mine"):
            (self.place / name).mkdir(parents=True)
            (self.place / name / "keep").write_text("x")

    def build(self, **env):
        return subprocess.run(["bash", str(self.td / "mesa/build.sh"), str(self.place / "out")],
                              env={**self.env, **env}, capture_output=True, text=True)

    def left(self):
        self.assertEqual(list((self.root / "tmp").iterdir()), [])
        for name in ("out.part", ".mesa-build.mine"):
            self.assertTrue((self.place / name / "keep").exists(), name)
        return sorted(f.name for f in self.place.iterdir())

    def test_output(self):
        done = self.build()
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertEqual(self.left(), [".mesa-build.mine", "out", "out.part"])
        self.assertEqual(set(d.SONAMES), {f.relative_to(self.place / "out").as_posix()
                                          for f in (self.place / "out").rglob("*") if f.is_file()})
        self.assertNotEqual(self.build().returncode, 0)
        self.assertTrue((self.place / "out/libEGL.so").exists())

    def test_failure_removes_only_its_own_folders(self):
        self.assertNotEqual(self.build(FAIL="1").returncode, 0)
        self.assertEqual(self.left(), [".mesa-build.mine", "out.part"])
        (self.td / "mesa/source.sh").write_text("exit 1\n")
        self.assertNotEqual(self.build().returncode, 0)
        self.assertEqual(self.left(), [".mesa-build.mine", "out.part"])

    def test_work_folder_is_kept(self):
        work = self.root / "work"
        done = self.build(MESA_WORK=str(work))
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertTrue((work / "mesa/build-gl").is_dir())
        self.left()


class PackageTests(Temp):
    def test_release_needs_the_pinned_files(self):
        folder = self.driver()
        (self.root / "SHA256SUMS").write_text("".join(f"{d.sha(b)}  {n}\n" for n, b in d.read(folder).items()))
        here = self.root / "standalone"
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
