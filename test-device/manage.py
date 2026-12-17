#!/usr/bin/env python3
"""Local, offline file operations for the Peel library. Never launch a game here."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
import time

ROOT = Path("/data/peel")
LEGACY = Path("/data/3ds-dev/save")
INSTALLER = Path("runtime/peel-cia")
ZERO = "0" * 32


def require(condition, reason="invalid"):
    if not condition:
        raise ValueError(reason)


def emit(*fields):
    print(*fields, flush=True)


def checked(p):
    require(p.resolve() == p.absolute())
    return p


DSP_SHA256 = "0039935e1f4dc4962d7331f557a88c110beea3144276de1a477d4dec71c7e500"


def install_dsp():
    data = checked(Path("runtime/opendsp.cdc")).read_bytes()
    require(hashlib.sha256(data).hexdigest() == DSP_SHA256, "hash")
    base = LEGACY if LEGACY.is_dir() else ROOT / "save"
    folder = checked(base / "Azahar/sdmc/3ds")
    folder.mkdir(parents=True, exist_ok=True)
    targets = [checked(folder / name) for name in ("dspfirm.cdc", "opendsp.cdc")]
    require(all(not p.exists() or p.is_file() for p in targets))
    added = kept = 0
    for path in targets:
        try:
            out = path.open("xb")
        except FileExistsError:
            if path.stat().st_size != len(data) or path.read_bytes() != data:
                kept += 1
            continue
        try:
            with out:
                out.write(data)
                out.flush()
                os.fsync(out.fileno())
            require(path.read_bytes() == data, "hash")
        except Exception:
            path.unlink(missing_ok=True)
            raise
        added += 1
    emit("dsp", "kept" if kept else "new" if added else "ready")


def titles():
    base = LEGACY if LEGACY.is_dir() else ROOT / "save"
    return checked(base / "Azahar/sdmc/Nintendo 3DS" / ZERO / ZERO / "title")


def record(tmd):
    require(len(tmd) >= 4)
    sig = int.from_bytes(tmd[:4], "big")
    require(0x10000 <= sig <= 0x10005)
    body = tmd[(0x240, 0x140, 0x80)[(sig - 0x10000) % 3]:]
    require(len(body) >= 0x9c4)
    title = body[0x4c:0x54].hex()
    version, count = struct.unpack_from(">HH", body, 0x9c)
    require(count and 0x9c4 + count * 48 <= len(body))
    return title, version, body[0x9c4:0x9c4+count*48]


def package(path):
    require(path.suffix.lower() == ".cia" and path.is_file() and not path.is_symlink())
    size = path.stat().st_size
    with path.open("rb") as f:
        header = f.read(0x2020)
        require(len(header) == 0x2020)
        head, _, _, cert, ticket, tmd, meta, content = struct.unpack_from("<IHHIIIIQ", header)
        align = lambda n: (n + 63) & ~63
        start = align(head) + align(cert) + align(ticket)
        end = start + align(tmd) + content
        require(head == len(header) and cert and ticket and 0 < tmd <= 4*1024*1024 and content)
        require((align(end)+meta if meta else end) <= size)
        f.seek(start)
        title, version, chunks = record(f.read(tmd))
        kind = {"00040000": "game", "0004000e": "update", "0004008c": "dlc"}.get(title[:8])
        require(kind, "unsupported")
        encrypted = False
        total = 0
        seen = set()
        for off in range(0, len(chunks), 48):
            index, flags, length = struct.unpack_from(">HHQ", chunks, off+4)
            require(index not in seen)
            seen.add(index)
            if header[32+index//8] & (128 >> (index % 8)):
                total += length
                encrypted |= bool(flags & 1)
        require(total == content)
        return title, version, kind, content, encrypted


def installed(title):
    result = []
    for group in ("00040000", "0004000e", "0004008c"):
        folder = checked(titles()/group/title[8:]/"content")
        versions = []
        for f in folder.glob("*.tmd"):
            try:
                if checked(f).is_file() and f.stat().st_size <= 4194304:
                    tid, version, _ = record(f.read_bytes())
                    if tid == group+title[8:]:
                        versions.append(version)
            except (ValueError, OSError):
                continue
        result.append(str(max(versions)) if versions else "-")
    return result


# Keep the helper's two encryption checks distinct all the way to the review screen.
CIA_ERRORS = {5: "encrypted_tmd", 6: "encrypted_ncch", 7: "unsupported",
              8: "space", 9: "busy"}


def describe(path, install=False, expected=""):
    tid, version, kind, needed, encrypted = package(path)
    free = shutil.disk_usage(ROOT).free
    status = ("encrypted_tmd" if encrypted else "space" if free < needed+32*1024**2
              else "missing" if not INSTALLER.is_file() or not os.access(INSTALLER, os.X_OK)
              else "ready")
    if status == "ready":
        # Let the matching core check every NCCH, ticket and filesystem allocation.
        try:
            child = subprocess.run([str(INSTALLER), "inspect", str(path)],
                                   stdout=subprocess.PIPE, text=True, timeout=30)
        except subprocess.TimeoutExpired:
            raise ValueError("busy")
        info = json.loads(child.stdout)
        status = CIA_ERRORS.get(child.returncode, "invalid" if child.returncode else "ready")
        if status == "ready":
            require(info.get("status")==0 and info.get("title_id")==tid and
                    info.get("version")==version and info.get("kind")==kind and
                    info.get("bytes")==needed, "changed")
            if kind == "dlc" and not info.get("ticket"):
                status = "unsupported"
            needed, free = int(info["needed"]), int(info["free"])
            if not needed:
                status = "busy"
            elif free < needed:
                status = "space"
    if not install:
        emit("cia", tid, version, kind, needed, free, status, *installed(tid))
        return
    require(status == "ready", status)
    require(expected == f"{tid}-{version}-{needed}")
    # The core must validate all content, perform a transactional install and return
    # zero only after committing. No shell or command from a package is executed.
    with subprocess.Popen([str(INSTALLER), "install", str(path)], stdout=subprocess.PIPE,
                          text=True, errors="replace") as child:
        for line in child.stdout:
            if re.fullmatch(r"progress \d{1,3}\s*", line):
                emit("progress", min(100, int(line.split()[1])))
    require(child.returncode == 0, CIA_ERRORS.get(child.returncode, "hash" if child.returncode == 11 else "install"))
    if kind == "game":
        # An optional display name. An installation remains usable if this write fails.
        try:
            label = checked(ROOT/"installed"/(tid[8:]+".name"))
            label.parent.mkdir(exist_ok=True)
            label.write_text(" ".join(path.stem.split())[:100], encoding="utf8")
        except OSError:
            pass
    emit("installed")


CONTENT_GROUPS = {"00040000":"game", "0004000e":"update", "0004008c":"dlc"}


def title_command(*args):
    save = checked(LEGACY if LEGACY.is_dir() else ROOT/"save")
    if args == ("list",) and not save.exists():
        return ""
    require(INSTALLER.is_file(), "missing")
    try:
        child = subprocess.run([str(INSTALLER), *args], stdout=subprocess.PIPE,
                               encoding="utf8", errors="replace", env=dict(os.environ, PEEL_SAVE=str(save)),
                               timeout=30 if args == ("list",) else None)
    except subprocess.TimeoutExpired:
        raise ValueError("busy")
    require(child.returncode == 0, "busy" if child.returncode == 9 else "storage")
    return child.stdout


def content_rows():
    rows = []
    for line in title_command("list").splitlines():
        item = json.loads(line)
        tid = item["title_id"].lower()
        group, low = tid[:8], tid[8:]
        if group not in CONTENT_GROUPS:
            continue
        require(re.fullmatch("[0-9a-f]{16}", tid) and CONTENT_GROUPS[group] == item["kind"])
        folder = checked(titles()/group/low/"content")
        # Invalidate a stale selection even on a same-version reinstall.
        stamp = folder.stat()
        token = hashlib.sha256(f"{line}:{stamp.st_ino}:{stamp.st_mtime_ns}".encode()).hexdigest()
        name = item.get("name") or ""
        if not name:
            label = checked(ROOT/"installed"/(low+".name"))
            if label.is_file() and label.stat().st_size <= 1024:
                name = label.read_text(encoding="utf8", errors="replace")
        rows.append((tid, item["kind"], int(item["version"]), int(item["bytes"]), token,
                     " ".join(name.split())[:100] or tid))
    return sorted(rows, key=lambda r: (r[0][8:], r[0][:8]))


def manage_content(op, tid, offset, expected):
    rows = content_rows()
    if op == "contents":
        require(offset >= 0 and offset % 4 == 0)
        offset = min(offset, max(0, (len(rows)-1)//4*4))
        emit("contents", len(rows), offset)
        for row in rows[offset:offset+4]:
            emit(*row)
        return
    require(any(row[0] == tid and row[4] == expected for row in rows), "changed")
    title_command("remove", tid)
    emit("installed")  # Rescan, including after the last base game disappears.


def file_hash(f):
    h = hashlib.sha256()
    with f.open("rb") as inp:
        for chunk in iter(lambda: inp.read(262144), b""):
            h.update(chunk)
    return h.hexdigest()


def flush(path):
    with path.open("rb") as stream:
        os.fsync(stream.fileno())


def digest(folder, sync=False):
    hashes = {}
    for f in sorted(folder.rglob("*")):
        require(not f.is_symlink())
        if f.is_dir():
            continue
        require(f.is_file())
        if sync:
            flush(f)
        hashes[f.relative_to(folder).as_posix()] = file_hash(f)
    require(hashes, "empty")
    return hashes


def save_target(tid, key, slot):
    if slot == 0:
        require(re.fullmatch(r"00040000[0-9a-f]{8}", tid), "unsupported")
        return checked(titles()/tid[:8]/tid[8:]/"data"), ROOT/"vault"/tid, True
    require(1 <= slot <= 5 and re.fullmatch(r"[0-9a-f]{16}", key))
    base = ROOT/"states/r24u"
    if slot > 1:
        base /= "slot"+str(slot)
    return checked(base/(key+".ps1")), ROOT/"vault"/key/str(slot), False


SD2_INDEX = Path("/run/banana/sd2/roms")
ARCHIVE = re.compile(r"\d{8}-\d{6}-[a-z0-9_]+")


def card_root():
    path = Path(SD2_INDEX.read_text().strip())
    require(path.is_absolute() and path.is_dir(), "missing")
    primary = ROOT.parent/"roms"
    require(not primary.exists() or not path.samefile(primary), "missing")
    return path.resolve(strict=True)


def card_vault(vault):
    return checked(card_root()/"peel-backups"/vault.relative_to(ROOT/"vault"))


def archives(vault, external=False):
    base = card_vault(vault) if external else vault
    items = []
    for sub in ([""] if external else ["", "auto"]):
        folder = checked(base/sub)
        if not folder.is_dir():
            continue
        for f in folder.iterdir():
            if (ARCHIVE.fullmatch(f.name) and not f.is_symlink() and f.is_dir()
                    and (f/"sha256.json").is_file() and (f/"files").is_dir()):
                items.append(f)
    return sorted(items, key=lambda p: (p.name[:15], p.stat().st_mtime_ns, p.name), reverse=True)


def verified_archive(folder, vault, live, regular, external=False):
    checked(folder)
    data = checked(folder/"files")
    require(data.is_dir())
    if external:
        require(checked(folder/"owner").read_text() == vault.relative_to(ROOT/"vault").as_posix())
    manifest = checked(folder/"sha256.json")
    require(manifest.stat().st_size < 8*1024*1024)
    checks = json.loads(manifest.read_text())
    require(digest(data) == checks, "hash")
    if regular:
        require((data/"00000001").is_dir())
    else:
        require(live.name in checks and set(checks) <= {live.name, live.name+".thumb"})
    return checks


def transfer(folder, dest, vault, live, regular, importing):
    hashes = verified_archive(folder, vault, live, regular, importing)
    if importing:
        dest.mkdir(parents=True, exist_ok=True)
    else:
        # Never recreate BananaOS's ROM root if the card disappears mid-copy.
        root = folder_path = card_root()
        for part in dest.relative_to(root).parts:
            folder_path = checked(folder_path/part)
            folder_path.mkdir(exist_ok=True)
    require(shutil.disk_usage(dest).free > sum((folder/"files"/n).stat().st_size for n in hashes), "space")
    with tempfile.TemporaryDirectory(dir=dest) as tmp:
        staged = Path(tmp)/"copy"
        shutil.copytree(folder/"files", staged/"files", symlinks=True)
        (staged/"sha256.json").write_text(json.dumps(hashes))
        (staged/"owner").write_text(vault.relative_to(ROOT/"vault").as_posix())
        for f in ("sha256.json", "owner"):
            flush(staged/f)
        require(digest(staged/"files", sync=True) == hashes, "hash")
        require(card_vault(vault) == (folder.parent if importing else dest), "changed")
        target = checked(dest/(folder.name[:16]+os.urandom(6).hex()))
        require(not target.exists())
        staged.rename(target)


def save_action(action, tid, key, slot, selection="", source=""):
    live, vault, regular = save_target(tid.lower(), key, slot)
    checked(vault)
    pointer = checked(vault/"latest")
    thumb = checked(Path(str(live)+".thumb"))
    active = live.is_dir() if regular else live.is_file()
    if action == "status":
        stamp = pointer.read_text().strip() if pointer.is_file() else ""
        emit("save", int(active), stamp[:15] if re.fullmatch(r"\d{8}-\d{6}-[a-z0-9_]+", stamp) else "-")
        return
    auto = checked(vault/"auto")
    flag = checked(vault/"auto.enabled")
    if action == "auto-toggle":
        require(regular)
        vault.mkdir(exist_ok=True, parents=True)
        if flag.is_file():
            flag.unlink()
        else:
            flag.touch(exist_ok=False)
        emit("ok")
        return
    if action == "auto-save" and not (regular and active and flag.is_file()):
        return
    chosen = None
    if action in ("history", "copy-backup", "restore-selected"):
        require(source in ("1", "2"))
        external = source == "2"
        items = archives(vault, external)
        if action == "history":
            index = int(selection) % len(items) if items else 0
            stamp, size, kind = "-", 0, "-"
            if items:
                f = items[index]
                stamp = f.name
                kind = "auto" if f.parent == auto else "manual"
                size = sum(p.stat().st_size for p in checked(f/"files").rglob("*")
                           if not p.is_symlink() and p.is_file())
            emit("history", len(items), index, stamp, size, kind, int(regular and flag.is_file()))
            return
        matches = [f for f in items if f.name == selection]
        require(len(matches) == 1, "changed")
        chosen = matches[0]
        if action == "copy-backup":
            transfer(chosen, vault if external else card_vault(vault), vault, live, regular, external)
            emit("ok")
            return
        require(not external)
        action = "restore"
    require(action in ("backup", "restore", "remove", "auto-save"))
    vault.mkdir(exist_ok=True, parents=True)
    def snapshot(target=vault):
        require(active, "empty")
        folder = Path(tempfile.mkdtemp(prefix=time.strftime("%Y%m%d-%H%M%S-"), dir=target))
        try:
            data = folder/"files"
            if regular:
                require((live/"00000001").is_dir())
                expected = digest(live)
                shutil.copytree(live, data, symlinks=True)
            else:
                expected = {}
                data.mkdir()
                for src in (live, thumb):
                    if src.is_file():
                        expected[src.name] = file_hash(src)
                        shutil.copy2(src, data/src.name)
                        require((data/src.name).stat().st_size == src.stat().st_size)
            checks = digest(data, sync=True)
            require(checks == expected)
            (folder/"sha256.json").write_text(json.dumps(checks))
            flush(folder/"sha256.json")
            return folder
        except Exception:
            shutil.rmtree(folder, ignore_errors=True)
            raise
    if action == "auto-save":
        auto.mkdir(exist_ok=True)
        previous = [f for f in archives(vault) if f.parent == auto]
        if previous:
            try:
                if verified_archive(previous[0], vault, live, regular) == digest(live):
                    return
            except (OSError, ValueError):
                pass
        current = snapshot(auto)
        verified_archive(current, vault, live, regular)
        for old in previous[2:]:
            shutil.rmtree(checked(old))
        return
    if action in ("backup", "remove"):
        folder = snapshot()
        temp = checked(vault/"latest.tmp")
        temp.write_text(folder.name)
        flush(temp)
        temp.replace(pointer)
        if action == "remove":
            # Move aside before removing, after the recovery copy has been verified.
            if regular:
                live.rename(folder/"original")
                shutil.rmtree(folder/"original", ignore_errors=True)
            else:
                live.unlink()
                thumb.unlink(missing_ok=True)
        emit("ok")
        return
    if chosen is None:
        require(pointer.is_file(), "empty")
        stamp = pointer.read_text().strip()
        require(ARCHIVE.fullmatch(stamp))
        chosen = vault/stamp
    checks = verified_archive(chosen, vault, live, regular)
    data = chosen/"files"
    if active:
        snapshot()  # Preserve the pre-restore version without changing the selected backup.
    live.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=live.parent) as tmp:
        staged = Path(tmp)/"files"
        shutil.copytree(data, staged, symlinks=True)
        require(digest(staged, sync=True) == checks)
        if regular:
            require((staged/"00000001").is_dir())
            old = vault/("previous-"+str(time.time_ns()))
            if active:
                live.rename(old)
            try:
                staged.rename(live)
            except Exception:
                if active:
                    old.rename(live)
                raise
            if active:
                shutil.rmtree(old, ignore_errors=True)
        else:
            require(live.name in checks)
            (staged/live.name).replace(live)
            thumb.unlink(missing_ok=True)
            if thumb.name in checks:
                (staged/thumb.name).replace(thumb)
    emit("ok")


def issue_summary(runtime):
    """Keep the QR small and never copy an entire report or arbitrary log fields."""
    finding = last_run_finding(runtime)
    if finding not in ("unknown", "memory", "crypto", "load", "incomplete", "state", "error",
                       "both", "audio", "gaps", "slow", "partial", "limited", "clean"):
        finding = "unknown"
    summary = {"finding": finding}
    diagnosis = runtime.get("diagnosis", {})
    totals = runtime.get("playback_totals", {})
    # Old logs have only a refresh-based hitch count. Never substitute it or
    # invent zeros for unavailable measurements.
    for key in ("holds_100ms", "audio_recoveries", "audio_dropped_ms", "audio_stretched_ms"):
        value = (diagnosis if key == "holds_100ms" else totals).get(key)
        if type(value) is int and 0 <= value < 10**10:
            summary[key] = value
    return summary


def platform(name, pattern):
    try:
        value = (Path("/etc/banana")/name).read_text().strip()
    except OSError:
        return "?"
    return value if re.fullmatch(pattern, value) else "?"


def issue_link(version, report):
    # Only values with a fixed format may enter the URL. Never forward raw lines.
    from urllib.parse import urlencode
    runtime = report.get("runtime", {})
    board = platform("board", "rgds(?:-plus)?")
    os_version = platform("version", r"\d+(?:\.\d+){1,4}")
    exit_state = ("clean" if runtime.get("clean_exit") else "incomplete") if runtime else "unknown"
    exit_state = runtime.get("termination",exit_state)
    peak = runtime.get("rss_mb")
    facts = [f"Peel {version}", f"{board} / BananaOS {os_version}", f"Last run: {exit_state}"]
    # Keep the actual exit code visible even when the frontend also logged FATAL.
    detail = runtime.get("core_exit", {})
    category, status = detail.get("category"), detail.get("status")
    if category in (2, 4, 5, 6) and type(status) is int:
        facts.append(f"Core category={int(category)} status={status}")
        diag = detail.get("load_diag")
        if category == 2 and type(diag) is int and 0 < diag <= 0xffffffff:
            facts.append(f"Load check 0x{diag:x}")
    if runtime.get("exit_code"):
        facts.append(f"Exit {runtime['exit_code']}")
    if detail.get("reason"):
        facts.append(detail["reason"])
    if runtime.get("native_fault"):
        fault=runtime["native_fault"]
        facts.append(f"SIGSEGV {fault['module']}+{fault['offset']}")
    if runtime.get("health") and exit_state!="clean":
        last=runtime["health"][-1]
        facts.append(f"Last RSS {last['rss_mb']} MB")
    if runtime.get("ff_comparison"):
        pair=runtime["ff_comparison"][-1]
        if pair["before_pct"] is not None and pair["during_pct"] is not None:
            facts.append(f"Speed {pair['before_pct']}% to {pair['during_pct']}%")
    if peak is not None:
        facts.append(f"Peak RSS: {peak} MB")
    if runtime.get("states"):
        event = runtime["states"][-1]
        facts.append(f"State {event['op']} ({event['result']}): {event['before']} to {event['after']} KiB")
    if runtime.get("ff_sessions"):
        ff = runtime["ff_sessions"][-1]
        limit = "Unlimited" if ff["cap"]=="unlimited" else ff["cap"]+"x"
        facts.append(f"Fast-forward {limit} ({ff['end']})")
        if "elapsed" in ff:
            facts.append(f"Last reading {ff['elapsed']:.1f}s")
        if "peak_ms" in ff:
            facts.append(f"Longest core frame {ff['peak_ms']:.1f} ms")
    body = "Game:\nWhat happened:\nSteps:\n\n" + "\n".join(facts)
    summary = json.dumps(issue_summary(runtime), separators=(",", ":"))
    body += "\n\n```json\n" + summary + "\n```"
    return "https://github.com/ievy3/Peel-3DS/issues/new?" + urlencode({
        "title":"[Peel "+version+"] ", "body":body
    })


SHARE_REPO = "https://github.com/ievy3/Peel-3DS-Settings/issues/new?"
# The frontend sends choice values from its own option table. Accept only
# known keys and plain values so a damaged profile cannot reach the link.
SHARE_SETTING = re.compile(r"(?:peel|PEEL|AZAHAR)_[A-Za-z0-9_]{1,40}|mods")
SHARE_VALUE = re.compile(r"[A-Za-z0-9][A-Za-z0-9 ._:-]{0,39}")
SHARE_RESULTS = ("play_seconds", "speed_pct", "fps_avg", "longest_pause_ms",
                 "held_ms_per_min", "shader_wait_pct")


def share_card(version, title, lines):
    """Build a settings card from frontend values. Never read names or paths."""
    require(re.fullmatch(r"[0-9A-F]{16}", title) and int(title, 16))
    settings, results = [], []
    rows = lines.split("\n") if lines else []
    require(len(rows) <= 64)
    for row in rows:
        kind, sep, rest = row.partition(".")
        key, eq, value = rest.partition("=")
        require(sep and eq)
        if kind == "s":
            require(SHARE_SETTING.fullmatch(key) and SHARE_VALUE.fullmatch(value) and value == value.strip())
            settings.append(key+"="+value)
        elif kind == "r":
            require(key in SHARE_RESULTS and re.fullmatch(r"\d{1,6}(?:\.\d)?", value))
            results.append(key+"="+value)
        else:
            raise ValueError("invalid")
    require(len(set(k.split("=")[0] for k in settings)) == len(settings))
    require(len(set(k.split("=")[0] for k in results)) == len(results))
    board = platform("board", "rgds(?:-plus)?")
    os_version = platform("version", r"\d+(?:\.\d+){1,4}")
    device = {"rgds-plus": "RG DS Plus", "rgds": "RG DS"}.get(board, "?")
    card = ["# Peel settings card v1", "format=1", "", "[game]", "title_id="+title, "",
            "[env]", "peel="+version, "os=BananaOS "+os_version, "device="+device, "",
            "[settings]", *(settings or ["# Peel defaults"]), "",
            "[result]", *(results or ["# No clean run with these settings"])]
    return "\n".join(card)+"\n"


def share_template(language):
    language = language.lower()
    if language.startswith("ko"):
        return "share-settings-ko.yml"
    if language.startswith("zh"):
        return "share-settings-zh-cn.yml"
    return "share-settings.yml"


def share_link(version, title, card, language="en"):
    from urllib.parse import urlencode
    return SHARE_REPO + urlencode({
        "template": share_template(language), "title": "[Settings] "+title,
        "title_id": title, "versions": "Peel "+version+", BananaOS "+platform("version", r"\d+(?:\.\d+){1,4}"),
        "card": card,
    })


def share_settings(title, lines, language="en"):
    version = Path("VERSION").read_text().strip()
    require(re.fullmatch(r"[\w.+-]{1,32}", version))
    card = share_card(version, title, lines)
    out = checked(ROOT/"shared")
    out.mkdir(exist_ok=True)
    with tempfile.NamedTemporaryFile(mode="w", prefix=time.strftime("%Y%m%d-%H%M%S-")+title+"-",
                                     suffix=".peel.txt", dir=out, delete=False) as f:
        f.write(card)
    bits = ""
    try:
        url = share_link(version, title, card, language)
        Path(f.name[:-len(".peel.txt")]+".link.txt").write_text(url+"\n")
        bits = qr_bits(url)
    except (OSError, ImportError, ValueError):
        pass  # The local card still succeeded.
    emit("shared", Path(f.name).name, bits or "0 -")


SITE_INDEX = "https://ievy3.github.io/Peel-3DS-Settings/data/index.json"
# Shared by every game in peel-gles.cfg, so a per-game recommendation never sets them.
SHARE_GLOBAL = ("PEEL_GL_REACHABLE_VS", "PEEL_GL_VERTEX_W", "PEEL_BOTTOM_SCALE",
                "PEEL_GL_BOTTOM_REUSE", "PEEL_GL_METRICS")


def fetch_index(limit=4*1024*1024):
    """Download the site's index with curl's CA checks. Nothing about the device is sent."""
    cmd = ["curl", "-q", "-fsSL", "--proto", "=https", "--proto-redir", "=https", "--max-redirs", "3",
           "--connect-timeout", "6", "--max-time", "20", "--max-filesize", str(limit),
           "-A", "Peel-3DS", SITE_INDEX]
    try:
        done = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=30)
    except (OSError, subprocess.TimeoutExpired):
        raise ValueError("network")
    require(done.returncode == 0 and len(done.stdout) <= limit, "network")
    try:
        return json.loads(done.stdout)
    except ValueError:
        raise ValueError("invalid")


def recommendations(index, title, most=3):
    """Measured combos first, as the site sorts them. Bad entries are dropped, not fixed."""
    require(isinstance(index, dict) and index.get("format") == 1 and isinstance(index.get("games"), list))
    game = next((g for g in index["games"] if isinstance(g, dict) and g.get("id") == title), None)
    out = []
    for combo in (game or {}).get("combos", [])[:32]:
        if not isinstance(combo, dict) or not isinstance(combo.get("settings"), dict):
            continue
        pairs = sorted(combo["settings"].items())
        if len(pairs) > 24 or not all(isinstance(k, str) and isinstance(v, str) and SHARE_SETTING.fullmatch(k)
                                      and k != "mods" and k not in SHARE_GLOBAL and SHARE_VALUE.fullmatch(v)
                                      and v == v.strip() for k, v in pairs):
            continue
        def number(key, scale):
            v = combo.get(key)
            return int(round(v*scale)) if isinstance(v, (int, float)) and not isinstance(v, bool) and 0 <= v < 1e6 else -1
        count = lambda key: combo[key] if type(combo.get(key)) is int and 0 <= combo[key] < 1e6 else 0
        out.append((count("measured"), count("cards"), number("speed_pct", 10), number("longest_pause_ms", 1), pairs))
        if len(out) == most:
            break
    return out


def recommend(title):
    require(re.fullmatch(r"[0-9A-F]{16}", title) and int(title, 16))
    combos = recommendations(fetch_index(), title)
    emit("recommend", len(combos))
    for measured, cards, speed, pause, pairs in combos:
        emit("combo", measured, cards, speed, pause, len(pairs))
        for key, value in pairs:
            emit(key+"="+value)

def qr_bits(link):
    # The picker runs Python in isolated mode. Load only the packaged MIT module.
    import importlib.util
    spec = importlib.util.spec_from_file_location("qrcodegen", Path(__file__).with_name("vendor")/"qrcodegen.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    qr = mod.QrCode.encode_text(link, mod.QrCode.Ecc.MEDIUM)
    n = qr.get_size()
    return str(n)+" "+"".join("1" if qr.get_module(x,y) else "0" for y in range(n) for x in range(n))


NATIVE_MODULES = ("frontend", "core", "dynamic", "gallium", "libc", "egl", "gles")


def native_fault(ranges, pid):
    """Match only this run's stderr and executable segments. Never export a PC."""
    with Path(ranges).open("r", encoding="ascii") as source:
        rows = source.read(4096).splitlines()
    if not rows or rows[0] != str(pid) or pid <= 0:
        return
    for path in (ROOT/"standalone.log", ROOT/"save/peel-gles.log", LEGACY/"peel-gles.log"):
        if not path.is_file() or path.is_symlink():
            continue
        with checked(path).open("rb") as stream:
            stream.seek(max(0, os.fstat(stream.fileno()).st_size-256*1024))
            segment = stream.read(256*1024).decode("utf8","replace").replace("\r\n","\n").rsplit("[peel-run] pid=",1)
        if len(segment)!=2 or not segment[1].startswith(f"{pid}\n"):
            continue
        hits = re.findall(r"^Unhandled SIGSEGV at pc 0x([0-9a-fA-F]{1,16})\b",segment[1],re.M)
        if not hits:
            continue
        pc = int(hits[-1],16)
        for row in rows[1:]:
            match = re.fullmatch(r"([a-z]+) ([0-9a-f]{1,16}) ([0-9a-f]{1,16}) ([0-9a-f]{1,16})",row)
            if not match or match[1] not in NATIVE_MODULES:
                continue
            start,stop,base = [int(x,16) for x in match.groups()[1:]]
            if base <= start <= pc < stop and pc-base < 2**32:
                emit(f"[fault] module={match[1]} offset=0x{pc-base:x}")
                return


# The frontend logs one row per completed segment, plus totals at shutdown.
# Only under and adrop in a segment carry over from earlier segments.
_PLAYBACK_SEGMENT = re.compile(
    r"seg +(?P<end_frame>[0-9]{1,10}) +emu +(?P<fps>[0-9]{1,5}\.[0-9]) fps"
    r" +shown +(?P<shown>[0-9]{1,10}) drop +(?P<dropped>[0-9]{1,10})"
    r" dupe +(?P<dupes>[0-9]{1,10}) missvbl +[0-9]{1,10} flips +[0-9]{1,10}"
    r" +run avg +[0-9]{1,8}\.[0-9]{2} max +(?P<max_run_ms>[0-9]{1,8}\.[0-9]) ms"
    r" +over +[0-9]{1,10}/(?P<frames>[0-9]{1,10}) +maincpu +[0-9]{1,6}\.[0-9]%"
    r" +commit [0-9]{1,8}\.[0-9]{3} ms +rss [0-9]{1,6} MB"
    r" +under (?P<audio_recoveries_total>[0-9]{1,10}) adrop (?P<audio_dropped_ms_total>[0-9]{1,10})"
    r" resync [0-9]{1,10} +lat -?[0-9]{1,9}\.[0-9] +botphase -?[0-9]{1,9}\.[0-9]"
    r" +over33 (?P<slow_frames>[0-9]{1,10}) hitch (?P<hitches>[0-9]{1,10})"
    r" maxgap [0-9]{1,10} +stretch (?P<audio_stretched_ms>[0-9]{1,10}) ms"
)
_PLAYBACK_TOTALS = re.compile(
    r"종료 요청\. 프레임 (?P<frames>[0-9]{1,10}), 보여 준 것 (?P<shown>[0-9]{1,10}), "
    r"버린 것 (?P<dropped>[0-9]{1,10}), 코어가 안 낸 것 (?P<dupes>[0-9]{1,10}), "
    r"놓친 주사 [0-9]{1,10}, 50ms 넘게 멈춘 화면 (?P<hitches>[0-9]{1,10}), "
    r"33ms 넘긴 프레임 (?P<slow_frames>[0-9]{1,10}), 소리 끊김 (?P<audio_recoveries>[0-9]{1,10}), "
    r"늘여 붙인 소리 (?P<audio_stretched_ms>[0-9]{1,10}) ms, 버린 소리 (?P<audio_dropped_ms>[0-9]{1,10}) ms"
)


def runtime_samples(text):
    health=[]
    segments=[]
    totals=None
    diagnosis=None
    sticks={}
    inputs=None
    priority_used=False
    policy=None
    # Collapse repeated directions, discarding ordering and timestamps of inputs.
    fast_compare=[]
    normal=None
    for line in text.splitlines():
        line=re.sub(r"^\[peel +[\d.]+\] ","",line)
        if line.startswith("seg "):
            seg=_PLAYBACK_SEGMENT.fullmatch(line)
            if seg:
                segments.append({k:float(v) if "." in v else int(v) for k,v in seg.groupdict().items()})
                if len(segments)>10: segments.pop(0)
            continue
        if line.startswith("Diagnosis v1 "):
            reading=re.fullmatch(r"Diagnosis v1 result=(both|audio|gaps|slow|partial|limited|clean) holds_100ms=([0-9]{1,10})",line)
            if reading:
                diagnosis={"finding":reading[1],"holds_100ms":int(reading[2])}
            continue
        if line.startswith("종료 요청. "):
            summary=_PLAYBACK_TOTALS.fullmatch(line)
            if summary:
                totals={k:int(v) for k,v in summary.groupdict().items()}
            continue
        h=re.fullmatch(r"Health fast=([01]) fps=(\d{1,4}\.\d) speed=(\d{1,5}\.\d) cpu=(-?\d{1,3}) gpu=(-?\d{1,3}) rss=(\d{1,5}) free=(-?\d{1,5})",line)
        if h:
            fast=h[1]=="1"
            item=dict(fast=fast,fps=float(h[2]),speed_pct=float(h[3]))
            for name,value in zip(("cpu_c","gpu_c","rss_mb","available_mb"),h.groups()[3:]):
                item[name]=int(value) if int(value)>=0 else None
            health.append(item)
            if not fast:
                normal=item["speed_pct"]
            elif fast_compare:
                fast_compare[-1]["during_pct"]=item["speed_pct"]
            continue
        if line.startswith("FF start "):
            fast_compare.append({"before_pct":normal,"during_pct":None})
            normal=None
        if line.startswith("Stick policy "):
            match=re.fullmatch(r"Stick policy zone=(\d{1,2}) right=(off|unavailable|pointer|c_stick|both)",line)
            if match and int(match[1]) in range(0,36,5):
                policy={"deadzone_pct":int(match[1]),"right_mode":match[2]}
        if line=="Stick priority builtin_left": priority_used=True
        if line.startswith("Stick inputs "):
            match=re.fullmatch(r"Stick inputs left=([0-4]) calibrated=([01])",line)
            if match:
                inputs={"left_sources":int(match[1]),"builtin_calibrated":match[2]=="1"}
        if line.startswith("Axes "):
            parts=line.split()
            if len(parts)!=10 or not all(re.fullmatch(r"-?\d{1,5}",x) for x in parts[1:]):
                continue
            side,direction,route,*v=map(int,parts[1:])
            if side not in (0,1) or direction not in range(8) or route not in range(16,20) or max(map(abs,v))>32767:
                continue
            directions=("left","right","up","down","up_left","up_right","down_left","down_right")
            key=("left","right")[side]+"."+directions[direction]
            sticks[key]={"target":("circle_pad","dpad","off","c_stick")[route-16],
                         "uncalibrated":v[:2],"calibrated":v[2:4],"mapped":v[4:]}
    info={}
    if segments: info["playback_segments"]=segments
    if totals: info["playback_totals"]=totals
    if diagnosis: info["diagnosis"]=diagnosis
    if health: info["health"]=health[-10:]
    trim=re.findall(r"^\[menu-trim\] status=(off|unsupported_board|unsupported_os|missing_helper|no_menu|requested)$",text,re.M)
    if trim: info["menu_trim"]=trim[-1]
    guard=re.findall(r"^\[memory-guard\] available_kib=(\d{1,9}) swap_free_kib=(\d{1,9})$",text,re.M)
    if guard and re.search(r"^\[launcher\] exit=\d{1,3} memory_guard=1$",text,re.M):
        info["memory_at_guard"]=dict(zip(("available_kib","swap_free_kib"),map(int,guard[-1])))
    if policy:
        info["stick_policy"]=policy
        for key,sample in sticks.items():
            if key.startswith("right.") and sample["target"]=="c_stick":
                sample["target"]=policy["right_mode"]
    if sticks and inputs:
        if inputs["left_sources"] > 1 and priority_used:
            inputs["builtin_priority_used"] = True
        info["stick_inputs"]=inputs
    if sticks: info["stick_axes"]=dict(sorted(sticks.items()))
    if fast_compare and health: info["ff_comparison"]=fast_compare[-12:]
    return info


def session_summary(text):
    """Use only bounded counters. Missing end markers alone cannot establish a freeze."""
    clean = bool(re.search(r"^(?:\[peel +[\d.]+\] )?clean exit\s*$", text, re.M))
    exits = re.findall(r"^\[launcher\] exit=(\d{1,3}) memory_guard=([01])$", text, re.M)
    status, guard = (int(exits[-1][0]), exits[-1][1] == "1") if exits else (None, False)
    if guard:
        end = "memory_guard"
    elif status == 75 and "Quick save result=" in text:
        end = "quick_save_failed"
    elif "State restore interrupted, stopping core" in text or "Quick restore rejected" in text:
        end = "restore_failed"
    elif re.search(r"^\[peel\] FATAL:", text, re.M):
        end = "frontend_fatal"
    elif status:
        end = "nonzero_exit"
    else:
        end = "clean" if clean else "missing_end"
    records = re.findall(r"^\[core-exit\] phase=(\d+) category=(\d+) status=(-?\d+) events=(\d+)$",text,re.M)
    detail = dict(zip(("phase","category","status","events"),map(int,records[-1]))) if records else {}
    if detail.get("category")==2:
        checks=re.findall(r"^\[load-check\] stage=([1-8]) plain=([01]) errno=(\d{1,3})$",text,re.M)
        if checks:
            stage,plain,err=map(int,checks[-1])
            detail["load_diag"]=stage | (plain<<8) | (err<<16)
            detail["load_stage"]=("none","open","short","unknown_format","partition","crypto_flag",
                                  "header_ok","compressed","read")[stage]
            if stage==5:
                detail["plain_content_hint"]=bool(plain)
            if stage in (1,8) and 0<err<=255:
                detail["errno"]=err
            if not guard and end=="frontend_fatal":
                end="load_failed"
    if detail and not guard and end not in ("restore_failed", "frontend_fatal"):
        end = {2:"load_failed",4:"guest_exception",5:"core_fatal",6:"core_assert"}.get(detail["category"],end)
    extra=runtime_samples(text)
    if not guard and status==139:
        if end=="nonzero_exit":
            end="segfault"
        faults=re.findall(r"^\[fault\] module=([a-z]+) offset=(0x[0-9a-f]{1,8})$",text,re.M)
        if faults and faults[-1][0] in NATIVE_MODULES:
            extra["native_fault"]=dict(zip(("module","offset"),faults[-1]))
    if detail.get("category")==2 and detail.get("status")==5:
        detail["reason"]="encryption_flag_mismatch" if detail.get("plain_content_hint") else "encryption_reported"
        if not guard and end=="frontend_fatal":
            end="load_failed"
    sessions = []
    for line in text.splitlines():
        m = re.match(r"^(?:\[peel +[\d.]+\] )?FF (start|sample|stop|exit) cap=(1\.5|2|3|4|unlimited) ", line)
        if not m:
            continue
        action, cap = m.groups()
        if action == "start" or not sessions or sessions[-1]["end"] != "missing_stop":
            sessions.append({"cap": cap, "end": "missing_stop", "start_seen": action == "start"})
        current = sessions[-1]
        current["cap"] = cap
        for key, value in re.findall(r" (frames|elapsed|peak_ms)=(\d{1,10}(?:\.\d{1,3})?)(?=\s|$)", line):
            current[key] = int(value) if key == "frames" and value.isdecimal() else float(value)
        if action in ("stop", "exit"):
            current["end"] = "stopped" if action == "stop" else "active_at_exit"
    loads = re.findall(r"Load source=(manual|continue|undo) result=(\d{1,2})\b", text)
    probe = re.findall(r"^\[input\] (sd[12] (?:readable|missing|unreadable|short))$", text, re.M)
    sizes = re.findall(r"^\[input-size\] (\d{1,16})$", text, re.M)
    return {**extra,"input_header":probe[-1] if probe else None, "input_bytes":int(sizes[-1]) if sizes and probe else None,
            "termination": end, "core_exit": detail, "exit_code": status, "clean_exit": clean,
            "ff_sessions": sessions[-12:],
            "loads": [{"source": mode, "result": int(rc)} for mode, rc in loads[-12:]]}


def capture_metrics(text):
    rss = re.findall(r"maxrss (\d{1,6}) MB", text)
    states = re.findall(r"State (load|save) result=(-?\d{1,4}) [\d.]+s RSS=(\d{1,9}) -> (\d{1,9}) KiB",text)
    fast = re.findall(r"FF sample cap=(1\.5|2|3|4|unlimited) frames=(\d{1,10}) dupes=(\d{1,10}) audio=(\d{1,14})",text)
    screens = re.findall(r"Panels top=(\d{1,10}) bottom=(\d{1,10}) inputs=(\d{1,10}) poll_us=(-?\d{1,8}) cpu=(-?\d{1,3}) gpu=(-?\d{1,3})\b",text)
    metrics = dict(zip(("top_intervals","bottom_intervals","input_samples","poll_to_flip_us","cpu_peak_c","gpu_peak_c"),
                       (int(value) if int(value)>=0 else None for value in screens[-1]))) if screens else None
    return {**session_summary(text), "panels":metrics, "rss_mb":int(rss[-1]) if rss else None,
            "fast_forward":[dict(cap=c, frames=int(f), dupes=int(d), audio=int(a)) for c,f,d,a in fast[-12:]],
            "states":[dict(op=op, result=int(rc), before=int(a), after=int(b)) for op,rc,a,b in states[-32:]]}


def retain_interrupted():
    # Keep one private tail through subsequent launches. Export only parsed metrics.
    path = checked(ROOT/"last.log")
    with path.open("rb") as stream:
        stream.seek(max(0, path.stat().st_size - 256*1024))
        data = stream.read(256*1024)
    if not data.strip() or b"[launcher] exit=" in data:
        return
    target = checked(ROOT/"last.interrupted.log")
    with tempfile.NamedTemporaryFile(dir=ROOT, delete=False) as tmp:
        tmp.write(data)
        tmp.flush()
        os.fsync(tmp.fileno())
    try:
        os.utime(tmp.name, (time.time(), path.stat().st_mtime))
        os.replace(tmp.name, target)
    finally:
        Path(tmp.name).unlink(missing_ok=True)


def last_run_finding(run):
    """Local UI only. Exit evidence takes precedence over playback symptoms."""
    end=run.get("termination")
    if not end: return "unknown"
    if end=="memory_guard": return "memory"
    if end=="load_failed":
        detail=run.get("core_exit",{})
        if detail.get("reason") in ("encryption_flag_mismatch","encryption_reported"):
            return "crypto"
        return "load"
    if end=="missing_end": return "incomplete"
    if end in ("restore_failed","quick_save_failed"): return "state"
    if end!="clean": return "error"
    # The legacy hitch counter uses display refreshes (~50 ms). Only the
    # frontend knows the actual 100 ms holds, audio and sample eligibility.
    return run.get("diagnosis",{}).get("finding","limited")


def diagnostics():
    # Only export counters and categories. Avoid paths, titles, usernames and game data.
    report = {}
    for key, name in (("runtime", "last.log"), ("previous", "last.1.log"),
                      ("interrupted", "last.interrupted.log"),
                      ("launcher", "standalone.log"), ("memory", "guard.log")):
        path = checked(ROOT/name)
        if not path.is_file():
            continue
        with path.open("rb") as stream:
            stream.seek(max(0, path.stat().st_size - 256*1024))
            text = stream.read().decode("utf8", "replace")
        report[key] = {**capture_metrics(text), "modified": int(path.stat().st_mtime),
                       "events": {s:text.lower().count(s) for s in
                                  ["low memory", "error", "failed", "fatal", "out of memory", "signal"]},
                       "metrics": re.findall(r"(?:emu +[\d.]+ fps|rss +\d+ MB|under +\d+|hitch +\d+)",text)[-80:]}
    out = checked(ROOT/"diagnostics")
    out.mkdir(exist_ok=True)
    version = Path("VERSION").read_text().strip()
    require(re.fullmatch(r"[\w.+-]{1,32}", version))
    with tempfile.NamedTemporaryFile(mode="w", prefix=time.strftime("%Y%m%d-%H%M%S-"),
                                     suffix=".json", dir=out, delete=False) as f:
        json.dump({"version":version, "logs":report}, f, indent=2)
    bits = ""
    try:
        url = issue_link(version,report)
        Path(f.name).with_suffix(".txt").write_text(url+"\n")
        bits = qr_bits(url)
    except (OSError,ImportError,ValueError):
        pass  # The local export still succeeded.
    emit("exported", Path(f.name).name, bits or "0 -", last_run_finding(report.get("runtime",{})))


CHEAT_PAGE = 4
CHEAT_LIMIT = 1024 * 1024


def cheat_file(title):
    # Match the core's use_libretro_save_path and CheatEngine::LoadCheatFile.
    require(re.fullmatch(r"[0-9a-fA-F]{16}", title) and int(title, 16))
    base = LEGACY if LEGACY.is_dir() else ROOT / "save"
    return checked(base / "Azahar" / "cheats" / (title.upper() + ".txt"))


def cheat_sections(data):
    """Index named Gateway sections without reformatting codes or comments."""
    require(b"\0" not in data and not data.startswith(b"\xef\xbb\xbf"))
    lines = data.splitlines(keepends=True)
    sections = []
    for i, raw in enumerate(lines):
        line = raw.strip()
        if not line:
            continue
        if line.startswith(b"[") and line.endswith(b"]"):
            name = " ".join(line[1:-1].decode("utf-8").split())
            require(name and len(sections) < 4096)
            sections.append([i, name[:120], [], 0])
        elif line == b"*citra_enabled":
            require(sections)
            sections[-1][2].append(i)
        elif not line.startswith(b"*"):
            require(sections and re.fullmatch(rb"[0-9a-fA-F]{8} [0-9a-fA-F]{8}", line))
            sections[-1][3] += 1
    # The native loader ignores empty groups. A marker in one can spill
    # into the next group, so reject that file instead of guessing.
    require(all(count or not marks for _, _, marks, count in sections))
    return lines, [section for section in sections if section[3]]


def read_cheats(path):
    require(path.is_file() and not path.is_symlink())
    with path.open("rb") as fp:
        data = fp.read(CHEAT_LIMIT+1)
    require(len(data) <= CHEAT_LIMIT)
    return data


def save_codes(path, original, updated):
    require(len(updated) <= CHEAT_LIMIT)
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        tmp = Path(f.name)
    try:
        with tmp.open("wb") as f:
            f.write(updated)
            f.flush()
            os.fsync(f.fileno())
        if original is None:
            require(not path.exists() and not path.is_symlink(), "changed")
        else:
            require(read_cheats(path) == original, "changed")
        os.replace(tmp, path)
    finally:
        tmp.unlink(missing_ok=True)


def add_cheat(title, index, payload, expected):
    path = cheat_file(title)
    original = read_cheats(path) if path.exists() else None
    data = original or b""
    require(expected == ("-" if original is None else hashlib.sha256(data).hexdigest()), "changed")
    _, groups = cheat_sections(data)
    require(index == len(groups) and index < 4096, "changed")
    name, sep, code = payload.partition(":")
    require(sep and re.fullmatch(r"[A-Za-z0-9 _-]{1,32}", name) and name.strip())
    require(re.fullmatch(r"(?:[0-9A-Fa-f]{16}){1,128}", code))
    label = " ".join(name.split())
    require(all(g[1].casefold() != label.casefold() for g in groups), "duplicate")
    rows = [code[i:i+8]+" "+code[i+8:i+16] for i in range(0,len(code),16)]
    eol = "\r\n" if b"\r\n" in data else "\n"
    # New codes stay disabled until the user toggles them on.
    tail = eol.join(["["+label+"]", *rows, ""]).encode("ascii")
    updated = data + (eol.encode() if data and not data.endswith(b"\n") else b"") + tail
    _, parsed = cheat_sections(updated)
    require(len(parsed)==index+1 and not parsed[-1][2] and parsed[-1][3]==len(rows))
    save_codes(path, original, updated)
    cheat_action("cheats", title, index, "")


def cheat_action(op, title, index, expected):
    path = cheat_file(title)
    if op == "cheats" and not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        emit("cheats", 0, 0, 0, "-", path)
        return
    data = read_cheats(path)
    lines, groups = cheat_sections(data)
    require(0 <= index < max(1, len(groups)))
    if op != "cheats":
        require(groups and hashlib.sha256(data).hexdigest() == expected, "changed")
        disabled = set()
        for j, (start, _, marks, _) in enumerate(groups):
            if op == "cheats-off" or j == index:
                disabled.update(marks)
                if op == "cheat-toggle" and not marks:
                    eol = b"\r\n" if lines[start].endswith(b"\r\n") else b"\n"
                    lines[start] += b"*citra_enabled" + eol
        updated = b"".join(line for j, line in enumerate(lines) if j not in disabled)
        require(len(updated) <= CHEAT_LIMIT)
        if updated != data:
            save_codes(path, data, updated)
        data = updated
        _, groups = cheat_sections(data)
    offset = index // CHEAT_PAGE * CHEAT_PAGE
    emit("cheats", len(groups), sum(bool(g[2]) for g in groups), offset,
         hashlib.sha256(data).hexdigest(), path)
    for _, name, marks, count in groups[offset:offset+CHEAT_PAGE]:
        emit(int(bool(marks)), count, name)


def exit_summary(path, pid):
    # Never include the path, title ID or untrusted strings from the record.
    with Path(path).open("rb") as f:
        head = f.read(64)
    if len(head) < 32:
        return
    size, v, magic, owner, phase, category, status, count = struct.unpack_from("<6IiI", head)
    if (size >= 32 and v==1 and magic==0x584c4550 and owner==pid and
            1<=phase<=5 and category<=6):
        emit(f"[core-exit] phase={phase} category={category} status={status} events={count}")
        # r30 reuses the reserved word at byte 60. Ignore old and unknown records.
        if category==2 and size>=64 and len(head)==64:
            diag=struct.unpack_from("<I",head,60)[0]
            stage=diag&255
            if 1<=stage<=8:
                emit(f"[load-check] stage={stage} plain={(diag>>8)&1} errno={(diag>>16)&255}")


def main(args):
    if args == ["retain"]:
        retain_interrupted()
        return
    if len(args)==3 and args[0]=="native-fault":
        native_fault(args[1],int(args[2]))
        return
    if len(args)==3 and args[0]=="exit-record":
        exit_summary(args[1],int(args[2]))
        return
    op, title, key, slot, path, expected = args
    if op in ("contents", "uninstall"):
        manage_content(op, title, int(slot), expected)
    elif op == "cheat-add":
        add_cheat(title, int(slot), path, expected)
    elif op in ("cheats", "cheat-toggle", "cheats-off"):
        cheat_action(op, title, int(slot), expected)
    elif op == "opendsp":
        install_dsp()
    elif op == "export":
        diagnostics()
    elif op == "share":
        share_settings(title, path, key)
    elif op == "recommend":
        recommend(title)
    elif op in ("inspect", "install"):
        describe(Path(path), op=="install", expected)
    elif op == "titles":
        require(re.fullmatch(r"00040000[0-9a-f]{8}",title.lower()))
        emit("titles", *installed(title.lower()))
    else:
        save_action(op, title, key, int(slot), expected, path)


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (ValueError, OSError, struct.error, shutil.Error) as e:
        reason = str(e)
        emit("error", reason if reason in CIA_ERRORS.values() or reason in ("invalid","empty","install","missing","changed","hash","duplicate","network")
             else "space" if getattr(e,"errno",0)==28 else "storage")
        sys.exit(1)
