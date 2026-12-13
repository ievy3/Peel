#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build from the r22 source bundle, or stage a new copy of r21 + the v8.6 frontend."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent


def check(root, manifest):
    for line in manifest.read_text().splitlines():
        expected, name = line.split("  ", 1)
        if hashlib.sha256((root / name).read_bytes()).hexdigest() != expected:
            raise SystemExit(f"Wrong source in {manifest.name}: {name}")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--stage", nargs=4, type=Path, metavar=("R21_CORE", "V86_FRONT", "ZEST", "NEW_DIR"))
    p.add_argument("--check-only", action="store_true")
    p.add_argument("-j", type=int, default=9)
    args = p.parse_args()
    work = HERE.parent
    if args.stage:
        core, front, zest, work = (path.resolve() for path in args.stage)
        if any(work == src or src in work.parents for src in (core, front, zest, HERE)):
            p.error("Choose a separate new output directory")
        check(core, HERE / "core-before.sha256")
        check(front, HERE / "front-before.sha256")
        work.mkdir(parents=True, exist_ok=False)
        for src, target in [(core, "core"), (front, "front"), (zest, "zest"), (HERE, "r22")]:
            shutil.copytree(src, work / target, symlinks=True,
                            ignore=shutil.ignore_patterns(".git", "__pycache__"))
        for name, patch in [("core", "05-gles-mods.patch"), ("front", "06-menu.patch")]:
            subprocess.run(["patch", "-p1", "--batch", "--forward", "--fuzz=0",
                            "-i", HERE / patch], cwd=work / name, check=True)
    r24u = work / "r24u"
    if r24u.is_dir():
        check(work / "core", r24u / "core-after.sha256")
        check(work / "front", HERE / "front-after.sha256")
    else:
        for name in ["core", "front"]:
            check(work / name, HERE / f"{name}-after.sha256")
    if (work / "checks/r22-src.sha256").exists():
        check(work / "core", work / "checks/r22-src.sha256")
    if args.check_only:
        print("Verified core and base frontend sources")
        return
    settings = json.loads((HERE / "rt11-build-command.json").read_text())
    opts = dict(settings["cache"], CMAKE_TOOLCHAIN_FILE=str(work / "r22/aarch64.cmake"))
    if opts["LIBRETRO_GLES"] != "ON" or opts["ENABLE_VULKAN"] != "OFF" or args.j < 1:
        p.error("Use the supplied GLES build settings and a positive job count")
    subprocess.run(["cmake", "-S", "core", "-B", "build", "-G", settings["generator"],
                    *[f"-D{k}={v}" for k, v in opts.items()]], cwd=work, check=True)
    subprocess.run(["cmake", "--build", "build", "--target", settings["target"],
                    "--parallel", str(args.j)], cwd=work, check=True)


if __name__ == "__main__":
    main()
