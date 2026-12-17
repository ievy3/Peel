#!/usr/bin/env python3
"""Run synthetic installer and library checks on ARM64 or under qemu-user."""
import importlib.util
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent / "cia/test"))
import cia_gen as g

app = Path(sys.argv[1]).resolve()
spec = importlib.util.spec_from_file_location("manage", app / "manage.py")
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
data = g.files()
bad = bytearray(data["dlc-full"][0])
at = g.align(0x2020) + g.align(0xa00)
bad[at:at+4] = bytes(4)
data["invalid-ticket"] = bad, {}
with tempfile.TemporaryDirectory() as tmp:
    m.ROOT = root = Path(tmp).resolve()
    m.LEGACY = root / "absent"
    (root / "save").mkdir()
    os.environ["PEEL_SAVE"] = str(root / "save")
    os.environ["PEEL_CORE"] = str(app / "runtime/azahar_libretro.so")
    m.INSTALLER = app / "runtime/peel-cia"
    if os.environ.get("QEMU"):
        runner = root / "runner"
        runner.write_text("#!/bin/sh\nexec qemu-aarch64 -L /usr/aarch64-linux-gnu " +
                          shlex.quote(str(m.INSTALLER)) + ' "$@"\n')
        runner.chmod(0o700)
        m.INSTALLER = runner

    def check(code, *args):
        p = subprocess.run([m.INSTALLER, *args], capture_output=True, timeout=45)
        assert p.returncode == code, (args, p.returncode, p.stdout[-240:], p.stderr[-240:])

    records = []
    m.emit = lambda *row: records.append(row)
    for name, code in [("encrypted-title-key", 5), ("encrypted-ncch", 6),
                       ("encrypted-ncch-second", 6), ("invalid-ticket", 7),
                       ("system", 7), ("app-v16", 0), ("bad-hash", 11),
                       ("update", 0), ("dlc-full", 0)]:
        path = root / (name + ".cia")
        path.write_bytes(data[name][0])
        if code:
            check(code, "install", path)
        if name == "system":
            try:
                m.package(path)
            except ValueError as e:
                assert str(e) == "unsupported"
            else:
                raise AssertionError(name)
        else:
            m.describe(path)
            row = records[-1]
            assert row[6] == {5:"encrypted_tmd", 6:"encrypted_ncch", 7:"unsupported"}.get(code, "ready"), row
            if code in (5, 6):
                try:
                    m.describe(path, True, f"{row[1]}-{row[2]}-{row[4]}")
                except ValueError as e:
                    assert str(e) == row[6], (name, e)
                else:
                    raise AssertionError(name)
            if code in (0, 11):
                try:
                    m.describe(path, True, f"{row[1]}-{row[2]}-{row[4]}")
                    assert code == 0 and records[-1] == ("installed",), records[-1]
                except ValueError as e:
                    assert code == 11 and str(e) == "hash", e
                assert m.installed(row[1])[0] == "16"
        print("PASS", name, code, flush=True)
    check(64, "install", "--no-verify", root/"bad-hash.cia")
    check(0, "recover")
    assert m.installed(row[1]) == ["16", "1040", "0"]
    print("PASS hash override refused, rollback, recovery, installed versions")
    records.clear()
    m.main(["contents","","","0","",""])
    assert records[0] == ("contents",3,0), records
    entries = records[1:]
    assert [e[1] for e in entries] == ["game","update","dlc"]
    tid = entries[0][0]
    saved = m.titles()/tid[:8]/tid[8:]/"data"/"save.bin"
    state = root/"states/r24u"/"slot1"
    for file in (saved, state):
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(b"keep")
    for ident, token in ((tid,"bad"), ("../",entries[0][4]), (tid,entries[1][4])):
        try:
            m.main(["uninstall",ident,"","0","",token])
        except ValueError as exc:
            assert str(exc)=="changed"
        else:
            raise AssertionError(ident)
    versions = ["16","1040","0"]
    for i, entry in enumerate(entries):
        assert m.installed(tid)==versions
        current = m.content_rows()[0]
        assert current[0] == entry[0]
        m.main(["uninstall",current[0],"","0","",current[4]])
        versions[i] = "-"
        assert m.installed(tid)==versions
        assert saved.read_bytes()==state.read_bytes()==b"keep"
        for name in ("app-v16","update","dlc-full"):
            assert (root/(name+".cia")).read_bytes()==data[name][0]
    assert not m.content_rows()
    print("PASS separate removal, stale/wrong selection refused, saves/states/CIAs preserved")
