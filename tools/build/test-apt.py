#!/usr/bin/env python3
"""Test apt_arm64.py and setup-ubuntu.sh on made-up apt settings. Nothing here touches /etc/apt."""
import importlib.util
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("apt_arm64", ROOT / "tools/build/apt_arm64.py")
apt = importlib.util.module_from_spec(spec)
spec.loader.exec_module(apt)

KEY = "Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg\n"
# As Ubuntu 24.04 installs it, comments included.
UBUNTU = f"""# See http://help.ubuntu.com/community/UpgradeNotes

## Ubuntu distribution repository
Types: deb
URIs: http://kr.archive.ubuntu.com/ubuntu/
Suites: noble noble-updates noble-backports
Components: main restricted universe multiverse
{KEY}
## Ubuntu security updates
Types: deb
URIs: http://security.ubuntu.com/ubuntu/
Suites: noble-security
Components: main restricted universe multiverse
{KEY}"""
DOCKER = "deb [signed-by=/etc/apt/keyrings/docker.asc] https://download.docker.com/linux/ubuntu noble stable\n"
MICROSOFT = "deb [arch=amd64,arm64,armhf signed-by=/usr/share/keyrings/ms.gpg] https://packages.microsoft.com/ubuntu/24.04/prod noble main\n"
PPA = """Types: deb
URIs: https://ppa.launchpadcontent.net/git-core/ppa/ubuntu/
Suites: noble
Components: main
"""
OTHERS = {"sources.list.d/docker.list": DOCKER, "sources.list.d/microsoft-prod.list": MICROSOFT,
          "sources.list.d/git.sources": PPA}


def mirror(uri="http://mirror.example.com/ubuntu-ports/", suites="noble noble-updates", more="Architectures: arm64\n"):
    return f"Types: deb\nURIs: {uri}\nSuites: {suites}\nComponents: main universe\n{more}{KEY}"


class AptTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def settings(self, files):
        etc = self.root / "etc"
        shutil.rmtree(etc, ignore_errors=True)
        (etc / "apt/sources.list.d").mkdir(parents=True)
        for name, text in files.items():
            (etc / "apt" / name).write_bytes(text.encode())

    def state(self):
        return {p.relative_to(self.root).as_posix(): (p.read_bytes(), p.stat().st_mtime_ns, p.stat().st_mode)
                for p in self.root.rglob("*") if p.is_file()}

    def run_tool(self, mode="apply", foreign=()):
        with mock.patch("builtins.print"):
            return apt.run(mode, self.root, foreign)

    def refuse(self, text, files, foreign=()):
        self.settings(files)
        before = self.state()
        with self.assertRaises(apt.Conflict) as caught:
            self.run_tool(foreign=foreign)
        self.assertIn(text, str(caught.exception))
        self.assertEqual(self.state(), before)

    def lines(self, name):
        return (self.root / "etc/apt" / name).read_bytes().decode().splitlines(keepends=True)

    def asked(self):
        """The (architecture, server) pairs apt would use, with index files made up for all of them."""
        files = apt.read(self.root / "etc/apt")
        with tempfile.TemporaryDirectory() as temp:
            apt.copy_to(Path(temp), files)
            for entry in apt.entries(files):
                for uri in entry.uris:
                    for suite in entry.suites:
                        for part in entry.parts:
                            for arch in ("amd64", "arm64"):
                                name = uri.split("://")[1].rstrip("/").replace("/", "_")
                                (Path(temp) / f"lists/{name}_dists_{suite}_{part}_binary-{arch}_Packages").touch()
            done = subprocess.run(["apt-get", "indextargets", "--format", "$(ARCHITECTURE) $(REPO_URI)",
                                   "Created-By: Packages", *apt.apt_options(temp)], capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stderr)
        return {(arch, apt.host(uri)) for arch, uri in map(str.split, done.stdout.splitlines())}

    def test_fresh_ubuntu(self):
        self.settings({"sources.list": "# moved\n", "sources.list.d/ubuntu.sources": UBUNTU, **OTHERS})
        others = {k: v for k, v in self.state().items() if not k.endswith("ubuntu.sources")}
        self.assertEqual(set(self.run_tool()), {"sources.list.d/ubuntu.sources", apt.ADDED})
        # One more line in each of Ubuntu's entries. Comments and all other files stay.
        new = self.lines("sources.list.d/ubuntu.sources")
        self.assertEqual(new.count("Architectures-Remove: arm64\n"), 2)
        self.assertEqual([line for line in new if line != "Architectures-Remove: arm64\n"], UBUNTU.splitlines(keepends=True))
        after = self.state()
        self.assertEqual({k: after[k] for k in others}, others)
        self.assertEqual("".join(self.lines(apt.ADDED)), apt.SOURCE)
        # apt reads it as meant.
        asked = self.asked()
        self.assertEqual({server for arch, server in asked if arch == "arm64"} & {"kr.archive.ubuntu.com", "security.ubuntu.com"}, set())
        self.assertLessEqual({("amd64", "kr.archive.ubuntu.com"), ("amd64", "security.ubuntu.com"), ("arm64", "ports.ubuntu.com"),
                              ("arm64", "packages.microsoft.com"), ("amd64", "download.docker.com")}, asked)
        self.assertNotIn(("amd64", "ports.ubuntu.com"), asked)
        # Again: no change at all, whether arm64 is enabled by now or not.
        for foreign in ((), ("arm64",), ("i386", "arm64")):
            self.assertEqual(self.run_tool(foreign=foreign), {})
        self.assertEqual(self.state(), after)

    def test_plan_changes_nothing(self):
        self.settings({"sources.list.d/ubuntu.sources": UBUNTU})
        before = self.state()
        self.assertEqual(len(self.run_tool("plan")), 2)
        self.assertEqual(self.state(), before)

    def test_old_list_file(self):
        text = ("deb http://archive.ubuntu.com/ubuntu noble main universe # mine\n"
                "deb [signed-by=/k.gpg] http://archive.ubuntu.com/ubuntu noble-updates main universe\n"
                "# deb http://archive.ubuntu.com/ubuntu noble-proposed main\n"
                "deb-src http://archive.ubuntu.com/ubuntu noble main\n" + DOCKER)
        self.settings({"sources.list": text})
        self.run_tool()
        old, new = text.splitlines(keepends=True), self.lines("sources.list")
        self.assertEqual(new[0], "deb [arch-=arm64] http://archive.ubuntu.com/ubuntu noble main universe # mine\n")
        self.assertEqual(new[1], "deb [signed-by=/k.gpg arch-=arm64] http://archive.ubuntu.com/ubuntu noble-updates main universe\n")
        self.assertEqual(new[2:], old[2:])
        self.assertNotIn(("arm64", "archive.ubuntu.com"), self.asked())
        self.assertEqual(self.run_tool(foreign=["arm64"]), {})

    def test_own_arm64_mirror(self):
        own = {"sources.list.d/my-arm64.sources": mirror()}
        self.settings({"sources.list.d/ubuntu.sources": UBUNTU, **own, **OTHERS})
        # The mirror is used as it is, and no second source is added.
        self.assertEqual(set(self.run_tool()), {"sources.list.d/ubuntu.sources"})
        self.assertEqual("".join(self.lines("sources.list.d/my-arm64.sources")), own["sources.list.d/my-arm64.sources"])
        # The same when it is split over lines, and when all is set up already.
        split = "".join(f"deb [arch=arm64] http://mirror.example.com/ubuntu-ports {suite} {part}\n"
                        for suite in ("noble", "noble-updates") for part in ("main", "universe"))
        done = UBUNTU.replace("Types: deb\n", "Types: deb\nArchitectures: amd64 i386\n")
        self.settings({"sources.list.d/ubuntu.sources": done, "sources.list.d/my.list": split})
        before = self.state()
        self.assertEqual(self.run_tool(foreign=["i386", "arm64"]), {})
        self.assertEqual(self.state(), before)

    def test_runner(self):
        """GitHub's image names Ubuntu's servers in a file."""
        text = UBUNTU.replace("http://kr.archive.ubuntu.com/ubuntu/", "mirror+file:/etc/apt/apt-mirrors.txt")
        servers = "http://azure.archive.ubuntu.com/ubuntu/\tpriority:1\nhttps://archive.ubuntu.com/ubuntu/\tpriority:2\n"
        self.settings({"sources.list.d/ubuntu.sources": text, "apt-mirrors.txt": servers, **OTHERS})
        self.assertEqual(set(self.run_tool()), {"sources.list.d/ubuntu.sources", apt.ADDED})
        self.assertEqual(self.lines("sources.list.d/ubuntu.sources").count("Architectures-Remove: arm64\n"), 2)
        self.refuse("looks like a mirror of Ubuntu",
                    {"sources.list.d/ubuntu.sources": text, "apt-mirrors.txt": "http://mirror.example.com/ubuntu/\n"})

    def test_conflicts(self):
        ubuntu = {"sources.list.d/ubuntu.sources": UBUNTU}
        name = "sources.list.d/my.sources"
        full = mirror("http://mirror.example.com/ubuntu/", more="")
        self.refuse("looks like a mirror of Ubuntu", {name: full, **ubuntu})
        self.refuse("looks like a mirror of Ubuntu", {"sources.list": "deb http://mirror.example.com/ubuntu noble main universe\n"})
        self.refuse("lack: noble-updates main", {name: mirror(suites="noble"), **ubuntu})
        self.refuse("but not for arm64", {name: mirror("http://ports.ubuntu.com/", more="Architectures: armhf\n"), **ubuntu})
        self.refuse("mixes", {name: mirror("http://archive.ubuntu.com/ubuntu http://mirror.example.com/ubuntu", more="")})
        self.refuse("does not have", {name: mirror("http://archive.ubuntu.com/ubuntu", more="Architectures: amd64 arm64\n")})
        self.refuse("already has", {name: mirror("http://archive.ubuntu.com/ubuntu", more="Architectures-Remove: i386\n")})
        self.refuse("gives no arm64", {apt.ADDED: apt.SOURCE.replace("Types: deb", "Types: deb\nEnabled: no"), **ubuntu})
        # What only apt notices: two keys for one server, and a broken file.
        both = "deb [signed-by=/a.gpg] http://x.example.com/u noble main\ndeb [signed-by=/b.gpg] http://x.example.com/u noble main\n"
        self.refuse("apt does not accept", {"sources.list.d/two.list": both, **ubuntu})
        self.refuse("apt does not accept", {name: "Types: deb\nSuites: noble\n", **ubuntu})
        # With arm64 enabled before, a full mirror already serves it.
        self.settings({name: full, **ubuntu})
        self.assertEqual(set(self.run_tool(foreign=["arm64"])), {"sources.list.d/ubuntu.sources"})

    def test_failed_write(self):
        self.settings({"sources.list.d/ubuntu.sources": UBUNTU})
        before = {k: (v[0], v[2]) for k, v in self.state().items()}
        real, calls = os.replace, []

        def replace(*args):
            calls.append(args)
            if len(calls) == 2:
                raise OSError("disk full")
            real(*args)
        with mock.patch("os.replace", replace), self.assertRaises(OSError):
            self.run_tool()
        self.assertEqual({k: (v[0], v[2]) for k, v in self.state().items()}, before)

    def setup_script(self, refuse):
        """Run setup-ubuntu.sh with stand-ins for every program that changes the PC."""
        tools, log = self.root / "bin", self.root / "log"
        shutil.rmtree(tools, ignore_errors=True)
        tools.mkdir()
        log.write_text("")
        for name in ("dirname", "awk", "bash", "mkdir", "cat", "chmod"):
            (tools / name).symlink_to(shutil.which(name))
        stub = '#!/bin/bash\necho "${0##*/} $*" >>"$LOG"\n'
        bodies = {"sudo": 'exec "$@"\n', "apt-get": "", "dpkg": '[[ $1 != --print-architecture ]] || echo amd64\n',
                  "python3": 'case $* in *apt_arm64.py*) exit "$REFUSE" ;; *venv*) mkdir -p "$4/bin"; '
                             'for n in pip meson; do printf "#!/bin/bash\\n" >"$4/bin/$n"; chmod +x "$4/bin/$n"; done ;; esac\n'}
        for name, body in bodies.items():
            (tools / name).write_text(stub + body)
            (tools / name).chmod(0o755)
        done = subprocess.run([shutil.which("bash"), str(ROOT / "tools/setup-ubuntu.sh"), "extra"], capture_output=True, text=True,
                              env={"PATH": str(tools), "LOG": str(log), "REFUSE": str(refuse), "HOME": str(self.root)})
        steps = [line for line in log.read_text().splitlines() if not line.startswith("sudo ")]
        return done, [" ".join(w for w in step.split()[:3] if "/" not in w or w.endswith(".py")) for step in steps]

    @unittest.skipUnless("VERSION_ID=\"24.04\"" in Path("/etc/os-release").read_text(), "needs Ubuntu 24.04")
    def test_setup_order(self):
        done, steps = self.setup_script(refuse=1)
        self.assertNotEqual(done.returncode, 0)
        self.assertEqual(len(steps), 2, steps)
        self.assertTrue(steps[1].endswith("apt_arm64.py apply"), steps)
        done, steps = self.setup_script(refuse=0)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual(steps[2:5], ["dpkg --add-architecture arm64", "apt-get update -q", "apt-get install -y"])


if __name__ == "__main__":
    unittest.main()
