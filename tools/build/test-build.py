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
PROGRAMS = ("azahar_libretro.so", "azahar_vulkan_libretro.so", "peel", "library", "peel-cia", "menutrim")

# Takes the place of test-device/build.sh. It also records what build.sh hands over.
INNER = r'''set -e
[ ! -e "$(dirname "$0")/fail" ] || { mkdir -p "$1/build"; echo broken >&2; exit 7; }
mkdir -p "$1/build/bin/Release" "$1/build/runtime/mesa/gbm"
cat "$1/core.txt" "$1/cheats/new.txt" >"$2"
echo "${PEEL_PGO:-none} ${CFLAGS:-none} ${PEEL_CHECK_ONLY:-none} $TZ" >"$1/build/bin/Release/azahar_libretro.so"
[ ! -e "$(dirname "$0")/log" ] || { env; echo "git: $(git config --global user.name)"; type python3; } >"$(cat "$(dirname "$0")/log")"
for f in azahar_vulkan_libretro.so peel library peel-cia menutrim runtime/mesa/gbm/dri_gbm.so; do echo "$f" >"$1/build/$f"; done
[ ! -e "$1/cheats/old.txt" ]
test -f "$1/platforms/rgds/platform.h"
grep -qx 'checkout frontend' "$1/standalone/front/peel.c"
grep -qx 'checkout library' "$1/standalone/library.cpp"
grep -qx 'checkout header' "$1/standalone/settings.h"
grep -qx 'checkout card' "$1/standalone/play-card/card.cpp"
grep -qx 'checkout menu' "$1/standalone/play-card/card.h"
grep -qx 'checkout session' "$1/standalone/play-card/session.h"
grep -qx 'checkout core' "$1/standalone/play-card/peel_dynamic.h"
grep -qx 'checkout options' "$1/standalone/runtime/core-options.cfg"
for f in run-peel play.sh; do grep -qx 'state=/data/peel' "$1/standalone/$f"; done
grep -q '^ROOT = ' "$1/standalone/manage.py"
test -f "$1/platforms/rgds/Peel 3DS.sh"
for f in mesa/sources.lock vulkan/vulkan.sh vulkan/auto-scale.patch vulkan/malisx2/build.sh vulkan/malisx2/patches/01.patch patches/core/series play-card/stick-input.patch vendor/cheats.db; do
    grep -qx "checkout $f" "$1/standalone/$f"
done
test ! -e "$1/platforms/duolite"
'''


class BuildTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.place = Path(temp.name)
        self.repo = self.place / "repo"
        for name in ("build.sh", "tools/build/toolchain.py", "tools/build/toolchain.lock", "tools/ci/lib.sh",
                     "tools/ci/fetch-inputs.sh", "platforms/rgds/target.sh", "platforms/rgds/platform.h",
                     "platforms/duolite/target.sh", "platforms/common/runtime.py", "platforms/rgds/Peel 3DS.sh",
                     "src/runtime/run-peel", "src/runtime/play.sh", "src/runtime/manage.py", "test-device/sources.sh"):
            (self.repo / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(ROOT / name, self.repo / name)
        for name, kind in (("frontend/peel.c", "frontend"), ("library/library.cpp", "library"),
                           ("library/settings.h", "header"), ("menu/card.cpp", "card"), ("menu/card.h", "menu"),
                           ("runtime/session.h", "session"), ("runtime/core-options.cfg", "options")):
            path = self.repo / "src" / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(f"checkout {kind}\n")
        inputs = {
            "drivers/mesa/sources.lock": "mesa/sources.lock",
            "drivers/vulkan/vulkan.sh": "vulkan/vulkan.sh",
            "patches/vulkan/auto-scale.patch": "vulkan/auto-scale.patch",
            "drivers/vulkan/malisx2/build.sh": "vulkan/malisx2/build.sh",
            "patches/malisx2/01.patch": "vulkan/malisx2/patches/01.patch",
            "patches/core/series": "patches/core/series",
            "patches/ui/stick-input.patch": "play-card/stick-input.patch",
            "vendor/cheats.db": "vendor/cheats.db",
        }
        for source, staged in inputs.items():
            path = self.repo / source
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(f"checkout {staged}\n")
        (self.repo / "test-device/play-card").mkdir()
        (self.repo / "test-device/play-card/peel_dynamic.h").write_text("checkout core\n")
        (self.repo / "test-device/state").mkdir(parents=True)
        shutil.copy(ROOT / "test-device/state/release-path.sh", self.repo / "test-device/state")
        (self.repo / "cheats").mkdir()
        (self.repo / "test-device/build.sh").write_text(INNER)
        (self.repo / "cheats/new.txt").write_text("cheats\n")
        self.archive = self.place / "source.tar.gz"
        with tarfile.open(self.archive, "w:gz") as tar:
            for name in ("core.txt", "cheats/old.txt", "standalone/build.sh", "standalone/front/peel.c",
                         "standalone/library.cpp", "standalone/settings.h", "standalone/play-card/card.cpp",
                         "standalone/play-card/card.h", "standalone/play-card/session.h", "standalone/play-card/peel_dynamic.h",
                         "standalone/runtime/core-options.cfg", "standalone/play.sh", "standalone/run-peel", "standalone/manage.py",
                         *("standalone/" + f for f in inputs.values())):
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

    def git(self, *args, cwd=None):
        done = subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", *args],
                              cwd=cwd or self.repo, capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stderr)
        return done.stdout.strip()

    def commit(self):
        self.git("init", "-q")
        self.git("add", "-A")
        self.git("commit", "-qm", "test")
        return self.git("rev-parse", "HEAD")

    def test_place_of_output(self):
        """A clean checkout gives the same record for an output and a TMPDIR inside and outside of it."""
        commit = self.commit()
        results = []
        for out, temp in ((self.out, self.temp), (self.repo / "out", self.temp), (self.repo / "new/out", self.repo)):
            done = self.build("--source", self.archive, out, TMPDIR=str(temp))
            self.assertEqual(done.returncode, 0, done.stderr)
            results.append([(out / name).read_bytes() for name in ("build.json", "SHA256SUMS")])
            if out != self.out:
                self.assertEqual(self.git("status", "--porcelain"), f"?? {out.relative_to(self.repo).parts[0]}/")
                shutil.rmtree(self.repo / out.relative_to(self.repo).parts[0])
        self.assertEqual(results[1:], results[:1] * 2)
        record = json.loads(results[0][0])
        self.assertEqual((record["commit"], record["changed"]), (commit, False))
        # A real change is still noted: a new file, then an edited one.
        (self.repo / "cheats/more.txt").touch()
        for number in range(2):
            out = self.place / f"changed{number}"
            self.assertEqual(self.build("--source", self.archive, out).returncode, 0)
            self.assertTrue(json.loads((out / "build.json").read_text())["changed"])
            (self.repo / "cheats/more.txt").unlink(missing_ok=True)
            (self.repo / "cheats/new.txt").write_text("edited\n")

    def test_git_settings(self):
        """Settings of the user's git do not change the record, here those that hide or convert files."""
        commit = self.commit()
        (self.repo / "cheats/more.bak").touch()
        homes = {name: self.place / f"home-{name}" for name in ("plain", "ignore", "default-ignore", "no-untracked", "crlf", "broken")}
        for home in homes.values():
            (home / ".config/git").mkdir(parents=True)
        (homes["ignore"] / "ignored").write_text("*.bak\n")
        (homes["ignore"] / ".gitconfig").write_text(f"[core]\nexcludesFile = {homes['ignore']}/ignored\n")
        (homes["default-ignore"] / ".config/git/ignore").write_text("*.bak\n")
        (homes["no-untracked"] / ".gitconfig").write_text("[status]\nshowUntrackedFiles = no\n")
        (homes["crlf"] / ".gitconfig").write_text("[core]\nautocrlf = true\n")
        (homes["broken"] / ".gitconfig").write_text("[core\n")
        for changed in (True, False):
            results = set()
            for name, home in homes.items():
                out = self.place / f"{name}-{changed}"
                # With the home directory moved, Meson is still found by its own setting or in the old one.
                meson = home / ".local/share/peel-3ds/meson"
                if not meson.exists():
                    meson.parent.mkdir(parents=True)
                    meson.symlink_to(self.tools)
                done = self.build("--source", self.archive, out, HOME=str(home), PEEL_MESON="", XDG_CONFIG_HOME=str(home / ".config"))
                self.assertEqual(done.returncode, 0, done.stderr)
                record = json.loads((out / "build.json").read_text())
                self.assertEqual((name, record["commit"], record["changed"]), (name, commit, changed))
                results.add((out / "SHA256SUMS").read_bytes())
            self.assertEqual(len(results), 1)
            (self.repo / "cheats/more.bak").unlink(missing_ok=True)

    def test_environment(self):
        log = self.place / "log"
        home = self.place / "home"
        home.mkdir()
        (home / ".gitconfig").write_text("[user]\nname = caller\n")
        (self.repo / "test-device/log").write_text(str(log))
        dropped = {"CC": "false", "CXX": "false", "CMAKE_CXX_COMPILER_LAUNCHER": "false", "CMAKE_PREFIX_PATH": "/x",
                   "PKG_CONFIG_PATH": "/x", "SOURCE_DATE_EPOCH": "5", "CCACHE_DIR": "/x", "MAKEFLAGS": "-k", "LD_PRELOAD": "",
                   "PYTHONPATH": "/x", "GIT_DIR": "/x", "MESA_WORK": "/x", "PEEL_CONFIGURE_ONLY": "1", "SHELLOPTS": "braceexpand",
                   "BASH_FUNC_python3%%": "() { false; }",
                   # Names that build.sh uses itself.
                   "out": "/x", "root": "/x", "work": "/x", "fast": "1", "state": "x", "name": "x"}
        kept = {"HOME": str(home), "JOBS": "3", "PEEL_MESA_GIT": "/mesa", "https_proxy": "http://proxy.invalid:1"}
        done = self.build("--source", self.archive, self.out, PATH=f"{self.place}/mine:{os.environ['PATH']}", **dropped, **kept)
        self.assertEqual(done.returncode, 0, done.stderr)
        lines = log.read_text().splitlines()
        seen = dict(line.split("=", 1) for line in lines if "=" in line)
        self.assertEqual(set(seen) - {"PWD", "OLDPWD", "SHLVL", "_"},
                         {"HOME", "JOBS", "LC_ALL", "PATH", "PEEL_MESA_GIT", "PEEL_MESON", "PEEL_PGO", "TMPDIR", "TZ", "https_proxy"})
        self.assertEqual(seen["PATH"], f"{self.tools}/bin:/usr/bin:/bin:/usr/sbin:/sbin")
        self.assertEqual((seen["JOBS"], seen["PEEL_MESA_GIT"], seen["PEEL_PGO"]), ("3", "/mesa", "1"))
        # The home directory is an empty one.
        self.assertNotEqual(seen["HOME"], str(home))
        self.assertIn("git: ", lines)
        self.assertIn("python3 is /usr/bin/python3", lines)
        (self.repo / "test-device/log").unlink()
        # The caller's settings change no byte.
        other = self.place / "plain"
        self.assertEqual(self.build("--source", self.archive, other).returncode, 0)
        self.assertEqual((other / "SHA256SUMS").read_bytes(), (self.out / "SHA256SUMS").read_bytes())

    def test_failed_mktemp(self):
        count = self.place / "count"
        fake = self.tools / "bin/mktemp"
        for failing in (1, 2):
            fake.write_text(f'#!/bin/sh\necho x >>{count}\n[ $(wc -l <{count}) -ne {failing} ] || {{ echo "no space" >&2; exit 1; }}\n'
                            'exec /usr/bin/mktemp "$@"\n')
            fake.chmod(0o755)
            count.write_text("")
            with self.subTest(failing):
                self.refuse("no space", "--source", self.archive, self.out)
                self.assertEqual(len(count.read_text().splitlines()), failing)

    @unittest.skipUnless((ROOT / ".git").exists(), "needs a git checkout")
    def test_windows_checkout(self):
        """Git for Windows sets core.autocrlf. Its checkout must have the same bytes as any other."""
        places = {}
        for crlf in ("true", "false"):
            places[crlf] = self.place / f"checkout-{crlf}"
            self.git("-c", "safe.directory=*", "-c", f"core.autocrlf={crlf}", "checkout-index", "-a",
                     f"--prefix={places[crlf]}/", cwd=ROOT)
        names = [p.relative_to(places["true"]) for p in places["true"].rglob("*") if p.is_file()]
        self.assertGreater(len(names), 100)
        differ = [str(n) for n in names if (places["true"] / n).read_bytes() != (places["false"] / n).read_bytes()]
        self.assertEqual(differ, [])
        scripts = [places["true"] / n for n in names if n.suffix == ".sh"]
        for script in scripts:
            self.assertNotIn(b"\r", script.read_bytes(), script)
            # Some scripts here are for the shell of the device.
            shell = "sh" if script.read_bytes().startswith(b"#!/bin/sh") else "bash"
            self.assertEqual(subprocess.run([shell, "-n", script]).returncode, 0, script)

    def test_fast(self):
        self.assertEqual(self.build("--fast", "--source", self.archive, self.out, PEEL_PGO="1").returncode, 0)
        self.assertTrue((self.out / "azahar_libretro.so").read_text().startswith("none "))
        self.assertEqual(json.loads((self.out / "build.json").read_text())["cores"], "no PGO, no LTO")

    def test_explicit_rgds_target(self):
        result = self.build("--target", "rgds", "--fast", "--source", self.archive, self.out)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue((self.out / "Peel-3DS-local.zip").is_file())

    def test_reject_stale_paths(self):
        script = self.repo / "src/runtime/play.sh"
        script.write_text(script.read_text().replace("state=/data/peel", "state=/data/wrong"))
        self.refuse("out of sync", "--fast", "--source", self.archive, self.out)

    def test_target_guards(self):
        for args in (("--target", "unknown"), ("--target", "rgds", "--target", "duolite"),
                     ("--target", "rgds", "--reuse-cores", self.place)):
            with self.subTest(args=args):
                self.refuse("Usage", *args, self.out)
        for name in ("MESA_DRIVER", "GPU_DRIVER"):
            self.refuse("system Mesa", "--target", "duolite", self.out, **{name: str(self.place)})

    def test_duolite_dispatch(self):
        target = self.repo / "platforms/duolite/target.sh"
        target.write_text('set -eu\nprintf "%s\\n" "$out" "$source" "$reuse"\n')
        done = self.build("--target", "duolite", "--source", self.archive,
                          "--reuse-cores", self.place, self.out, GPU_DRIVER="", MESA_DRIVER="")
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual(done.stdout.splitlines(), list(map(str, (self.out, self.archive, self.place))))
        self.clean()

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
