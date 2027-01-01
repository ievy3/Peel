#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Peel 3DS release worker. Invoked by the library, never by a running game."""
import base64
import binascii
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import zipfile

APP = Path("/data/store/apps/peel3ds")
WORK = Path("/data/peel/updates")
# BananaOS 0.8.3 and later show this file in place of our GPU module while Peel runs, when ours is for another kernel.
SYSTEM_MODULE = Path("/usr/lib/banana/mali/mali_kbase.ko")
REPO = "ievy3/Peel-3DS"
PREFIX = "store/apps/peel3ds/"
LIMIT = 192 * 1024**2
EXPANDED = 512 * 1024**2
MIB = 1024**2
TAG = re.compile(r"v([0-9]{1,6})\.([0-9]{1,6})\.([0-9]{1,6})")
MANIFEST = "runtime/peel-runtime.json"
# Ed25519 public keys trusted to sign releases, 64 hex digits each: the key in use and the spare.
# One valid signature from either is enough. Private keys never belong in this repository.
# package.py refuses to build a release until both are set. See docs/release-signing.md.
KEYS = (
    "0481a940289796544c31393235f276fdbd223d4af6c4b5afc9bcb06d964866d8",
    "54f5356cfea3b9fcd3578ad31ff9cfd450683427472ce8cb78871d6a26fa9dd6",
)
SIGNATURE_LIMIT = 4096


class Failure(Exception):
    pass


def emit(*parts):
    print(*parts, flush=True)


def version(app):
    tag = json.loads((app / MANIFEST).read_text())["release"]
    if not TAG.fullmatch(tag.removesuffix("+local").removesuffix("-dev")):
        raise Failure("invalid")
    return tag


def number(tag):
    parsed = TAG.match(tag)
    if not parsed:
        raise Failure("invalid")
    return tuple(map(int, parsed.groups())) + (0 if tag.removesuffix("+local").endswith("-dev") else 1,)


def get(url, limit, progress=False, offset=0, status=False):
    # curl's default CA verification is mandatory, including on release asset redirects.
    cmd = ["curl", "-q", "-fsSL", "--proto", "=https", "--proto-redir", "=https",
           "--max-redirs", "5", "--connect-timeout", "6", "-A", "Peel-3DS-Updater"]
    if progress:
        # A slow connection can still finish. Stop a stalled one so the picker
        # can retry. curl rejects servers that ignore the requested byte range.
        cmd += ["--speed-limit", "1024", "--speed-time", "90"]
        if offset:
            cmd += ["--continue-at", str(offset)]
    else:
        cmd += ["--max-time", "15"]
    if status:
        cmd += ["--write-out", "\n%{http_code}"]
        limit += 4  # That line is not part of the file.
    cmd.append(url)
    with subprocess.Popen(cmd, stdout=subprocess.PIPE) as p:
        try:
            size = offset
            last = -1
            if offset:
                last = offset * 100 // limit
                emit("progress", last)
            while block := p.stdout.read(128 * 1024):
                size += len(block)
                if size > limit:
                    raise Failure("invalid")
                yield block
                percent = size * 100 // limit
                if progress and percent >= last + 2:
                    emit("progress", percent)
                    last = percent
            code = p.wait()
            if offset and code == 33:
                raise Failure("range")
            if code:
                raise Failure("network")
        finally:
            if p.poll() is None:
                p.kill()


def resolve(releases, previews):
    best = None
    for release in releases:
        tag = release.get("tag_name", "")
        if (release.get("draft") or (release.get("prerelease") and not previews)
                or not TAG.fullmatch(tag)):
            continue
        name = f"Peel-3DS-{tag}-BananaOS-aarch64.zip"
        for a in release.get("assets") or []:
            digest = a.get("digest") or ""
            if (a.get("name") != name or a.get("state") != "uploaded"
                    or not re.fullmatch(r"sha256:[0-9a-f]{64}", digest)
                    or type(a.get("size")) is not int or not 0 < a["size"] <= LIMIT):
                continue
            if best is None or number(tag) > number(best[0]):
                best = (tag, a["size"], digest[7:])
    return best


def latest(previews):
    data = b"".join(get(f"https://api.github.com/repos/{REPO}/releases?per_page=100", 8*MIB))
    items = json.loads(data)
    if not isinstance(items, list):
        raise Failure("network")
    best = resolve(items, previews)
    # A published release can be missing its ZIP, or still be uploading. Never
    # describe a failed asset check as an empty channel or recommend switching.
    if best is None and any(not r.get("draft") and (previews or not r.get("prerelease"))
                            for r in items):
        raise Failure("unavailable")
    return best


def sha(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        while block := stream.read(256 * 1024):
            digest.update(block)
    return digest.hexdigest()


def statement(tag, size, digest):
    """The exact bytes a release signature covers. Nothing in a signature file is parsed for these."""
    return (f"peel3ds-release-v1\ntag {tag}\nasset Peel-3DS-{tag}-BananaOS-aarch64.zip\n"
            f"size {size}\nsha256 {digest}\n").encode("ascii")


def ed25519(key, signature, message):
    """Verify with the system's OpenSSL 3, which BananaOS already ships for Python and curl."""
    try:
        import ctypes
        from ctypes import c_char_p, c_int, c_size_t, c_void_p
        try:
            lib = ctypes.CDLL("libcrypto.so.3")
        except OSError:
            lib = ctypes.CDLL("libcrypto.so")
        new_key, new_context = lib.EVP_PKEY_new_raw_public_key, lib.EVP_MD_CTX_new
        begin, verify = lib.EVP_DigestVerifyInit, lib.EVP_DigestVerify
        free_context, free_key = lib.EVP_MD_CTX_free, lib.EVP_PKEY_free
    except (ImportError, OSError, AttributeError) as exc:
        print("No usable OpenSSL:", exc, file=sys.stderr)
        raise Failure("crypto") from None
    new_key.restype, new_key.argtypes = c_void_p, [c_int, c_void_p, c_char_p, c_size_t]
    new_context.restype, new_context.argtypes = c_void_p, []
    begin.restype, begin.argtypes = c_int, [c_void_p] * 5
    verify.restype, verify.argtypes = c_int, [c_void_p, c_char_p, c_size_t, c_char_p, c_size_t]
    free_context.restype, free_context.argtypes = None, [c_void_p]
    free_key.restype, free_key.argtypes = None, [c_void_p]
    if len(key) != 32 or len(signature) != 64:
        return False  # OpenSSL reads exactly this many bytes.
    pkey = new_key(1087, None, key, len(key))  # NID_ED25519
    context = new_context()
    try:
        if not pkey or not context or begin(context, None, None, None, pkey) != 1:
            raise Failure("crypto")
        return verify(context, signature, len(signature), message, len(message)) == 1
    finally:
        free_context(context)
        free_key(pkey)


def key_id(key):
    return hashlib.sha256(key).hexdigest()[:16]


def check_signature(data, asset, keys=None):
    """Accept data only as the expected statement followed by a signature from a trusted key."""
    trusted = {key_id(k): k for k in map(bytes.fromhex, KEYS if keys is None else keys)}
    if not trusted:
        raise Failure("crypto")
    body = statement(*asset)
    if len(data) > SIGNATURE_LIMIT or not data.startswith(body):
        raise Failure("signature")
    for line in data[len(body):].split(b"\n"):
        # Signatures by unknown keys are allowed beside a trusted one, for key replacement.
        match = re.fullmatch(rb"sig ([0-9a-f]{16}) ([A-Za-z0-9+/]{86}==)", line)
        key = match and trusted.get(match[1].decode())
        if key:
            try:
                signature = base64.b64decode(match[2], validate=True)
            except binascii.Error:
                continue
            if ed25519(key, signature, body):
                return key_id(key)
    raise Failure("signature")


def verify_release(asset):
    """Fetch and check the signature before any part of the ZIP is downloaded or opened."""
    tag = asset[0]
    url = f"https://github.com/{REPO}/releases/download/{tag}/Peel-3DS-{tag}-BananaOS-aarch64.zip.sig"
    data = bytearray()
    try:
        for block in get(url, SIGNATURE_LIMIT, status=True):
            data += block
    except Failure as exc:
        # Only a missing file means "not signed". Anything else may be a passing server error.
        if str(exc) == "network" and data.endswith(b"\n404"):
            raise Failure("unsigned") from None
        raise Failure("signature") if str(exc) == "invalid" else exc
    check_signature(bytes(data).rpartition(b"\n")[0], asset)


def launcher_xml(data):
    """Splice only the stock name. Preserve other Store entries byte for byte."""
    from xml.parsers import expat

    entry = b"<game><path>./Peel 3DS.sh</path><name>Peel</name></game>"
    if data is None:
        return b"<gameList>\n\t" + entry + b"\n</gameList>\n"
    # BananaOS uses UTF-8. Never reserialize a shared file or expand a DTD.
    if b"\0" in data:
        raise ValueError("unsupported Store encoding")
    data.decode("utf-8")
    parser = expat.ParserCreate()
    stack, matches = [], []
    fields = {}

    def start(tag, attrs):
        if not stack and tag != "gameList":
            raise ValueError("unexpected Store list root")
        if stack == ["gameList"] and tag == "game":
            fields.clear()
        stack.append(tag)
        if stack == ["gameList", "game", tag] and tag in ("path", "name"):
            fields.setdefault(tag, []).append(parser.CurrentByteIndex)

    def end(tag):
        nonlocal closing
        pos = parser.CurrentByteIndex
        if stack == ["gameList", "game", tag] and tag in ("path", "name"):
            fields[tag][-1] = (fields[tag][-1], pos)
        elif stack == ["gameList", "game"]:
            paths = fields.get("path", [])
            for a, b in paths:
                if data[a:b].partition(b">")[2].strip() in (b"./Peel 3DS.sh", b"Peel 3DS.sh"):
                    if len(paths) != 1:
                        raise ValueError("ambiguous Store path")
                    matches.append((pos, fields.get("name", [])))
        elif stack == ["gameList"]:
            closing = pos
        stack.pop()

    def reject_dtd(*args):
        raise ValueError("unsupported Store list DTD")

    closing = None
    parser.StartDoctypeDeclHandler = reject_dtd
    parser.StartElementHandler = start
    parser.EndElementHandler = end
    parser.Parse(data, True)
    if not matches:
        if data[closing:closing + 2] != b"</":  # Empty <gameList/>.
            return data[:closing - 2] + b">" + entry + b"</gameList>" + data[closing:]
        return data[:closing] + b"\t" + entry + b"\n" + data[closing:]
    if len(matches) != 1:
        return data
    pos, names = matches[0]
    if not names:
        return data[:pos] + b"<name>Peel</name>" + data[pos:]
    if len(names) != 1:
        return data
    a, b = names[0]
    field = data[a:b]
    if field in (b"<name/>", b"<name />"):
        return data[:a] + b"<name>Peel</name>" + data[b:]
    if not field.startswith(b"<name>") or field[6:].strip() not in (b"", b"Peel 3DS"):
        return data
    return data[:a + 6] + b"Peel" + data[b:]


def sync_launcher_title(store, work):
    # game-titles.tsv is the user's higher-priority override; never write it.
    folder = store / "tiles"
    script = folder / "Peel 3DS.sh"
    path = folder / "gamelist.xml"
    if folder.resolve() != folder or script.is_symlink() or not script.is_file():
        return
    if path.is_symlink() or (path.exists() and not path.is_file()):
        return
    from xml.parsers.expat import ExpatError
    original = path.read_bytes() if path.exists() else None
    try:
        result = launcher_xml(original)
    except (ValueError, ExpatError) as exc:
        print("Leaving BananaOS app list unchanged:", exc, file=sys.stderr)
        result = original
    if result != original:
        out = tempfile.NamedTemporaryFile(dir=folder, prefix=".peel-", delete=False)
        tmp = Path(out.name)
        try:
            with out:
                out.write(result)
                out.flush()
                os.fsync(out.fileno())
            tmp.chmod(0o644)
            # A Store install/removal may have raced the first frame.
            if path.is_symlink() or (path.read_bytes() if path.exists() else None) != original:
                raise OSError("BananaOS app list changed")
            os.replace(tmp, path)
        finally:
            tmp.unlink(missing_ok=True)
    info = path.stat()
    if path.read_bytes() != result:
        raise OSError("BananaOS app list changed")
    stamp = work / "launcher-title-v1"
    if not stamp.is_symlink():
        stamp.write_text(f"{info.st_ino} {info.st_size} {info.st_mtime_ns}\n")


def sync_artwork(source, store, *, previous=None, legacy=False):
    """Only replace a stock Peel image. Never copy tile scripts from the ZIP."""
    hashes = json.loads((source / MANIFEST).read_text())["standalone_sha256"]
    logo, pixel = hashes["../logo.png"], hashes["../tile.png"]
    image = source / ("logo.png" if legacy else "tile.png")
    desired = logo if legacy else pixel
    if image.is_symlink() or not image.is_file() or sha(image) != desired:
        raise Failure("invalid")
    known = {logo, pixel}
    # Future revisions may bring different pixel artwork.
    if previous and (previous / MANIFEST).is_file():
        old = json.loads((previous / MANIFEST).read_text())
        known.add(old.get("standalone_sha256", {}).get("../tile.png"))
    for kind in ("box", "label"):
        folder = store / "tiles/media" / kind
        if folder.resolve() != folder:
            continue
        folder.mkdir(parents=True, exist_ok=True)
        tile = folder / "Peel 3DS.png"
        if tile.is_symlink():
            continue
        if tile.exists():
            if not tile.is_file():
                continue
            current = sha(tile)
            if current == desired or current not in known:
                continue
        out = tempfile.NamedTemporaryFile(dir=folder, prefix=".peel-", delete=False)
        tmp = Path(out.name)
        try:
            with out, image.open("rb") as src:
                shutil.copyfileobj(src, out)
                out.flush()
                os.fsync(out.fileno())
            tmp.chmod(0o644)
            os.replace(tmp, tile)
        finally:
            tmp.unlink(missing_ok=True)


def validate(app, tag, legacy=False):
    if version(app) != tag:
        raise Failure("invalid")
    meta = json.loads((app / MANIFEST).read_text())
    files = {
        "library": meta["standalone_sha256"]["../library"],
        "run-peel": meta["standalone_sha256"]["../run-peel"],
        "runtime/peel": meta["frontend_sha256"]["light"],
        "runtime/azahar_libretro.so": meta["core_sha256"],
        "runtime/mesa/libgallium-26.3.1.so": meta["mesa"]["libgallium_sha256"],
    }
    dynamic = meta.get("dynamic_core")
    if not isinstance(dynamic, dict):
        raise Failure("invalid")
    if meta.get("core_layout") == "per-renderer":
        # The old updater requires this file even though neither renderer loads it.
        if (dynamic.get("retired") is not True or "vulkan_core" not in meta
                or dynamic.get("sha256") != hashlib.sha256(b"retired\n").hexdigest()):
            raise Failure("invalid")
    elif "core_layout" in meta or "retired" in dynamic:
        raise Failure("invalid")
    # For older packages this still checks the full dynamic OpenGL library.
    files["runtime/azahar_dynamic_libretro.so"] = dynamic.get("sha256")
    if "vulkan_core" in meta:
        files["runtime/azahar_vulkan_libretro.so"] = meta["vulkan_core"].get("sha256")
        files["runtime/vulkan.sh"] = meta["standalone_sha256"].get("vulkan.sh")
    for driver in (meta[key] for key in ("vulkan_driver", "malisx2_driver") if key in meta):
        files.update({"runtime/" + driver["path"] + name: digest for name, digest in driver["sha256"].items()})
    if not legacy:
        if number(tag) >= number("v0.2.9-dev"):
            for name in ("tile.png", "logo.png"):
                files[name] = meta["standalone_sha256"].get("../" + name)
        if "whats-new.tsv" in meta["standalone_sha256"]:
            files["runtime/whats-new.tsv"] = meta["standalone_sha256"]["whats-new.tsv"]
        if number(tag) >= number("v0.1.5-dev"):
            files["play.sh"] = meta["standalone_sha256"]["../play.sh"]
        if number(tag) >= number("v0.1.5") or meta.get("version") == "r25.2":
            for name in ("peel-cia","menutrim","core-options.cfg"):
                files["runtime/"+name] = meta["standalone_sha256"].get(name)
        if meta.get("software_keyboard", {}).get("pinyin"):
            for name in ("pinyin.bin","licenses/Unicode-License.txt"):
                files["runtime/"+name] = meta["standalone_sha256"].get(name)
        if meta.get("opendsp"):
            for name in ("opendsp.cdc", "licenses/OpenDSP-LICENSE.txt"):
                files["runtime/"+name] = meta["standalone_sha256"].get(name)
        if meta.get("cheat_db"):
            for name in ("cheats.db", "licenses/Sharkive-GPL-3.0.txt"):
                files["runtime/"+name] = meta["standalone_sha256"].get(name)
        if "../manage.py" in meta["standalone_sha256"]:
            files["manage.py"] = meta["standalone_sha256"]["../manage.py"]
            files["vendor/qrcodegen.py"] = meta["standalone_sha256"]["../vendor/qrcodegen.py"]
        files["update.py"] = meta["standalone_sha256"]["../update.py"]
    if any(not (app / f).is_file() for f in ("play.sh", "probe.3dsx", "runtime/core-options.cfg",
                                             "runtime/mesa/libGLESv2.so.2", "NotoSansKR-600.ttf")):
        raise Failure("invalid")
    for name, digest in files.items():
        if not (app / name).is_file():
            raise Failure("invalid")
        found = sha(app / name)
        if found != digest and not (name.endswith("/mali_kbase.ko") and digest and SYSTEM_MODULE.is_file()
                                    and found == sha(SYSTEM_MODULE)):
            raise Failure("invalid")
    if not legacy and meta.get("cheat_db"):
        db = meta["cheat_db"]
        with (app / "runtime/cheats.db").open("rb") as stream:
            head = stream.read(36)
        # A later schema is the new manage.py's business: only header and manifest must agree.
        schema = db.get("schema")
        if (len(head) != 36 or head[:8] != b"PEELCHT1" or type(schema) is not int or schema < 1
                or int.from_bytes(head[8:10], "little") != schema
                or head[20:36].rstrip(b"\0") != str(db.get("version")).encode()
                or db.get("sha256") != files["runtime/cheats.db"]):
            raise Failure("invalid")
    if not legacy:
        # Exercise the target loader and basic resources without touching KMS or input.
        subprocess.run(["./library", "--update-test"], cwd=app, timeout=15, check=True,
                       stdout=subprocess.DEVNULL)


def extract(archive, dst):
    with zipfile.ZipFile(archive) as z:
        entries = z.infolist()
        if len(entries) > 1024 or sum(f.file_size for f in entries) > EXPANDED:
            raise Failure("invalid")
        if shutil.disk_usage(dst.parent).free < sum(f.file_size for f in entries) + 24*MIB:
            raise Failure("space")
        seen = set()
        for f in entries:
            if f.is_dir():
                continue
            if f.filename.startswith("store/tiles/"):
                continue  # Keep the launcher. The new app handles its own artwork after startup.
            if not f.filename.startswith(PREFIX):
                raise Failure("invalid")
            name = f.filename[len(PREFIX):]
            if (any(not part or part in (".", "..") or part.endswith((" ", "."))
                    for part in name.split("/")) or "\\" in name or ":" in name
                    or name.casefold() in seen or stat.S_ISLNK(f.external_attr >> 16)):
                raise Failure("invalid")
            seen.add(name.casefold())
            path = dst / name
            path.parent.mkdir(parents=True, exist_ok=True)
            with z.open(f) as source, path.open("xb") as output:
                shutil.copyfileobj(source, output, 256 * 1024)
                output.flush()
                os.fsync(output.fileno())
            if name in ("library", "run-peel", "play.sh", "runtime/peel", "runtime/menutrim", "runtime/peel-cia", "runtime/vulkan.sh"):
                path.chmod(0o755)


def download(asset, work):
    tag, size, digest = asset
    # The extraction stage is disposable. Keep at most one partial ZIP outside
    # it under the updater lock, keyed by the freshly checked release digest.
    if not re.fullmatch(r"[a-f0-9]{64}", digest) or not 0 < size <= LIMIT:
        raise Failure("invalid")
    path = work.parent / f"download-{digest}.part"
    for other in work.parent.glob("download-*.part"):
        if other != path and re.fullmatch(r"download-[a-f0-9]{64}\.part",other.name) and other.is_file():
            other.unlink()
    if path.is_symlink() or (path.exists() and not path.is_file()):
        raise Failure("storage")
    url = f"https://github.com/{REPO}/releases/download/{tag}/Peel-3DS-{tag}-BananaOS-aarch64.zip"
    while True:
        offset = path.stat().st_size if path.exists() else 0
        if offset > size:
            path.unlink()
            continue
        if shutil.disk_usage(work).free < (size-offset) + 24*MIB:
            raise Failure("space")
        if offset < size:
            try:
                flags = os.O_WRONLY | os.O_CREAT | os.O_NOFOLLOW | os.O_APPEND
                with os.fdopen(os.open(path,flags,0o600),"ab") as output:
                    for block in get(url, size, True, offset):
                        output.write(block)
                    output.flush()
                    os.fsync(output.fileno())
            except Failure as exc:
                if str(exc) in ("range","invalid"):
                    path.unlink(missing_ok=True)
                    if offset:
                        continue  # Retry once from zero on an unusable prefix.
                raise
        emit("verify")
        if path.stat().st_size == size and sha(path) == digest:
            break
        path.unlink(missing_ok=True)
        if not offset:
            raise Failure("invalid")
    path.rename(work / "package.zip")
    path = work / "package.zip"
    candidate = work / "app"
    extract(path, candidate)
    validate(candidate, tag)
    return candidate


def is_installation(path):
    return (not path.is_symlink() and path.is_dir() and
            (path / "library").is_file() and (path / MANIFEST).is_file())


def recover_backup(work, purge=True):
    previous, retired = work / "previous", work / "retired"
    if (work / "pending").exists() or not is_installation(retired):
        return
    # A damaged previous beside a complete retired copy would otherwise block
    # every later update. The complete copy is the rollback to keep.
    if purge and (previous.exists() or previous.is_symlink()) and not is_installation(previous):
        discard(previous, work)
    if not previous.exists() and not previous.is_symlink():
        retired.rename(previous)
        os.sync()


def discard(path, work):
    # Move the folder to a name that tidy() owns before deleting it. An
    # interrupted removal then never leaves a partial tree in the swap slot.
    trash = work / "stage-_retired"
    for old in (trash, path):
        if old.is_symlink() or old.is_file():
            old.unlink()
    if trash.exists():
        shutil.rmtree(trash)
    if path.exists():
        path.rename(trash)
        shutil.rmtree(trash)


def switch(app, work, candidate):
    # All directories live on one filesystem. Never merge into the active installation.
    previous, retired, pending = work / "previous", work / "retired", work / "pending"
    recover_backup(work)
    if pending.exists() or app.stat().st_dev != candidate.stat().st_dev:
        raise Failure("busy")
    if retired.exists() or retired.is_symlink():
        # retired is a swap slot. Refuse only when it is the sole rollback copy.
        # A folder left half-deleted by a power cut must not block every later
        # update, so anything else in that slot is discarded as before.
        if is_installation(retired) and not is_installation(previous):
            raise Failure("busy")
        discard(retired, work)
    restoring = candidate == previous
    legacy = restoring and version(previous) == "v0.1.3"
    if previous.exists():
        previous.rename(retired)
    if restoring:
        candidate = retired
    try:
        pending.write_text(version(candidate))
        os.sync()
        app.rename(previous)
        try:
            os.sync()
            candidate.rename(app)
        except BaseException:
            previous.rename(app)
            raise
    except BaseException:
        if app.exists():
            pending.unlink(missing_ok=True)
            if retired.exists() and not previous.exists():
                retired.rename(previous)
            os.sync()
        raise
    os.sync()
    if legacy:
        pending.unlink()  # The pre-updater library has no first-frame handshake.
        os.sync()
    # The tile will recover previous if the new frontend fails before its first frame.


def tidy(work):
    # Call with the lock held. An interrupted download leaves its stage folder
    # and every recovery by the tile leaves the installation that failed. Keep
    # only the newest failed installation for diagnosis.
    failed = []
    stages = []
    for path in work.iterdir():
        if path.is_symlink() or not path.is_dir():
            continue
        match = re.fullmatch(r"failed-([0-9]+)-([0-9]+)", path.name)
        if match:
            failed.append((int(match[1]), int(match[2]), path))
        elif re.fullmatch(r"stage-[a-z0-9_]{8}", path.name):
            stages.append(path)
    for path in stages + [item[2] for item in sorted(failed)[:-1]]:
        shutil.rmtree(path, ignore_errors=True)


def prune_downloads(work, keep=None):
    # Call with the lock held. A partial ZIP only helps the release on offer.
    for path in work.glob("download-*.part"):
        if (re.fullmatch(r"download-[a-f0-9]{64}\.part", path.name) and not path.is_symlink()
                and path.is_file() and path.name != f"download-{keep}.part"):
            path.unlink(missing_ok=True)


def run(args):
    action = args[0]
    current = version(APP)
    if action == "notes":
        tag = args[1]
        if not TAG.fullmatch(tag) or number(tag) <= number(current):
            raise Failure("invalid")
        url = f"https://raw.githubusercontent.com/{REPO}/{tag}/test-device/whats-new.tsv"
        data = b"".join(get(url, 16384))
        if data.decode("utf-8").splitlines()[:1] != [tag]:
            raise Failure("invalid")
        sys.stdout.buffer.write(data)
        return
    if action == "check":
        # args[1] is the channel: "1" is Beta (full releases and pre-releases), "0" is Stable
        # (full releases only). Nothing at or below the installed version is ever offered, so
        # moving from Beta to Stable cannot downgrade. The last word says why nothing is offered:
        # "none" when the channel has no release yet, "older" when the installed version is newer.
        best = latest(args[1] == "1")
        offered = best if best and number(best[0]) > number(current) else None
        if offered:
            emit("available", *best)
        elif not best:
            emit("current", "-", "none")
        else:
            emit("current", best[0], "same" if number(best[0]) == number(current) else "older")
        if WORK.is_dir():
            try:
                with (WORK / "lock").open("a") as lock:
                    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                    tidy(WORK)
                    prune_downloads(WORK, offered[2] if offered else None)
            except OSError:
                pass  # Another updater owns the folder, or it cannot be written.
        return
    WORK.mkdir(parents=True, exist_ok=True)
    with (WORK / "lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        # The artwork step runs while the picker draws its first frame. Leave
        # the slow cleanup to the background check and to the next install.
        if action not in ("artwork", "launcher-title"):
            tidy(WORK)
        if (WORK / "pending").exists():
            raise Failure("busy")
        # An install that is refused must leave the backup as it was. switch() repairs it
        # once the download has passed every check.
        if action == "launcher-title":
            sync_launcher_title(APP.parent.parent, WORK)
            return
        if action != "install":
            recover_backup(WORK, purge=action != "artwork")
        if action == "artwork":
            sync_artwork(APP, APP.parent.parent, previous=WORK / "previous")
            sync_launcher_title(APP.parent.parent, WORK)
            (WORK / "artwork-retry").unlink(missing_ok=True)
            return
        if action == "restore":
            old = WORK / "previous"
            emit("verify")
            validate(old, args[1], legacy=args[1] == "v0.1.3")
            emit("install")
            switch(APP, WORK, old)
            if number(args[1]) < number("v0.2.9-dev") and (old / "tile.png").is_file():
                # Older pickers read the box tile as their internal logo. The
                # outgoing app is now in previous. Keep a retry flag in case
                # the launcher needs to recover it after a failed first frame.
                try:
                    (WORK / "artwork-retry").touch(exist_ok=True)
                    sync_artwork(old, APP.parent.parent, legacy=True)
                except (Failure, OSError, ValueError, KeyError) as exc:
                    print("Could not restore BananaOS artwork:", exc, file=sys.stderr)
        elif action == "install":
            # Recheck the selected tag, exact size and digest after the user's confirmation.
            asset = latest(args[1] == "1")
            if (not asset or [str(x) for x in asset] != args[2:]
                    or number(asset[0]) <= number(current)):
                raise Failure("changed")
            # The signature covers this tag, name, size and digest. download() then holds the ZIP to them.
            verify_release(asset)
            with tempfile.TemporaryDirectory(prefix="stage-", dir=WORK) as temp:
                candidate = download(asset, Path(temp))
                if version(APP) != current:
                    raise Failure("changed")
                emit("install")
                switch(APP, WORK, candidate)
        else:
            raise Failure("invalid")
        emit("restart")


if __name__ == "__main__":
    if sys.argv[1:] in (["artwork"], ["launcher-title"]):
        # The first-frame hook uses the exit status to schedule a retry.
        run(sys.argv[1:])
        sys.exit(0)
    try:
        run(sys.argv[1:])
    except Failure as e:
        emit("error", str(e))
    except BlockingIOError:
        emit("error", "busy")
    except OSError as e:
        print(e, file=sys.stderr)
        emit("error", "space" if e.errno == 28 else "storage")
    except Exception as e:
        print(e, file=sys.stderr)
        emit("error", "invalid")
