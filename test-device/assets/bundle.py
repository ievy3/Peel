#!/usr/bin/env python3
"""Check the app files that no build step makes.

  bundle.py                         check every file and print the SHA-256 of the bundle

assets.lock lists the files. package.py pins the SHA-256 of the whole list.
"""
import hashlib
from pathlib import Path, PurePosixPath
import re
import sys

HERE = Path(__file__).resolve().parent


def sha(data):
    return hashlib.sha256(data).hexdigest()


def path(text):
    """A plain relative path: no root, no "." or "..", no backslash."""
    # Split the text itself. PurePosixPath drops "." and would hide it.
    if not re.fullmatch(r"[A-Za-z0-9._-]+(/[A-Za-z0-9._-]+)*", text) or {".", ".."} & set(text.split("/")):
        raise ValueError(f"assets.lock has the path {text!r}")
    return text


def lock(here=HERE):
    """Return the entries of assets.lock and the SHA-256 of the list."""
    text = (here / "assets.lock").read_bytes().decode("utf-8")
    lines = [line for line in text.split("\n") if line and not line.startswith("#")]
    entries = []
    for line in lines:
        fields = line.split("\t")
        if len(fields) != 6 or not all(fields):
            raise ValueError("assets.lock needs six fields in each line: " + line[:80])
        digest, size, name, source, _, _ = fields
        if not re.fullmatch(r"[0-9a-f]{64}", digest) or not re.fullmatch(r"[1-9][0-9]*", size):
            raise ValueError("assets.lock has a wrong hash or size for " + name)
        entries.append((path(name), path(source), int(size), digest))
    names = [entry[0] for entry in entries]
    if not names or names != sorted(set(names)):
        raise ValueError("assets.lock must list each app path once, in order")
    return entries, sha(("\n".join(lines) + "\n").encode("utf-8"))


def source_file(here, source):
    # The lock records the standalone layout, including the vendor/ prefix.
    root = here.parent
    if root.name == "test-device" and source.startswith("vendor/"):
        root = root.parent
    return root / source


def load(pin=None, here=HERE):
    """Return {path in the app: content}. Refuse missing, changed and unexpected files."""
    entries, digest = lock(here)
    if pin is not None and digest != pin:
        raise ValueError(f"assets.lock has the bundle SHA-256 {digest}, expected {pin}")
    root = here.parent
    files = {}
    for name, source, size, expected in entries:
        file = source_file(here, source)
        if any(p.is_symlink() for p in (file, *list(file.parents)[:len(PurePosixPath(source).parts) - 1])):
            raise ValueError(source + " is a link")
        if not file.is_file():
            raise ValueError(source + " is missing")
        data = file.read_bytes()
        if len(data) != size or sha(data) != expected:
            raise ValueError(source + " differs from assets.lock")
        files[name] = data
    known = {source for _, source, _, _ in entries}
    for file in sorted((here / "files").rglob("*")):
        source = file.relative_to(root).as_posix()
        if source not in known and (file.is_symlink() or not file.is_dir()):
            raise ValueError(source + " is not in assets.lock")
    return files


if __name__ == "__main__":
    if len(sys.argv) != 1:
        sys.exit(__doc__)
    try:
        count = len(load())
    except (OSError, ValueError) as exc:
        sys.exit(f"Wrong assets: {exc}")
    print(lock()[1], f"{count} files")
