#!/usr/bin/env python3
"""Restore the unchanged driver sources from the pinned v0.1.4 source asset."""
from pathlib import Path
import hashlib
import sys
import tarfile

if len(sys.argv) != 2:
    raise SystemExit("Usage: python3 standalone/r25.2/mesa-source.py PATH_TO_V014_SOURCE_TAR_GZ")
with open(sys.argv[1], "rb") as f:
    if hashlib.file_digest(f, "sha256").hexdigest() != "11bff99f1e99cfe3412fc8063af41dc7c441dd7b7fdb54ad40583dee6961ecfe":
        raise SystemExit("Expected the unchanged v0.1.4 source tarball")
    f.seek(0)
    output = Path("driver-source")
    output.mkdir()
    with tarfile.open(fileobj=f, mode="r|gz") as archive:
        for member in archive:
            if member.name.startswith("mesa/"):
                archive.extract(member, path=output, filter="data")
if not (output / "mesa/meson.build").is_file():
    raise SystemExit("Missing Mesa build file")
print("Mesa sources available under driver-source/mesa")
