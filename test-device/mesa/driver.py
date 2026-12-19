#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Record, verify or compare builds of the Mesa driver. Standard library only.

  driver.py record DIR HOST_TOOLS   write DIR/build.json after a build (used by build.sh)
  driver.py verify DIR              check DIR against its build.json and sources.lock
  driver.py compare OLD NEW         compare two runtime/mesa directories

compare fails when the architecture, SONAME, needed libraries, run path or exported symbols
differ. Other byte differences are listed by section and do not fail. They are not proof that
two drivers behave the same.
"""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
GALLIUM = "libgallium-26.3.1.so"
SONAMES = {
    GALLIUM: GALLIUM,
    **dict.fromkeys(("libEGL.so", "libEGL.so.1", "libEGL.so.1.0.0"), "libEGL.so.1"),
    **dict.fromkeys(("libGLESv2.so", "libGLESv2.so.2", "libGLESv2.so.2.0.0"), "libGLESv2.so.2"),
    **dict.fromkeys(("libgbm.so", "libgbm.so.1", "libgbm.so.1.0.0"), "libgbm.so.1"),
    "gbm/dri_gbm.so": "dri_gbm.so",
}
PACKAGES = ("gcc-13-aarch64-linux-gnu", "binutils-aarch64-linux-gnu", "libstdc++-13-dev-arm64-cross",
            "libc6-dev:arm64", "libdrm-dev:arm64", "zlib1g-dev:arm64", "libudev-dev:arm64", "llvm-18", "libclang-cpp18",
            "libclc-18", "libllvmspirvlib18.1", "spirv-tools", "bison", "flex", "ninja-build",
            "python3-mako", "python3-yaml")


def sha(data):
    return hashlib.sha256(data).hexdigest()


def lock():
    """The pins in sources.lock."""
    pins = {"patches": []}
    for line in (HERE / "sources.lock").read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        key, *rest = line.split()
        if key == "patch":
            pins["patches"].append({"path": rest[1], "sha256": rest[0]})
        else:
            pins[key], = rest
    return pins


class Elf:
    """The parts of a 64-bit little-endian ELF file that matter here."""

    def __init__(self, data):
        if data[:7] != b"\x7fELF\2\1\1":
            raise ValueError("not a 64-bit little-endian ELF file")
        self.data = data
        self.type, self.machine = struct.unpack_from("<HH", data, 16)
        offset, = struct.unpack_from("<Q", data, 40)
        size, count, names = struct.unpack_from("<HHH", data, 58)
        headers = [struct.unpack_from("<IIQQQQIIQQ", data, offset + i * size) for i in range(count)]
        table = headers[names][4]
        self.sections = {}
        for name, kind, _, _, start, length, *_ in headers:
            self.sections[self.text(table + name)] = b"" if kind == 8 else data[start:start + length]
        strings = self.sections.get(".dynstr", b"")
        text = lambda at: strings[at:strings.index(b"\0", at)].decode()
        self.needed, self.soname, self.runpath = [], None, None
        for tag, value in struct.iter_unpack("<qQ", self.sections.get(".dynamic", b"")):
            if tag == 0:
                break
            if tag == 1:
                self.needed.append(text(value))
            elif tag == 14:
                self.soname = text(value)
            elif tag in (15, 29):
                self.runpath = text(value)
        self.exports = set()
        for name, info, _, index, _, _ in struct.iter_unpack("<IBBHQQ", self.sections.get(".dynsym", b"")):
            if index and name:
                self.exports.add((text(name), "weak" if info >> 4 == 2 else "global", info & 15))
        note = self.sections.get(".note.gnu.build-id", b"")
        self.build_id = note[16:].hex() if note[:16] == b"\4\0\0\0\x14\0\0\0\3\0\0\0GNU\0" else None

    def text(self, at):
        return self.data[at:self.data.index(b"\0", at)].decode()


def read(folder):
    """Every file of a runtime/mesa folder. Reject missing and extra files."""
    folder = Path(folder)
    found = {p.relative_to(folder).as_posix(): p for p in folder.rglob("*") if not p.is_dir()}
    found.pop("build.json", None)
    if set(found) != set(SONAMES):
        raise ValueError("unexpected driver files: " + ", ".join(sorted(set(found) ^ set(SONAMES))))
    return {name: path.read_bytes() for name, path in found.items()}


def check(files):
    """Checks that hold for any build. Return libgallium's build ID."""
    for name, data in files.items():
        elf = Elf(data)
        if (elf.type, elf.machine) != (3, 183):
            raise ValueError(name + " is not an AArch64 shared library")
        if elf.soname != SONAMES[name]:
            raise ValueError(f"{name} has SONAME {elf.soname}")
        if elf.runpath and elf.runpath.strip("X"):
            raise ValueError(f"{name} has the run path {elf.runpath}")
        if elf.build_id is None:
            raise ValueError(name + " has no build ID")
    for name, soname in SONAMES.items():
        if files[name] != files[next(n for n, s in SONAMES.items() if s == soname)]:
            raise ValueError(f"copies of {soname} differ")
    return Elf(files[GALLIUM]).build_id


def record(folder, tools):
    files = read(folder)
    pins = lock()
    line = lambda *cmd: subprocess.run(cmd, check=True, capture_output=True, text=True).stdout.splitlines()[0]
    packages = {}
    for name in PACKAGES:
        done = subprocess.run(["dpkg-query", "-W", "-f=${Version}", name], capture_output=True, text=True)
        packages[name] = done.stdout if done.returncode == 0 and done.stdout else None
    result = {
        "schema": 1,
        "source": {k: pins[k] for k in ("url", "tag", "commit", "tree", "patched", "patches")},
        "build_id": check(files),
        "tools": {"gcc": line("aarch64-linux-gnu-gcc", "--version"), "meson": line("meson", "--version"),
                  "ninja": line("ninja", "--version"), "packages": packages,
                  "host": {p.name: sha(p.read_bytes()) for p in sorted(Path(tools).iterdir())}},
        "files": {name: sha(data) for name, data in sorted(files.items())},
    }
    (Path(folder) / "build.json").write_bytes((json.dumps(result, indent=2) + "\n").encode())
    print(f"libgallium build ID {result['build_id']}")
    for name, digest in result["files"].items():
        print(digest, "", name)


def verify(folder):
    """Return build.json if the folder is a complete build of the pinned sources."""
    info = json.loads((Path(folder) / "build.json").read_text(encoding="utf-8"))
    files = read(folder)
    pins = lock()
    if info["schema"] != 1 or info["source"] != {k: pins[k] for k in info["source"]} or "patched" not in info["source"]:
        raise ValueError("the driver was built from other sources")
    if info["files"] != {name: sha(data) for name, data in files.items()}:
        raise ValueError("the driver files differ from build.json")
    if info["build_id"] != check(files):
        raise ValueError("wrong build ID in build.json")
    return info


def compare(old, new):
    old, new = read(old), read(new)
    broken = False
    # One name per library. check() makes sure that the copies are equal.
    check(old)
    check(new)
    for name in {soname: name for name, soname in SONAMES.items()}.values():
        a, b = Elf(old[name]), Elf(new[name])
        print(f"\n{name}\n  old {sha(old[name])}  {len(old[name])} bytes  build ID {a.build_id}"
              f"\n  new {sha(new[name])}  {len(new[name])} bytes  build ID {b.build_id}")
        if old[name] == new[name]:
            print("  identical")
            continue
        for what in ("type", "machine", "soname", "needed", "exports"):
            x, y = getattr(a, what), getattr(b, what)
            if x != y:
                broken = True
                print(f"  DIFFERENT {what}: " + (f"missing {sorted(x - y)}, added {sorted(y - x)}"
                                                if what == "exports" else f"{x} -> {y}"))
        if (a.runpath or "").strip("X") != (b.runpath or "").strip("X"):
            broken = True
            print(f"  DIFFERENT run path: {a.runpath} -> {b.runpath}")
        for section in dict.fromkeys([*a.sections, *b.sections]):
            x, y = a.sections.get(section), b.sections.get(section)
            if x != y:
                count = "only in one" if None in (x, y) else sum(p != q for p, q in zip(x, y)) + abs(len(x) - len(y))
                print(f"  section {section}: {len(x or b'')} -> {len(y or b'')} bytes, {count} differ")
    return broken


if __name__ == "__main__":
    command, *args = sys.argv[1:] or [""]
    if command == "record" and len(args) == 2:
        record(*args)
    elif command == "verify" and len(args) == 1:
        print("verified, build ID", verify(args[0])["build_id"])
    elif command == "compare" and len(args) == 2:
        sys.exit(compare(*args))
    else:
        sys.exit(__doc__)
