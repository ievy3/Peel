#!/usr/bin/env python3
"""Package an ARM64 build using the v0.1.0 layout and pinned r24u Mesa set."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

BASE = "67aed5d08e4b8726b73de32de7618e2a9dad2c15bf5ceb9636e08f3253967b5e"
APP = "store/apps/peel3ds/"
RUNTIME = APP + "runtime/"
HERE = Path(__file__).resolve().parent


def sha(data):
    return hashlib.sha256(data).hexdigest()


def package(base, src, dest, rebuilt=False):
    if sha(base.read_bytes()) != BASE:
        raise SystemExit("Expected the original Peel 3DS v0.1.0 BananaOS ZIP")
    with zipfile.ZipFile(base) as z:
        files = {entry.filename: z.read(entry) for entry in z.infolist() if not entry.is_dir()}
    manifest = json.loads((src / "peel-runtime.json").read_text(encoding="utf-8"))
    if manifest["builtin_keyblob"] is not False or manifest["version"] != "r24u" or manifest["release"] not in ("v0.1.4-dev", "v0.1.4"):
        raise SystemExit("Expected a v0.1.4 r24u manifest")
    hashes = dict(line.split("  ", 1)[::-1] for line in (src / "r24u/SHA256SUMS").read_text().splitlines())
    for name, expected in hashes.items():
        if name.startswith("source/"):
            data = (src / "r24u" / Path(name).name).read_bytes()
        elif name.startswith("runtime/mesa/"):
            data = (src / "build" / name).read_bytes()
            files[APP + name] = data
        else:
            continue
        if sha(data) != expected:
            raise SystemExit("Wrong r24u input: " + name)
    driver = files[RUNTIME + "mesa/libgallium-26.3.1.so"]
    if sha(driver) != "9193b36368b4e3c19d5dc65b2d62045fc2874a5465b4746b757cedc5fcb39536":
        raise SystemExit("Wrong Mesa driver")
    if manifest["mesa"]["libgallium_sha256"] != sha(driver) or manifest["mesa"]["build_id"] != "7079c2e718ed15602c902e85e9c3b2f1588737f9":
        raise SystemExit("Wrong Mesa metadata")
    inputs = {
        "library": src / "build/library",
        "update.py": src / "standalone/update.py",
        "run-peel": src / "standalone/run-peel",
        "runtime/core-options.cfg": src / "standalone/runtime/core-options.cfg",
        "runtime/peel": src / "build/peel",
        "runtime/menutrim": src / "build/menutrim",
        "runtime/azahar_dynamic_libretro.so": src / "build/azahar_dynamic_libretro.so",
        "runtime/azahar_libretro.so": src / "build/bin/Release/azahar_libretro.so",
        "runtime/licenses/THIRD-PARTY-NOTICES.txt": HERE / "vendor/THIRD-PARTY-NOTICES.txt",
        "runtime/licenses/Dynarmic-LICENSE.txt": src / "licenses/Dynarmic-LICENSE.txt",
        "runtime/licenses/Azahar-GPL-2.0.txt": src / "licenses/Azahar-GPL-2.0.txt",
    }
    for name, path in inputs.items():
        files[APP + name] = path.read_bytes()
    files["store/tiles/Peel 3DS.sh"] = (HERE / "Peel 3DS.sh").read_bytes().replace(b"\r\n", b"\n")
    fixed = files[RUNTIME + "azahar_libretro.so"]
    dynamic = files[RUNTIME + "azahar_dynamic_libretro.so"]
    if not all(b"peel_state_v1\0" in blob for blob in (fixed, dynamic, files[RUNTIME + "peel"])):
        raise SystemExit("Missing save state support")
    if not rebuilt and (sha(fixed) != manifest["core_sha256"] or
                        sha(dynamic) != manifest["dynamic_core"]["sha256"]):
        raise SystemExit("Wrong release core")
    manifest["core_sha256"] = sha(fixed)
    manifest["dynamic_core"]["sha256"] = sha(dynamic)
    if b"peel_dynamic_status\0" not in dynamic:
        raise SystemExit("Dynamic scale support missing")
    manifest["core_source_path"] = "Peel-3DS-v0.1.4-source.tar.gz"
    manifest["prerelease"] = True
    if rebuilt:
        manifest["release"] += "+local"
    manifest["frontend_sha256"] = {"light": sha(files[RUNTIME + "peel"])}
    manifest["standalone_sha256"] = {
        "../library": sha(files[APP + "library"]),
        "../update.py": sha(files[APP + "update.py"]),
        "../run-peel": sha(files[APP + "run-peel"]),
        "menutrim": sha(files[RUNTIME + "menutrim"]),
        "core-options.cfg": sha(files[RUNTIME + "core-options.cfg"]),
    }
    files[APP + "VERSION"] = (manifest["release"][1:] + "\n").encode()
    files[RUNTIME + "peel-runtime.json"] = (json.dumps(manifest, indent=2, ensure_ascii=False) + "\n").encode()
    executable = {APP + "library", APP + "run-peel", APP + "play.sh", RUNTIME + "peel", RUNTIME + "menutrim", "store/tiles/Peel 3DS.sh"}
    dest.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(dest, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in sorted(files.items()):
            info = zipfile.ZipInfo(name, (2026, 12, 13, 0, 0, 0))
            info.create_system = 3
            info.external_attr = (0o100755 if name in executable else 0o100644) << 16
            z.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(dest) as z:
        if z.testzip() or set(z.namelist()) != set(files):
            raise SystemExit("ZIP verification failed")
    print(sha(dest.read_bytes()), dest.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base_zip", type=Path)
    parser.add_argument("source_dir", type=Path)
    parser.add_argument("output_zip", type=Path)
    parser.add_argument("--rebuilt", action="store_true", help="Mark locally rebuilt core binaries")
    args = parser.parse_args()
    package(args.base_zip, args.source_dir, args.output_zip, args.rebuilt)
