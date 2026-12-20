#!/usr/bin/env python3
"""The tool versions and the record of a build.

  toolchain.py check [--strict]            compare the installed packages with toolchain.lock
  toolchain.py record ROOT OUT fast|release  write OUT/build.json and OUT/SHA256SUMS (used by build.sh)
"""
import hashlib
import json
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = "peel-source-v0.2.10"


def lock(path=HERE / "toolchain.lock"):
    pins = {}
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line or line.startswith("#"):
            continue
        fields = line.split("\t")
        if len(fields) != 2 or not all(fields) or fields[0] in pins:
            raise SystemExit(f"{path.name}:{number}: expected one new package and its version")
        pins[fields[0]] = fields[1]
    if not pins:
        raise SystemExit(f"{path.name} is empty")
    return pins


def installed(names):
    result = {}
    for name in names:
        try:
            done = subprocess.run(["dpkg-query", "-W", "-f=${db:Status-Status} ${Version}", name],
                                  capture_output=True, text=True)
        except FileNotFoundError:
            raise SystemExit("dpkg-query is missing. build.sh needs Ubuntu 24.04") from None
        state, _, version = done.stdout.partition(" ")
        result[name] = version if done.returncode == 0 and state == "installed" and version else None
    return result


def check(strict=False):
    pins = lock()
    found = installed(pins)
    missing = [name for name in pins if not found[name]]
    if missing:
        raise SystemExit("Missing packages: " + " ".join(missing) + "\nRun tools/setup-ubuntu.sh first")
    other = [name for name in pins if found[name] != pins[name]]
    for name in other:
        print(f"{name} is {found[name]}, the lock has {pins[name]}", file=sys.stderr)
    if other and strict:
        raise SystemExit("The build tools differ from toolchain.lock")
    if other:
        print("The output can differ from a build with the locked versions", file=sys.stderr)
    else:
        print(f"{len(pins)} tool packages match toolchain.lock")


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def git(root, *args):
    done = subprocess.run(["git", "-C", str(root), *args], capture_output=True, text=True)
    return done.stdout.strip() if done.returncode == 0 else None


def record(root, out, mode):
    if mode not in ("fast", "release"):
        raise SystemExit("The mode is fast or release")
    root, out = Path(root), Path(out)
    pins, found = lock(), installed(lock())
    source = next(line.split() for line in (root / "tools/ci/inputs.lock").read_text(encoding="utf-8").splitlines()
                  if line.startswith(SOURCE + " "))
    commit, status = git(root, "rev-parse", "HEAD"), git(root, "status", "--porcelain")
    files = {p.relative_to(out).as_posix(): sha(p) for p in sorted(out.rglob("*")) if p.is_file()}
    result = {
        "schema": 1,
        "commit": commit,
        # None when this is not a git checkout.
        "changed": None if status is None else bool(status),
        "cores": "PGO and LTO" if mode == "release" else "no PGO, no LTO",
        "source_archive": {"name": source[0], "sha256": source[2]},
        "toolchain": {"matches_lock": found == pins, "packages": found},
        "files": files,
    }
    (out / "build.json").write_bytes((json.dumps(result, indent=2) + "\n").encode())
    files["build.json"] = sha(out / "build.json")
    (out / "SHA256SUMS").write_bytes("".join(f"{files[n]}  {n}\n" for n in sorted(files)).encode())


def main(args):
    if args in (["check"], ["check", "--strict"]):
        check(strict=len(args) == 2)
    elif len(args) == 4 and args[0] == "record":
        record(*args[1:])
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
