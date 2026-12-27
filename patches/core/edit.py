#!/usr/bin/env python3
"""Open the core patches as a git history and write them back.

edit.py open SOURCE DIR   copy SOURCE/core to the new directory DIR and make one commit per patch
edit.py save DIR          write every commit after "base" back to this folder, with the series file

SOURCE is the extracted v0.2.10 source archive. The subject of a commit is the name of its patch
and the rest of the message is the text above the diff. Change, add or reorder commits with git
(git commit --fixup, git rebase -i --autosquash base) and save. See README.md in this folder.
"""
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
APP = HERE.parents[1]
if APP.name != "standalone":
    APP = APP / "test-device"
NAME = re.compile(r"[0-9]{2}-[a-z0-9-]+\.patch")
# Settings of this PC, such as another diff format, must not change the patches.
ENV = dict(os.environ, GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL=os.devnull, GIT_ATTR_NOSYSTEM="1", LC_ALL="C")


def git(tree, *args, data=None):
    names = ["-c", "user.name=peel", "-c", "user.email=peel@localhost", "-c", "core.autocrlf=false", "-c", "gc.auto=0"]
    return subprocess.run(["git", "-C", tree, *names, *args], input=data, stdout=subprocess.PIPE, env=ENV, check=True).stdout


def open_tree(source, tree):
    if tree.exists():
        raise SystemExit(f"{tree} already exists")
    shutil.copytree(source / "core", tree, symlinks=True)
    shutil.copy(APP / "r29/shared-font.h", tree / "src/core/hle/service/apt")
    for name in ("peel_state_core.inc", "peel_state_stream.h"):
        shutil.copy(APP / "state" / name, tree / "src/citra_libretro")
    shutil.copy(APP / "lcd/peel_lcd.h", tree / "src/video_core")
    git(tree, "init", "-q")
    git(tree, "add", "-Af")
    git(tree, "commit", "-qm", "base")
    git(tree, "tag", "base")
    for name in (HERE / "series").read_text(encoding="utf-8").split():
        patch = (HERE / name).read_bytes()
        subprocess.run(["patch", "--batch", "--forward", "--fuzz=0", "-p1", "--no-backup-if-mismatch", "-s"],
                       cwd=tree, input=patch, env=ENV, check=True)
        git(tree, "add", "-Af")
        text = patch[:patch.index(b"diff --git ")].strip()
        git(tree, "commit", "-q", "--cleanup=verbatim", "-F", "-", data=name.encode() + b"\n\n" + text + b"\n")


def save(tree):
    if git(tree, "status", "--porcelain"):
        raise SystemExit("Commit or remove the open changes first")
    patches = {}
    for commit in git(tree, "rev-list", "--reverse", "base..HEAD").decode().split():
        name, text = git(tree, "log", "-1", "--format=%s%n%b", commit).decode().split("\n", 1)
        if not NAME.fullmatch(name) or name in patches or (patches and name <= list(patches)[-1]):
            raise SystemExit(f"Commit {commit[:12]} needs a patch name such as 05-rendering.patch, in order: {name}")
        diff = git(tree, "diff", "--no-ext-diff", "--no-textconv", "--no-renames", "--no-color", "--binary",
                   commit + "^", commit)
        if b"GIT binary patch" in diff or not diff:
            raise SystemExit(f"{name} is empty or has a binary file")
        patches[name] = text.strip().encode() + b"\n\n" + re.sub(rb"(?m)^index [0-9a-f]+\.\.[0-9a-f]+.*\n", b"", diff)
    if not patches:
        raise SystemExit("There is no commit after base")
    for path in HERE.glob("*.patch"):
        path.unlink()
    for name, data in patches.items():
        (HERE / name).write_bytes(data)
    (HERE / "series").write_bytes("".join(name + "\n" for name in patches).encode())


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "open":
        open_tree(Path(sys.argv[2]).resolve(strict=True), Path(sys.argv[3]).resolve())
    elif len(sys.argv) == 3 and sys.argv[1] == "save":
        save(Path(sys.argv[2]).resolve(strict=True))
    else:
        raise SystemExit(__doc__)
