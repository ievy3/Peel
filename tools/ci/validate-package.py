#!/usr/bin/env python3
"""Check a package the way the in-app updater does before it installs one.

Usage: validate-package.py PACKAGE.zip UPDATE.py...

Each update.py unpacks the ZIP and runs its own validate(). The library's self-test is an AArch64
program, so it runs under qemu-user. It needs the BananaOS fonts in /usr/share/banana. Download, signature and installation are not part of this.
"""
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile

LOADER = next((p for p in ("/lib/ld-linux-aarch64.so.1", "/usr/aarch64-linux-gnu/lib/ld-linux-aarch64.so.1")
               if Path(p).exists()), None)
real_run = subprocess.run
tests = []


def run(command, **options):
    if command[0] != "./library":
        return real_run(command, **options)
    tests.append(command)
    return real_run(["qemu-aarch64", "-E", "LD_LIBRARY_PATH=/usr/lib/aarch64-linux-gnu:/usr/aarch64-linux-gnu/lib",
                     LOADER, *command], **{**options, "timeout": 120})


def main(package, updaters):
    for number, file in enumerate(updaters):
        spec = importlib.util.spec_from_file_location(f"update{number}", file)
        updater = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(updater)
        with tempfile.TemporaryDirectory() as tmp:
            app = Path(tmp).resolve() / "app"
            app.mkdir()
            updater.extract(package, app)
            tag = json.loads((app / "runtime/peel-runtime.json").read_text())["release"]
            updater.validate(app, tag)
            if len(tests) != number + 1:
                sys.exit("The library self-test did not run")
            # Test each file independently so one failure cannot mask the other.
            for name in ("menutrim", "azahar_dynamic_libretro.so"):
                path = app / "runtime" / name
                original = path.read_bytes()
                path.write_bytes(original + b"x")
                try:
                    updater.validate(app, tag)
                except updater.Failure:
                    print(f"{file} accepts {tag} and refuses a damaged {name}")
                else:
                    sys.exit(f"{file} accepts a damaged {name}")
                path.write_bytes(original)


if __name__ == "__main__":
    if len(sys.argv) < 3 or LOADER is None:
        sys.exit(__doc__)
    subprocess.run = run
    main(Path(sys.argv[1]).resolve(), sys.argv[2:])
