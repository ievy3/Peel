#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Peel 3DS release and achievement set worker. Invoked by the library, never by a running game."""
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
REPO = "ievy3/Peel-3DS"
PREFIX = "store/apps/peel3ds/"
LIMIT = 192 * 1024**2
EXPANDED = 512 * 1024**2
MIB = 1024**2
TAG = re.compile(r"v([0-9]{1,6})\.([0-9]{1,6})\.([0-9]{1,6})")
MANIFEST = "runtime/peel-runtime.json"
# Achievement sets are plain files on a static site. The frontend reads this folder at game start.
SITE = "https://ievy3.github.io/Peel-3DS-Achievements/"
SETS = Path(os.environ.get("PEEL_ACH_DIR") or "/data/peel/achievements") / "sets"
TITLE_ID = re.compile(r"[0-9A-F]{16}")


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


def get(url, limit, progress=False):
    # curl's default CA verification is mandatory, including on release asset redirects.
    cmd = ["curl", "-q", "-fsSL", "--proto", "=https", "--proto-redir", "=https",
           "--max-redirs", "5", "--connect-timeout", "6", "--max-time",
           "240" if progress else "15", "-A", "Peel-3DS-Updater", url]
    with subprocess.Popen(cmd, stdout=subprocess.PIPE) as p:
        try:
            size = 0
            last = -1
            while block := p.stdout.read(128 * 1024):
                size += len(block)
                if size > limit:
                    raise Failure("invalid")
                yield block
                percent = size * 100 // limit
                if progress and percent >= last + 2:
                    emit("progress", percent)
                    last = percent
            if p.wait():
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
        for a in release.get("assets", []):
            digest = a.get("digest") or ""
            if (a.get("name") != name or a.get("state") != "uploaded"
                    or not re.fullmatch(r"sha256:[0-9a-f]{64}", digest)
                    or not 0 < a["size"] <= LIMIT):
                continue
            if best is None or number(tag) > number(best[0]):
                best = (tag, a["size"], digest[7:])
    return best


def latest(previews):
    data = b"".join(get(f"https://api.github.com/repos/{REPO}/releases?per_page=100", 8*MIB))
    items = json.loads(data)
    if not isinstance(items, list):
        raise Failure("network")
    return resolve(items, previews)


def sha(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        while block := stream.read(256 * 1024):
            digest.update(block)
    return digest.hexdigest()


def validate(app, tag, legacy=False):
    if version(app) != tag:
        raise Failure("invalid")
    meta = json.loads((app / MANIFEST).read_text())
    files = {
        "library": meta["standalone_sha256"]["../library"],
        "run-peel": meta["standalone_sha256"]["../run-peel"],
        "runtime/peel": meta["frontend_sha256"]["light"],
        "runtime/azahar_libretro.so": meta["core_sha256"],
        "runtime/azahar_dynamic_libretro.so": meta["dynamic_core"]["sha256"],
        "runtime/mesa/libgallium-26.3.1.so": meta["mesa"]["libgallium_sha256"],
    }
    if not legacy:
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
        if "../manage.py" in meta["standalone_sha256"]:
            files["manage.py"] = meta["standalone_sha256"]["../manage.py"]
            files["vendor/qrcodegen.py"] = meta["standalone_sha256"]["../vendor/qrcodegen.py"]
        files["update.py"] = meta["standalone_sha256"]["../update.py"]
    if any(not (app / f).is_file() for f in ("play.sh", "probe.3dsx", "runtime/core-options.cfg",
                                             "runtime/mesa/libGLESv2.so.2", "NotoSansKR-600.ttf")):
        raise Failure("invalid")
    for name, digest in files.items():
        if not (app / name).is_file() or sha(app / name) != digest:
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
                continue  # Keep the installed BananaOS entry point and artwork.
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
            if name in ("library", "run-peel", "play.sh", "runtime/peel", "runtime/menutrim", "runtime/peel-cia"):
                path.chmod(0o755)


def download(asset, work):
    tag, size, digest = asset
    if shutil.disk_usage(work).free < size + 24*MIB:
        raise Failure("space")
    path = work / "package.zip"
    url = f"https://github.com/{REPO}/releases/download/{tag}/Peel-3DS-{tag}-BananaOS-aarch64.zip"
    with path.open("xb") as output:
        for block in get(url, size, True):
            output.write(block)
    emit("verify")
    if path.stat().st_size != size or sha(path) != digest:
        raise Failure("invalid")
    candidate = work / "app"
    extract(path, candidate)
    validate(candidate, tag)
    return candidate


def switch(app, work, candidate):
    # All directories live on one filesystem. Never merge into the active installation.
    previous, retired, pending = work / "previous", work / "retired", work / "pending"
    if pending.exists() or app.stat().st_dev != candidate.stat().st_dev:
        raise Failure("busy")
    if retired.exists():
        shutil.rmtree(retired)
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
            candidate.rename(app)
        except BaseException:
            previous.rename(app)
            raise
    except BaseException:
        if app.exists():
            pending.unlink(missing_ok=True)
            if retired.exists() and not previous.exists():
                retired.rename(previous)
        raise
    os.sync()
    if legacy:
        pending.unlink()  # The pre-updater library has no first-frame handshake.
    # The tile will recover previous if the new frontend fails before its first frame.


def document(data):
    # Site answers are untrusted: one JSON object of format 1, or nothing.
    try:
        root = json.loads(data.decode("utf-8"))
    except (ValueError, RecursionError):
        raise Failure("invalid")
    if not isinstance(root, dict) or type(root.get("format")) is not int or root["format"] != 1:
        raise Failure("invalid")
    return root


def revision(root):
    # A set may leave its revision out; the site lists it as 1, and so does this.
    value = root.get("revision", 1)
    if type(value) is not int or not 1 <= value <= 0x7FFFFFFF:
        raise Failure("invalid")
    return value


def store(path, data):
    # The frontend sees the old file or the whole new one, never a part.
    path.parent.mkdir(parents=True, exist_ok=True)
    for stale in path.parent.glob(".set-*"):  # Left by a run that was cut off.
        stale.unlink(missing_ok=True)
    handle, temp = tempfile.mkstemp(prefix=".set-", dir=path.parent)
    try:
        with os.fdopen(handle, "wb") as output:
            output.write(data)
            output.flush()
            os.fsync(output.fileno())
        os.chmod(temp, 0o644)
        os.replace(temp, path)
    except BaseException:
        Path(temp).unlink(missing_ok=True)
        raise
    try:  # The set is in place; a folder that will not sync does not undo that.
        folder = os.open(path.parent, os.O_RDONLY)
        try:
            os.fsync(folder)
        finally:
            os.close(folder)
    except OSError:
        pass


def achievement_set(title):
    # One game, on the user's request. The requests carry no query and nothing about the device.
    if not TITLE_ID.fullmatch(title):
        raise Failure("invalid")
    sets = document(b"".join(get(SITE + "index.json", MIB))).get("sets")
    if not isinstance(sets, list):
        raise Failure("invalid")
    entry = next((e for e in sets if isinstance(e, dict) and isinstance(e.get("title_id"), str)
                  and e["title_id"].isascii() and e["title_id"].upper() == title), None)
    if entry is None:
        emit("set", "none")
        return
    name = f"sets/{title}.json"
    size, digest = entry.get("size"), entry.get("sha256")
    # The index never chooses a path: the address and the file name both come from the title ID.
    if (entry.get("file") != name or type(size) is not int or not 0 < size <= MIB
            or not isinstance(digest, str) or not re.fullmatch(r"[0-9a-f]{64}", digest)):
        raise Failure("invalid")
    path = SETS / f"{title}.json"
    try:
        old = document(path.read_bytes())
        have = revision(old) if old.get("title_id") == title else 0
    except (OSError, Failure):
        have = 0  # Missing or unusable. A good download replaces it.
    if have >= revision(entry):
        emit("set", "current", have)
        return
    data = b"".join(get(SITE + name, MIB))
    if len(data) != size or hashlib.sha256(data).hexdigest() != digest:
        raise Failure("invalid")
    new = document(data)
    items = new.get("achievements")
    if new.get("title_id") != title or revision(new) != revision(entry) or not isinstance(items, list):
        raise Failure("invalid")
    label = new.get("title") if isinstance(new.get("title"), str) else ""
    label = " ".join("".join(c if c.isprintable() else " " for c in label).split())[:80].strip()
    store(path, data)
    emit("set", "installed", revision(new), len(items), label or title)


def run(args):
    action = args[0]
    if action == "ach-set":
        achievement_set(args[1])
        return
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
        best = latest(args[1] == "1")
        if best and number(best[0]) > number(current):
            emit("available", *best)
        else:
            emit("current", best[0] if best else "-")
        return
    WORK.mkdir(parents=True, exist_ok=True)
    with (WORK / "lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        if (WORK / "pending").exists():
            raise Failure("busy")
        if action == "restore":
            old = WORK / "previous"
            emit("verify")
            validate(old, args[1], legacy=args[1] == "v0.1.3")
            emit("install")
            switch(APP, WORK, old)
        elif action == "install":
            # Recheck the selected tag, exact size and digest after the user's confirmation.
            asset = latest(args[1] == "1")
            if (not asset or [str(x) for x in asset] != args[2:]
                    or number(asset[0]) <= number(current)):
                raise Failure("changed")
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
