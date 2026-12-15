#!/usr/bin/env python3
"""Package an ARM64 build using the v0.1.0 layout and pinned r27 cores and r26 Mesa."""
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
    if manifest["builtin_keyblob"] is not False or manifest["version"] not in ("r24u", "r25.2", "r25.3") or manifest["release"] not in ("v0.1.4", "v0.1.5-dev", "v0.1.5", "v0.1.6", "v0.1.7"):
        raise SystemExit("Invalid base or key blob configuration")
    manifest.update(version="r27", release="v0.1.8", core_build_date="2026-12-15",
                    core_note="r27 fixed and dynamic cores with profile headers, initial language selection, render counters and r26 Mesa.")
    for patch in ("standalone/r25.2/peel-core-r25.patch", "standalone/r25.2/distribution.patch", "standalone/r25.3/fastforward-r25.3.patch", "standalone/r26/render-r26.patch", "standalone/r27/mods-language-r27.patch"):
        if patch not in manifest["core_patches"]:
            manifest["core_patches"].append(patch)
    manifest["bundled_http_credentials"] = False
    manifest["distribution_changes"] = "No ClCertA fallback. Mandatory CIA content hashes. DLC requires a matching ticket."
    manifest["dynamic_core"].update(base="r27", patches=["standalone/r25.2/dynamic-core-r25.patch"])
    manifest["library_ui"] = {"install_tab": True, "management_cards": True,
                              "live_stick_preview": True, "gateway_entry": True}
    manifest["opendsp"] = {"version":"1.3.1", "install":"optional"}
    manifest["cia"] = {"helper":"peel-cia", "encrypted":False, "verify_content_hashes":True, "dlc_requires_matching_ticket":True}
    manifest["save_states"]["undo_before_manual_load"] = True
    manifest["save_states"]["slots_per_rom"] = 5
    manifest["frontend_pause_menu"]["options"] = (
        "L/R for settings, X for graphics and mods. Save and load use Left/Right "
        "for slots and two A presses. F + R1 overwrites, F + L1 loads. START previews saved states."
    )
    manifest["menu_settings"].update({
        "peel_fps": ["off", "on", "temp"],
        "peel_ff_limit": ["1.5", "2", "3", "4", "unlimited"],
    })
    manifest["launcher_environment"].update({
        "AZAHAR_GL_HALF_SCALE_TARGETS": "0 by default, 1 for half-scale targets in Graphics & mods",
        "PEEL_FPS": "1 for FPS and speed, 2 adds CPU and GPU temperatures when available",
        "PEEL_FF_LIMIT": "Maximum emulation multiplier during fast-forward (default 2)",
    })
    pins = {n:h for h,n in (line.split() for line in (HERE / "r27/SHA256SUMS").read_text().splitlines())}
    hashes = dict(line.split("  ", 1)[::-1] for line in (src / "r24u/SHA256SUMS").read_text().splitlines())
    driver_name = "runtime/mesa/libgallium-26.3.1.so"
    hashes[driver_name] = pins[driver_name]
    for name, expected in hashes.items():
        if name.startswith("source/"):
            data = (src / "r24u" / Path(name).name).read_bytes()
        elif name.startswith("runtime/mesa/"):
            data = (src / "build" / name).read_bytes()
            files[APP + name] = data
        else:
            continue
        if sha(data) != expected:
            raise SystemExit("Wrong runtime or source input: " + name)
    if manifest["mesa"]["build_id"] != "7079c2e718ed15602c902e85e9c3b2f1588737f9":
        raise SystemExit("Wrong Mesa metadata")
    manifest["mesa"]["libgallium_sha256"] = pins[driver_name]
    pool_patch = "standalone/r26/mesa-pool-r26.patch"
    if pool_patch not in manifest["mesa"]["patches"]:
        manifest["mesa"]["patches"].append(pool_patch)
    inputs = {
        "library": src / "build/library",
        "vendor/qrcodegen.py": src / "standalone/vendor/qrcodegen.py",
        "manage.py": src / "standalone/manage.py",
        "update.py": src / "standalone/update.py",
        "play.sh": src / "standalone/play.sh",
        "run-peel": src / "standalone/run-peel",
        "runtime/core-options.cfg": src / "standalone/runtime/core-options.cfg",
        "runtime/peel": src / "build/peel",
        "runtime/whats-new.tsv": HERE / "whats-new.tsv",
        "runtime/opendsp.cdc": HERE / "vendor/opendsp.cdc",
        "runtime/licenses/OpenDSP-LICENSE.txt": HERE / "vendor/OpenDSP-LICENSE.txt",
        "runtime/peel-cia": src / "build/peel-cia",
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
    if files[RUNTIME + "whats-new.tsv"].decode("utf-8").splitlines()[:1] != [manifest["release"].removesuffix("-dev")]:
        raise SystemExit("Release notes must match this build")
    fixed = files[RUNTIME + "azahar_libretro.so"]
    dynamic = files[RUNTIME + "azahar_dynamic_libretro.so"]
    if not all(b"peel_state_v1\0" in blob for blob in (fixed, dynamic, files[RUNTIME + "peel"])):
        raise SystemExit("Missing save state support")
    if not rebuilt:
        for name,digest in pins.items():
            if sha(files[APP+name]) != digest:
                raise SystemExit("Wrong r27 input: " + name)
    for symbol in (b"peel_cia_install_v1\0", b"peel_cia_inspect_v1\0", b"peel_exit_reason_v1\0", b"peel_render_metrics_v1\0", b"peel_mod_status_v1\0"):
        if not all(symbol in blob for blob in (fixed, dynamic)):
            raise SystemExit("Missing r27 API")
    if sha(files[RUNTIME+"opendsp.cdc"]) != "0039935e1f4dc4962d7331f557a88c110beea3144276de1a477d4dec71c7e500":
        raise SystemExit("Expected OpenDSP v1.3.1")
    if b"--no-verify" in files[RUNTIME+"peel-cia"]:
        raise SystemExit("Unexpected CLI verification override")
    manifest["core_sha256"] = sha(fixed)
    manifest["dynamic_core"]["sha256"] = sha(dynamic)
    if b"peel_dynamic_status\0" not in dynamic:
        raise SystemExit("Dynamic scale support missing")
    manifest["core_source_path"] = "Peel-3DS-v0.1.8-source.tar.gz"
    manifest["prerelease"] = True
    if rebuilt:
        manifest["release"] += "+local"
    manifest["frontend_sha256"] = {"light": sha(files[RUNTIME + "peel"])}
    manifest["standalone_sha256"] = {
        "../library": sha(files[APP + "library"]),
        "../vendor/qrcodegen.py": sha(files[APP + "vendor/qrcodegen.py"]),
        "../manage.py": sha(files[APP + "manage.py"]),
        "../update.py": sha(files[APP + "update.py"]),
        "../play.sh": sha(files[APP + "play.sh"]),
        "../run-peel": sha(files[APP + "run-peel"]),
        "whats-new.tsv": sha(files[RUNTIME + "whats-new.tsv"]),
        "opendsp.cdc": sha(files[RUNTIME + "opendsp.cdc"]),
        "licenses/OpenDSP-LICENSE.txt": sha(files[RUNTIME + "licenses/OpenDSP-LICENSE.txt"]),
        "peel-cia": sha(files[RUNTIME + "peel-cia"]),
        "menutrim": sha(files[RUNTIME + "menutrim"]),
        "core-options.cfg": sha(files[RUNTIME + "core-options.cfg"]),
    }
    files[APP + "VERSION"] = (manifest["release"][1:] + "\n").encode()
    files[RUNTIME + "peel-runtime.json"] = (json.dumps(manifest, indent=2, ensure_ascii=False) + "\n").encode()
    executable = {APP + "library", APP + "run-peel", APP + "play.sh", RUNTIME + "peel", RUNTIME + "menutrim", RUNTIME + "peel-cia", "store/tiles/Peel 3DS.sh"}
    dest.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(dest, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in sorted(files.items()):
            info = zipfile.ZipInfo(name, (2026, 12, 15, 0, 0, 0))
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
