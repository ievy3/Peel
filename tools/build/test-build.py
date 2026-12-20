#!/usr/bin/env python3
"""Test build.sh and toolchain.py with small stand-ins for the sources and the compiler steps."""
import hashlib
import importlib.util
import io
import json
import os
import shutil
import subprocess
import tarfile
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("toolchain", ROOT / "tools/build/toolchain.py")
toolchain = importlib.util.module_from_spec(spec)
spec.loader.exec_module(toolchain)
PROGRAMS = ("azahar_libretro.so", "azahar_dynamic_libretro.so", "peel", "library", "peel-cia", "menutrim")

# Takes the place of test-device/build.sh. It also records what build.sh hands over.
INNER = r'''set -e
[ ! -e "$(dirname "$0")/fail" ] || { mkdir -p "$1/build"; echo broken >&2; exit 7; }
mkdir -p "$1/build/bin/Release" "$1/build/runtime/mesa/gbm"
cat "$1/core.txt" "$1/cheats/new.txt" >"$2"
echo "${PEEL_PGO:-none} ${CFLAGS:-none} ${PEEL_CHECK_ONLY:-none} $TZ" >"$1/build/bin/Release/azahar_libretro.so"
for f in azahar_dynamic_libretro.so peel library peel-cia menutrim runtime/mesa/gbm/dri_gbm.so; do echo "$f" >"$1/build/$f"; done
[ ! -e "$1/cheats/old.txt" ]
'''


class BuildTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.place = Path(temp.name)
        self.repo = self.place / "repo"
        for name in ("build.sh", "tools/build/toolchain.py", "tools/build/toolchain.lock", "tools/ci/lib.sh",
                     "tools/ci/fetch-inputs.sh"):
            (self.repo / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(ROOT / name, self.repo / name)
        (self.repo / "test-device/state").mkdir(parents=True)
        shutil.copy(ROOT / "test-device/state/release-path.sh", self.repo / "test-device/state")
        (self.repo / "cheats").mkdir()
        (self.repo / "test-device/build.sh").write_text(INNER)
        (self.repo / "cheats/new.txt").write_text("cheats\n")
        self.archive = self.place / "source.tar.gz"
        with tarfile.open(self.archive, "w:gz") as tar:
            for name in ("core.txt", "cheats/old.txt", "standalone/build.sh"):
                data = name.encode() + b"\n"
                info = tarfile.TarInfo(name)
                info.size = len(data)
                tar.addfile(info, io.BytesIO(data))
        data = self.archive.read_bytes()
        (self.repo / "tools/ci/inputs.lock").write_text(
            f"peel-source-v0.2.10 {len(data)} {hashlib.sha256(data).hexdigest()} https://example.invalid/source\n")
        # build.sh looks here first, so this takes the place of the real package list.
        self.tools = self.place / "tools"
        (self.tools / "bin").mkdir(parents=True)
        self.packages(toolchain.lock())
        self.temp = self.place / "temp"
        self.temp.mkdir()
        self.out = self.place / "result/out"

    def packages(self, versions):
        cases = "".join(f"'{name}') printf 'installed %s' '{version}';;\n" for name, version in versions.items())
        script = self.tools / "bin/dpkg-query"
        script.write_text(f'#!/bin/sh\ncase $3 in\n{cases}*) exit 1;;\nesac\n')
        script.chmod(0o755)

    def build(self, *args, **env):
        return subprocess.run(["bash", str(self.repo / "build.sh"), *map(str, args)], capture_output=True, text=True,
                              env={**os.environ, "PEEL_MESON": str(self.tools), "TMPDIR": str(self.temp), **env})

    def refuse(self, text, *args, **env):
        done = self.build(*args, **env)
        self.assertNotEqual(done.returncode, 0, done.stdout)
        self.assertIn(text, done.stdout + done.stderr)
        self.clean()

    def clean(self, *left):
        """No output, no partial output and no temporary files."""
        parent = self.out.parent
        self.assertEqual(sorted(p.name for p in parent.iterdir()) if parent.exists() else [], sorted(left))
        self.assertEqual(list(self.temp.iterdir()), [])

    def test_build(self):
        done = self.build("--source", self.archive, self.out, CFLAGS="-O0", PEEL_CHECK_ONLY="1", TZ="Asia/Seoul")
        self.assertEqual(done.returncode, 0, done.stderr)
        self.clean("out")
        names = {*PROGRAMS, "Peel-3DS-local.zip", "mesa/gbm/dri_gbm.so", "build.json", "SHA256SUMS"}
        self.assertEqual({p.relative_to(self.out).as_posix() for p in self.out.rglob("*") if p.is_file()}, names)
        self.assertEqual((self.out / "Peel-3DS-local.zip").read_text(), "core.txt\ncheats\n")
        # PGO is on, and settings of the caller do not reach the build.
        self.assertEqual((self.out / "azahar_libretro.so").read_text(), "1 none none UTC\n")
        sums = dict(reversed(line.split("  ")) for line in (self.out / "SHA256SUMS").read_text().splitlines())
        self.assertEqual(set(sums), names - {"SHA256SUMS"})
        for name, digest in sums.items():
            self.assertEqual(hashlib.sha256((self.out / name).read_bytes()).hexdigest(), digest)
        record = json.loads((self.out / "build.json").read_text())
        self.assertEqual(record["cores"], "PGO and LTO")
        self.assertTrue(record["toolchain"]["matches_lock"])
        self.assertNotIn(str(self.place), (self.out / "build.json").read_text())
        # Again, in another place: the same bytes.
        other = self.place / "another/place"
        self.assertEqual(self.build("--source", self.archive, other).returncode, 0)
        self.assertEqual((other / "SHA256SUMS").read_bytes(), (self.out / "SHA256SUMS").read_bytes())

    def test_fast(self):
        self.assertEqual(self.build("--fast", "--source", self.archive, self.out, PEEL_PGO="1").returncode, 0)
        self.assertTrue((self.out / "azahar_libretro.so").read_text().startswith("none "))
        self.assertEqual(json.loads((self.out / "build.json").read_text())["cores"], "no PGO, no LTO")

    def test_usage(self):
        for args in ((), ("--source",), ("--other", self.out), (self.out, self.out), ("",)):
            with self.subTest(args):
                self.refuse("Usage", *args)

    def test_existing_output(self):
        self.out.mkdir(parents=True)
        (self.out / "keep").write_text("mine")
        done = self.build("--source", self.archive, self.out)
        self.assertNotEqual(done.returncode, 0)
        self.assertIn("already exists", done.stderr)
        self.clean("out")
        self.assertEqual([p.name for p in self.out.iterdir()], ["keep"])

    def test_source_archive(self):
        data = self.archive.read_bytes()
        self.archive.write_bytes(data[:-1] + bytes([data[-1] ^ 1]))
        self.refuse("SHA-256 mismatch", "--source", self.archive, self.out)
        self.archive.write_bytes(data + b"x")
        self.refuse("expected", "--source", self.archive, self.out)
        self.refuse("No such file", "--source", self.place / "missing", self.out)

    def test_packages(self):
        pins = toolchain.lock()
        self.packages({n: v for n, v in pins.items() if n != "cmake"})
        self.refuse("Missing packages: cmake", "--source", self.archive, self.out)
        self.packages({**pins, "cmake": "9.9"})
        self.refuse("differ from toolchain.lock", "--strict", "--source", self.archive, self.out)
        done = self.build("--source", self.archive, self.out)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn("cmake is 9.9", done.stderr)
        record = json.loads((self.out / "build.json").read_text())["toolchain"]
        self.assertFalse(record["matches_lock"])
        self.assertEqual(record["packages"]["cmake"], "9.9")

    def test_failed_build(self):
        (self.repo / "test-device/fail").touch()
        self.refuse("broken", "--source", self.archive, self.out)

    def test_release_path(self):
        script = ROOT / "test-device/state/release-path.sh"
        place = self.place / "cores"
        for name in ("core-src", "build"):
            (place / name).mkdir(parents=True)
        (place / "core-src/file").write_text("source\n")
        release = Path("/root/build/peel-r22-9467905")
        seen = lambda: os.access("/root", os.X_OK) and release.exists()
        before = seen()
        run = lambda code, **env: subprocess.run(
            ["bash", str(script), str(place), "sh", "-c", code], capture_output=True, text=True, env={**os.environ, **env})
        done = run('pwd; cat ../core/file; echo "$SOURCE_DATE_EPOCH" >made', SOURCE_DATE_EPOCH="5")
        self.assertEqual((done.returncode, done.stdout), (0, f"{release}/build\nsource\n"), done.stderr)
        self.assertEqual((place / "build/made").read_text(), "5\n")
        # The caller owns the results, also when sudo made the mount.
        self.assertEqual((place / "build/made").stat().st_uid, os.getuid())
        self.assertEqual(run("exit 7").returncode, 7)
        self.assertEqual(seen(), before)
        self.assertNotIn(str(release), Path("/proc/self/mounts").read_text())
        (place / "core-src/file").unlink()
        (place / "core-src").rmdir()
        self.assertNotEqual(run("true").returncode, 0)

    def test_lock(self):
        path = self.place / "toolchain.lock"
        for text in ("", "# only a comment\n", "cmake\n", "cmake 1\n", "cmake\t\n", "cmake\t1\ncmake\t2\n"):
            path.write_text(text)
            with self.subTest(text), self.assertRaises(SystemExit):
                toolchain.lock(path)


if __name__ == "__main__":
    unittest.main()
