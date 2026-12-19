#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Sign a release ZIP, or check its signature, with the updater's own verifier.

Run on Linux (or WSL) with OpenSSL 3. See docs/release-signing.md.

  sign-update.py --key /safe/place/peel-key.pem [--previous OLD.zip] Peel-3DS-vX.Y.Z-BananaOS-aarch64.zip
  sign-update.py --check [--previous OLD.zip] path/to/Peel-3DS-vX.Y.Z-BananaOS-aarch64.zip

OpenSSL asks for the passphrase itself. This script never sees or stores it.
"""
import argparse
import base64
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import zipfile

REPO = Path(__file__).resolve().parents[2]


def load(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


sys.dont_write_bytecode = True
u = load(REPO / "test-device/update.py", "peel_update")
p = load(REPO / "test-device/package.py", "peel_package")


def stop(text):
    raise SystemExit("Not signed: " + text)


def inspect(path):
    """Return (tag, size, sha256) and the public keys inside the ZIP."""
    match = re.fullmatch(r"Peel-3DS-(v[0-9.]+)-BananaOS-aarch64\.zip", path.name)
    if not match or not u.TAG.fullmatch(match[1]):
        stop("the ZIP must have its release file name")
    with zipfile.ZipFile(path) as z:
        tag = json.loads(z.read(u.PREFIX + u.MANIFEST))["release"]
        keys = p.release_keys(z.read(u.PREFIX + "update.py"))
    if tag != match[1]:
        stop(f"the ZIP contains {tag}, not {match[1]}")
    size = path.stat().st_size
    if not 0 < size <= u.LIMIT:
        stop("the ZIP is larger than the updater accepts")
    return (tag, size, u.sha(path)), keys


def previous_keys(path):
    with zipfile.ZipFile(path) as z:
        return p.release_keys(z.read(u.PREFIX + "update.py"))


def sign(key, body):
    key = key.resolve()
    if key.is_relative_to(REPO):
        stop("keep the private key outside the repository")
    if b"-----BEGIN ENCRYPTED PRIVATE KEY-----" not in key.read_bytes():
        stop("the private key must be protected with a passphrase")
    with tempfile.TemporaryDirectory() as tmp:
        message = Path(tmp) / "statement"
        message.write_bytes(body)
        result = Path(tmp) / "signature"
        done = subprocess.run(["openssl", "pkeyutl", "-sign", "-rawin", "-inkey", str(key),
                               "-in", str(message), "-out", str(result)])
        if done.returncode or not result.is_file():
            stop("OpenSSL could not sign (wrong passphrase?)")
        return result.read_bytes()


def verify(data, asset, keys, what):
    try:
        return u.check_signature(data, asset, keys)
    except u.Failure as exc:
        stop(f"the signature is not valid for {what} ({exc})")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("zip", type=Path)
    parser.add_argument("--key", type=Path, action="append", default=[], help="encrypted private key, repeatable")
    parser.add_argument("--check", action="store_true", help="only check an existing .sig file")
    parser.add_argument("--previous", type=Path, action="append", default=[],
                        help="an earlier signed release ZIP whose users must be able to install this one, repeatable")
    args = parser.parse_args(argv)
    if bool(args.key) == args.check:
        parser.error("use either --key or --check")
    asset, keys = inspect(args.zip)
    if set(keys) != set(u.KEYS):
        stop("the keys in the ZIP differ from this checkout")
    output = args.zip.with_name(args.zip.name + ".sig")
    body = u.statement(*asset)
    if args.check:
        data = output.read_bytes()
    else:
        if output.exists():
            stop(f"{output.name} already exists")
        data = body
        for path in args.key:
            signature = sign(path, body)
            known = [k for k in {*keys, *(k for old in args.previous for k in previous_keys(old))}
                     if u.ed25519(bytes.fromhex(k), signature, body)]
            if not known:
                stop("this private key does not belong to a trusted public key")
            data += b"sig " + u.key_id(bytes.fromhex(known[0])).encode() + b" " + base64.b64encode(signature) + b"\n"
    used = verify(data, asset, keys, "this release")
    for old in args.previous:
        verify(data, asset, previous_keys(old), old.name)
    if not args.check:
        with output.open("xb") as f:
            f.write(data)
    print(f"{output.name}: valid for {asset[0]}, key {used}")
    if not args.previous:
        print("Earlier signed releases were NOT checked. Pass each one you support with --previous, "
              "both when signing and with --check. docs/release-signing.md lists the two exceptions.")


if __name__ == "__main__":
    main()
