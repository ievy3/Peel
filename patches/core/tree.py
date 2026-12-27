#!/usr/bin/env python3
"""List or check a patched core source tree.

tree.py list DIR            one line per file, directory and link, with file modes
tree.py hash DIR            one SHA-256 over all paths, contents and links, without modes
tree.py check VARIANT DIR   compare that hash with tree.lock (VARIANT: common, opengl or vulkan)

Nothing is left out, also no backup files of patch(1). Modes are not part of the locked hash
because they depend on the umask and on the file system of the checkout.
"""
import hashlib
import os
import stat
import sys
from pathlib import Path

LOCK = Path(__file__).resolve().with_name("tree.lock")


def entries(root, modes):
    if not os.path.isdir(root):
        raise SystemExit(f"{root} is not a directory")

    def failed(error):
        raise error

    rows = []
    for folder, dirs, files in os.walk(root, onerror=failed):
        for name in dirs + files:
            path = os.path.join(folder, name)
            info = os.lstat(path)
            if stat.S_ISLNK(info.st_mode):
                kind = "link " + repr(os.readlink(path))
            elif stat.S_ISDIR(info.st_mode):
                kind = "dir"
            elif stat.S_ISREG(info.st_mode):
                kind = hashlib.sha256(Path(path).read_bytes()).hexdigest()
            else:
                raise SystemExit(f"{path} is not a file, directory or link")
            if modes and not stat.S_ISLNK(info.st_mode):
                kind += f" {stat.S_IMODE(info.st_mode):04o}"
            rows.append((os.path.relpath(path, root).replace(os.sep, "/"), kind))
    if not rows:
        raise SystemExit(f"{root} is empty")
    return [f"{path!r} {kind}" for path, kind in sorted(rows)]


def digest(root):
    return hashlib.sha256("\n".join(entries(root, False)).encode()).hexdigest()


def locked(variant):
    pins = dict(line.split() for line in LOCK.read_text(encoding="utf-8").splitlines()
                if line and not line.startswith("#"))
    if set(pins) != {"common", "opengl", "vulkan"} or variant not in pins:
        raise SystemExit("tree.lock needs one hash each for common, opengl and vulkan")
    return pins[variant]


def main(args):
    if len(args) == 2 and args[0] == "list":
        print("\n".join(entries(args[1], True)))
    elif len(args) == 2 and args[0] == "hash":
        print(digest(args[1]))
    elif len(args) == 3 and args[0] == "check":
        want, found = locked(args[1]), digest(args[2])
        if want != found:
            raise SystemExit(f"The {args[1]} core sources differ from tree.lock.\n"
                             f"  locked {want}\n  found  {found}\n"
                             "After an intended source change, update tree.lock (patches/core/README.md).")
        print(f"The {args[1]} core sources match tree.lock")
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
