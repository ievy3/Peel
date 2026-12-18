#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Unit tests for cheatdb.py. Run: python3 cheats/tools/test_cheatdb.py"""
import contextlib
import hashlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cheatdb as C  # noqa: E402

FIX = os.path.join(HERE, "fixtures")
MINI = os.path.join(FIX, "mini")
REAL = os.path.dirname(HERE)
TID = "0004000000123400"


def run(root, *args):
    out = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
        try:
            rc = C.main(["--root", root] + list(args))
        except SystemExit as e:
            rc = e.code
    return rc, out.getvalue()


def wtext(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(text.encode("utf-8"))


def rtext(path):
    with open(path, "rb") as f:
        return f.read().decode("utf-8")


def h16(s):
    return hashlib.sha256(s.encode("utf-8")).hexdigest()[:16]


class Tree:
    """A minimal cheats/ root in a temp folder, built from upstream text."""

    def __init__(self, tmp, files, reconcile=True):
        self.root = os.path.join(tmp, "cheats")
        r = self.root
        wtext(os.path.join(r, "LICENSE"), "Lic\n")
        wtext(os.path.join(r, "upstream", "LICENSE"), "Lic\n")
        wtext(os.path.join(r, "upstream", "README.md"), "Readme\n")
        wtext(os.path.join(r, "upstream", "CONTRIBUTORS.txt"), "A\n")
        wtext(os.path.join(r, "upstream", "SOURCE.json"), json.dumps({"commit": "2" * 40}) + "\n")
        for name, text in files.items():
            wtext(os.path.join(r, "upstream", "3ds", name), text)
        os.makedirs(os.path.join(r, "metadata"), exist_ok=True)
        shutil.copy(os.path.join(MINI, "metadata", "categories.tsv"), os.path.join(r, "metadata", "categories.tsv"))
        wtext(os.path.join(r, "metadata", "status.tsv"), C.STATUS_HEAD + "\n")
        wtext(os.path.join(r, "metadata", "attributes.tsv"), C.ATTR_HEAD + "\n")
        wtext(os.path.join(r, "disabled", "disabled.tsv"), C.DIS_HEAD + "\n")
        wtext(os.path.join(r, "metadata", "db.json"), json.dumps({"schema": 1, "db_version": "00000000.0",
                                                                  "upstream_commit": "2" * 40}) + "\n")
        self.sums()
        if reconcile:
            self.reconcile()

    def p(self, *parts):
        return os.path.join(self.root, *parts)

    def sums(self):
        up = self.p("upstream")
        files = {}
        for fn in os.listdir(os.path.join(up, "3ds")):
            with open(os.path.join(up, "3ds", fn), "rb") as f:
                files["3ds/" + fn] = f.read()
        for fn in ("LICENSE", "README.md", "CONTRIBUTORS.txt"):
            with open(os.path.join(up, fn), "rb") as f:
                files[fn] = f.read()
        wtext(os.path.join(up, "SHA256SUMS"), C.sums_text(files))

    def reconcile(self, *extra):
        rc, out = run(self.root, "reconcile", "--date", "2026-12-19", *extra)
        assert rc == 0, out
        return out

    def registry(self):
        return [l.split("\t") for l in rtext(self.p("metadata", "registry.tsv")).splitlines()[1:]]

    def ids(self, tid=TID, state="active"):
        return [r[0] for r in self.registry() if r[1] == tid and r[4] == state]

    def id_of(self, name):
        for r in self.registry():
            if r[5] == h16(name) and r[4] == "active":
                return r[0]
        raise KeyError(name)

    def diag(self):
        d = C.Diag()
        C.run_validate(self.root, d)
        return d

    def rules(self, level="ERROR"):
        return {i[3] for i in self.diag().items if i[0] == level}

    def set_upstream(self, name, text):
        wtext(self.p("upstream", "3ds", name), text)
        self.sums()


def cheat(name, *code):
    return "[%s]\n%s\n\n" % (name, "\n".join(code))


BASIC = cheat("Gold max", "00100000 0098967F") + cheat("Life lock", "10200000 000003E7") + \
    cheat("Jump boost", "00300000 3F800000")


class TmpCase(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix="cheatdb-test-")

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def tree(self, files=None, reconcile=True):
        return Tree(self.tmp, files if files is not None else {TID + ".txt": BASIC}, reconcile)


# ---------------------------------------------------------------- parsing and IDs

class ParseTest(TmpCase):
    def test_own_format_required_directives(self):
        t = self.tree()
        gid = t.id_of("Gold max")
        base = next("%s/%s" % (r[6], r[5]) for r in t.registry() if r[0] == gid)
        ov = t.p("overrides", TID + ".txt")
        wtext(ov, "[Gold max]\n*id %s\n*date 2026-12-19\n*why Fix (issue #1)\n*base %s\n00100000 0000FFFF\n" % (gid, base))
        self.assertEqual(t.rules(), set())
        for drop in ("*date", "*why", "*base"):
            text = "\n".join(l for l in rtext(ov).split("\n") if not l.startswith(drop))
            wtext(ov, text)
            self.assertIn("S4", t.rules(), drop)
            wtext(ov, "[Gold max]\n*id %s\n*date 2026-12-19\n*why Fix (issue #1)\n*base %s\n00100000 0000FFFF\n" % (gid, base))
        add = t.p("additions", TID + ".txt")
        good = "[New one]\n*id 0badc0de\n*date 2026-12-19\n*by someone\n*license GPL-3.0\n00110000 00000001\n"
        for drop in ("*by", "*license", "*date"):
            wtext(add, "\n".join(l for l in good.split("\n") if not l.startswith(drop)))
            self.assertIn("S4", t.rules(), drop)
        wtext(add, good.replace("GPL-3.0", "MIT"))
        self.assertIn("M2", t.rules())
        wtext(add, good.replace("*id 0badc0de\n", ""))
        self.assertIn("S4", t.rules())  # build refuses an addition without *id
        rc, out = run(t.root, "mint")
        self.assertEqual(rc, 0, out)
        text = rtext(add)
        self.assertRegex(text, r"^\[New one\]\n\*id [0-9a-f]{8}\n")
        self.assertEqual(t.rules(), set())
        reg = [r for r in t.registry() if r[2] == "a"]
        self.assertEqual(len(reg), 1)
        self.assertEqual(reg[0][7], "pending")

    def test_rebase_keeps_maintainer_comments(self):
        t = self.tree()
        gid, lid = t.id_of("Gold max"), t.id_of("Life lock")
        base = {r[0]: "%s/%s" % (r[6], r[5]) for r in t.registry()}
        note = "# Prepared fix for %s, not yet confirmed" % lid
        ov = t.p("overrides", TID + ".txt")
        wtext(ov, "[Gold max]\n*id %s\n*date 2026-12-19\n*why x\n*base %s\n# upstream copy:\n# [Gold max]\n"
                  "# 00100000 0098967F\n00100000 0000FFFF\n\n%s\n[Life lock]\n*id %s\n*date 2026-12-19\n*why x\n"
                  "*base %s\n10200000 00000001\n" % (gid, "0" * 16 + "/" + "0" * 16, note, lid, base[lid]))
        rc, out = run(t.root, "rebase", gid)
        self.assertEqual(rc, 0, out)
        text = rtext(ov)
        self.assertIn("*base %s\n# upstream copy:\n# [Gold max]\n# 00100000 0098967F\n00100000 0000FFFF\n\n%s\n[Life lock]\n" % (base[gid], note), text)
        self.assertEqual(text.count("# upstream copy:"), 1)
        self.assertEqual(t.rules(), set())

    def test_mint_deterministic_and_salt(self):
        a = C.mint_id(TID, "Name", "00000000 00000001", set())
        self.assertEqual(a, C.mint_id(TID, "Name", "00000000 00000001", set()))
        b = C.mint_id(TID, "Name", "00000000 00000001", {a})
        self.assertNotEqual(a, b)
        exp = hashlib.sha256(("peel-cheat-id/1\0%s\0Name\00000000000 00000001\0%d" % (TID, 1)).encode()).hexdigest()[:8]
        self.assertEqual(b, exp)
        t1 = self.tree()
        ids1 = sorted(r[0] for r in t1.registry())
        shutil.rmtree(self.tmp)
        os.makedirs(self.tmp)
        t2 = self.tree()
        self.assertEqual(ids1, sorted(r[0] for r in t2.registry()))

    def test_ids_unique_globally(self):
        t = self.tree({TID + ".txt": BASIC, "0004000000123500.txt": BASIC})
        ids = [r[0] for r in t.registry()]
        self.assertEqual(len(ids), 6)
        self.assertEqual(len(set(ids)), 6)

    def test_norm(self):
        self.assertEqual(C.norm_name("  A\t　 b  "), "A b")
        self.assertEqual(C.norm_name("é"), "é")
        self.assertEqual(C.norm_body([" 0010abcd 000000ff "]), "0010ABCD 000000FF")


# ---------------------------------------------------------------- reconcile

class ReconcileTest(TmpCase):
    def refresh(self, t, text, name=TID + ".txt"):
        prev = os.path.join(self.tmp, "prev")
        shutil.rmtree(prev, ignore_errors=True)
        shutil.copytree(t.p("upstream"), prev)
        t.set_upstream(name, text)
        return t.reconcile("--prev", prev)

    def status(self, t, cid, st):
        rows = [l.split("\t") for l in rtext(t.p("metadata", "status.tsv")).splitlines()[1:]]
        rows = [r for r in rows if r[0] != cid] + [[cid, st, "2026-12-19", "#5", "x"]]
        rows.sort()
        wtext(t.p("metadata", "status.tsv"), C.STATUS_HEAD + "\n" + "".join("\t".join(r) + "\n" for r in rows))

    def status_of(self, t, cid):
        for l in rtext(t.p("metadata", "status.tsv")).splitlines()[1:]:
            r = l.split("\t")
            if r[0] == cid:
                return r[1]
        return "Unverified"

    def test_reorder_keeps_ids(self):
        t = self.tree()
        before = {n: t.id_of(n) for n in ("Gold max", "Life lock", "Jump boost")}
        parts = BASIC.split("\n\n")
        self.refresh(t, "\n\n".join([parts[2], parts[0], parts[1]]) + "\n\n")
        self.assertEqual(before, {n: t.id_of(n) for n in before})
        self.assertEqual(t.ids(state="retired"), [])

    def test_rename_keeps_id_and_status(self):
        t = self.tree()
        gid = t.id_of("Gold max")
        self.status(t, gid, "Verified")
        self.refresh(t, BASIC.replace("Gold max", "Gold maximum"))
        self.assertEqual(t.id_of("Gold maximum"), gid)
        self.assertEqual(self.status_of(t, gid), "Verified")

    def test_code_fix_keeps_id_resets_status(self):
        t = self.tree()
        gid = t.id_of("Gold max")
        self.status(t, gid, "Verified")
        self.refresh(t, BASIC.replace("00100000 0098967F", "00100004 0098967F"))
        self.assertEqual(t.id_of("Gold max"), gid)
        self.assertEqual(self.status_of(t, gid), "Unverified")
        row = next(r for r in t.registry() if r[0] == gid)
        self.assertEqual(row[6], h16("00100004 0098967F"))

    def test_rename_and_fix_mints_new(self):
        t = self.tree()
        gid = t.id_of("Gold max")
        self.refresh(t, BASIC.replace("Gold max", "Gold maximum").replace("00100000 0098967F", "00100004 0098967F"))
        self.assertNotEqual(t.id_of("Gold maximum"), gid)
        self.assertIn(gid, t.ids(state="retired"))

    def release_rows(self, t):
        rows = [[x if x != "pending" else "20261219.1" for x in r] for r in t.registry()]
        C.write_registry(t.root, rows)

    def test_removal_retires_and_never_reuses(self):
        t = self.tree()
        gid = t.id_of("Gold max")
        self.refresh(t, BASIC.replace(cheat("Gold max", "00100000 0098967F"), ""))
        row = next(r for r in t.registry() if r[0] == gid)
        self.assertEqual((row[4], row[8]), ("retired", "pending"))
        self.release_rows(t)
        self.refresh(t, BASIC)
        nid = t.id_of("Gold max")
        self.assertNotEqual(nid, gid)
        self.assertEqual(nid, C.mint_id(TID, "Gold max", "00100000 0098967F", {gid}))

    def test_unreleased_retirement_comes_back(self):
        files = {TID + ".txt": BASIC, "0004000E00123600.txt": cheat("Only update", "00800000 00000001")}
        t = self.tree(files)
        self.release_rows(t)
        before = sorted((r[0], r[1], r[4]) for r in t.registry())
        oid = t.ids("0004000000123600")
        os.remove(t.p("upstream", "3ds", "0004000E00123600.txt"))
        t.sums()
        self.assertIn("retired 1", t.reconcile())
        self.assertEqual(t.ids("0004000000123600", "retired"), oid)
        t.set_upstream("0004000E00123600.txt", cheat("Only update", "00800000 00000001"))
        out = t.reconcile()
        self.assertIn("new 0", out)
        self.assertEqual(sorted((r[0], r[1], r[4]) for r in t.registry()), before)
        self.assertNotIn("pending", rtext(t.p("metadata", "registry.tsv")))
        # The same within a title that keeps other cheats; a released retirement mints anew (test above).
        gid = t.id_of("Gold max")
        self.refresh(t, BASIC.replace(cheat("Gold max", "00100000 0098967F"), ""))
        self.refresh(t, BASIC)
        self.assertEqual(t.id_of("Gold max"), gid)

    def test_dissimilar_body_mints_new(self):
        t = self.tree()
        gid = t.id_of("Gold max")
        self.refresh(t, BASIC.replace("00100000 0098967F", "DD000000 00000100\n20100000 00000001\nD0000000 00000000"))
        self.assertNotEqual(t.id_of("Gold max"), gid)
        self.assertIn(gid, t.ids(state="retired"))

    def test_duplicate_names_not_matched_by_name(self):
        text = cheat("Same", "00100000 00000001") + cheat("Same", "00200000 00000001")
        t = self.tree({TID + ".txt": text})
        old = set(t.ids())
        self.refresh(t, cheat("Same", "00100000 00000002") + cheat("Same", "00200000 00000002"))
        self.assertEqual(old & set(t.ids()), set())
        self.assertEqual(set(t.ids(state="retired")), old)

    def test_similarity(self):
        self.assertTrue(C.similar(["00100000 00000001"], ["00100000 00000002"]))
        self.assertTrue(C.similar(["00100000 00000001", "10000000 00000001"], ["00100000 00000001", "20000000 00000001", "30000000 00000000"]))
        self.assertFalse(C.similar(["00100000 00000001"], ["DD000000 00000001", "20000000 00000001"]))


# ---------------------------------------------------------------- folding

class FoldTest(TmpCase):
    def test_folding(self):
        files = {TID + ".txt": BASIC,
                 "0004000E00123400.txt": cheat("Gold max", "00100000 0098967F") + cheat("Extra v1.2", "00900000 00000001"),
                 "0004000E00123600.txt": cheat("Only update", "00800000 00000001"),
                 "00040010000AB000.txt": cheat("Applet", "00700000 00000001")}
        t = self.tree(files)
        m = C.Model(t.root, C.Diag()).load()
        names = [(b.nname, sorted(b.flags), b.src) for b in m.titles[TID]]
        self.assertEqual(len(names), 4)
        self.assertEqual(names[-1], ("Extra v1.2", ["u"], "0004000E00123400"))
        self.assertEqual([(b.nname, sorted(b.flags)) for b in m.titles["0004000000123600"]], [("Only update", ["u"])])
        reg = {r[0]: r for r in t.registry()}
        self.assertEqual(reg[t.id_of("Extra v1.2")][3], "0004000E00123400")
        rc, out = run(t.root, "validate", "--suggest-disabled", "--date", "2026-12-19")
        self.assertIn("00040010000AB000\t*\t-\tsystem-title\t2026-12-19\t", out)


# ---------------------------------------------------------------- validation rules

LOOP_SPIN = ("D3000000 00000000", "C0000000 00000010", "60000000 00000000", "20000000 00000007",
             "DC000000 00000004", "D2000000 00000000")


class RuleTest(TmpCase):
    def expect(self, rule, files=None, mutate=None, level="ERROR"):
        if os.path.exists(self.tmp):
            shutil.rmtree(self.tmp)
        os.makedirs(self.tmp)
        t = self.tree(files)
        if mutate:
            mutate(t)
        self.assertIn(rule, t.rules(level), rule)
        return t

    def up(self, text):
        return {TID + ".txt": BASIC + text}

    def test_file_rules(self):
        self.expect("F1", {"0004000000123a00.txt": BASIC})
        self.expect("F2", {TID + ".txt": "﻿" + BASIC})
        self.expect("F2", {TID + ".txt": BASIC + "[Bell\x07]\n00000001 00000001\n"})
        self.expect("F3", {TID + ".txt": BASIC.replace("\n", "\r\n")}, level="WARN")
        self.expect("F3", {TID + ".txt": BASIC.rstrip("\n")}, level="WARN")

        def own_crlf(t):
            gid = t.id_of("Gold max")
            r = next(r for r in t.registry() if r[0] == gid)
            wtext(t.p("overrides", TID + ".txt"), "[Gold max]\r\n*id %s\r\n*date 2026-12-19\r\n*why x\r\n*base %s/%s\r\n00100000 00000001\r\n" % (gid, r[6], r[5]))
        self.expect("F4", mutate=own_crlf)
        self.expect("F4", mutate=lambda t: wtext(t.p("disabled", "disabled.tsv"), C.DIS_HEAD + " \n"))

    def test_structure_rules(self):
        self.expect("S1", {TID + ".txt": "00100000 00000001\n" + BASIC})
        # A codeless upstream header is dropped, as the core does, so it only warns.
        t = self.expect("S2", self.up("[Empty]\n\n"), level="WARN")
        self.assertNotIn("S2", t.rules())
        # File-level upstream errors of a title disabled with "*" are waived.
        t = self.expect("F2", {TID + ".txt": BASIC, "0004000000123500.txt": "\ufeff" + BASIC})
        wtext(t.p("disabled", "disabled.tsv"), C.DIS_HEAD + "\n0004000000123500\t*\t-\tother\t2026-12-19\tx\n")
        self.assertEqual(t.rules(), set())
        self.assertIn("F2", t.rules("INFO"))
        rc, out = run(t.root, "build", "--out", os.path.join(self.tmp, "w.db"))
        self.assertEqual(rc, 0, out)
        self.expect("S3", self.up("*comment\n"))
        self.expect("S3", self.up("[Unclosed\n00100000 00000001\n"))
        self.expect("S4", mutate=lambda t: wtext(t.p("overrides", TID + ".txt"), "[X]\n*id 12345678\n*date 2026-12-19\n*why x\n*base %s/%s\n00100000 00000001\n" % ("0" * 16, "0" * 16)))

    def test_name_rules(self):
        self.expect("N1", self.up("[ ]\n00110000 00000001\n"))
        self.expect("N2", self.up("[A [b] c]\n00110000 00000001\n"))
        self.expect("N3", self.up("[%s]\n00110000 00000001\n" % ("가" * 90)))
        self.expect("N4", self.up("[%s]\n00110000 00000001\n" % ("a" * 121)), level="WARN")
        self.expect("N5", self.up(cheat("Gold max", "00110000 00000001")), level="WARN")

    def test_code_rules(self):
        self.expect("C1", self.up(cheat("Bad", "B05C5D0 00000000", "20000000 00000001")))
        self.expect("C1", self.up(cheat("Lower", "0010abcd 00000001")), level="WARN")
        self.expect("C2", self.up(cheat("Fop", "F0000000 00000001")))
        self.expect("C2", self.up(cheat("DFop", "DF000000 00000001", "00100000 00000001")))
        self.expect("C3", self.up(cheat("Patch", "E0100000 00000010", "00000000 00000000")))
        self.expect("C3", self.up(cheat("Patch big", "E0100000 00000408", *(["00000001 00000001"] * 130))))
        self.expect("C4", self.up(cheat("Nest", "C0000000 00000002", "C0000000 00000002", "00100000 00000001",
                                        "D1000000 00000000", "D1000000 00000000")))
        self.expect("C5", self.up(cheat("Spin", *LOOP_SPIN)))
        self.expect("C5", self.up(cheat("Costly", "C0000000 00004000", "00100000 00000001", "00100000 00000001",
                                        "D1000000 00000000")))
        self.expect("C6", self.up(cheat("Long loop", "C0000000 00000401", "00100000 00000001", "D1000000 00000000")), level="WARN")
        self.expect("C6", self.up(cheat("Open loop", "C0000000 00000001", "00100000 00000001")), level="WARN")
        self.expect("C7", self.up(cheat("Note", "00000000 00000000")))
        self.expect("C7", self.up(cheat("Ends", "D0000000 00000000", "D2000000 00000000")))
        self.expect("C8", self.up(cheat("Huge", *["%08X 00000001" % i for i in range(1025)])))

    def test_lowercase_own_is_error(self):
        def mut(t):
            gid = t.id_of("Gold max")
            r = next(r for r in t.registry() if r[0] == gid)
            wtext(t.p("overrides", TID + ".txt"), "[Gold max]\n*id %s\n*date 2026-12-19\n*why x\n*base %s/%s\n0010abcd 00000001\n" % (gid, r[6], r[5]))
        t = self.expect("C1", mutate=mut)
        self.assertTrue(any(i[3] == "C1" and i[0] == "ERROR" for i in t.diag().items))

    def test_dup_rules(self):
        self.expect("D1", self.up(cheat("Gold max", "00100000 0098967F")), level="WARN")
        self.expect("D2", self.up(cheat("Gold other", "00100000 0098967F")), level="WARN")

    def test_l1(self):
        many = "".join(cheat("C%d" % i, "%08X 00000001" % i) for i in range(4097))
        self.expect("L1", {TID + ".txt": many})

    def test_l1_device_reader_limits(self):
        # The device reader refuses a compressed block or an index over 64 KiB.
        def run_build(eff):
            model = type("Model", (), {"attrs": {}, "diag": C.Diag()})
            C.build_db(model, eff, "20261219.1", "2" * 40)
            return [i[4] for i in model.diag.errors() if i[3] == "L1"]
        c = C.Cheat()
        c.tid, c.cid, c.name, c.S, c.ver, c.cat, c.flags, c.cost = TID, "0badc0de", "Big", "U", "-", "other", set(), 1
        c.code = [(lambda h: "%s %s" % (h[:8], h[8:16]))(hashlib.sha256(b"%d" % i).hexdigest().upper()) for i in range(12000)]
        self.assertTrue(any(e.startswith("compressed block of ") for e in run_build({TID: [c]})))
        c.code = c.code[:10]
        self.assertEqual(run_build({TID: [c]}), [])
        self.assertEqual(run_build({"%016X" % (0x0004000000000000 + i * 256): [c] for i in range(3277)}), ["3277 titles"])

    def test_meta_rules(self):
        self.expect("M1", mutate=lambda t: wtext(t.p("metadata", "status.tsv"), C.STATUS_HEAD + "\n0badc0de\tReported\t2026-12-19\t#1\tx\n"))
        self.expect("M2", mutate=lambda t: wtext(t.p("metadata", "status.tsv"), C.STATUS_HEAD + "\n%s\tGreat\t2026-12-19\t#1\tx\n" % t.id_of("Gold max")))
        self.expect("M2", mutate=lambda t: wtext(t.p("metadata", "attributes.tsv"), C.ATTR_HEAD + "\n%s\tver\tv1\n" % t.id_of("Gold max")))
        self.expect("M2", mutate=lambda t: wtext(t.p("disabled", "disabled.tsv"), C.DIS_HEAD + "\n%s\t*\t-\tbroken\t2026-12-19\tx\n" % TID))
        self.expect("M3", mutate=lambda t: wtext(t.p("metadata", "status.tsv"), C.STATUS_HEAD + "\n%s\tVerified\t2026-12-19\t-\tx\n" % t.id_of("Gold max")))
        self.expect("M4", mutate=lambda t: wtext(t.p("upstream", "README.md"), "changed\n"))
        self.expect("M4", mutate=lambda t: wtext(t.p("upstream", "3ds", "0004000000999900.txt"), BASIC))
        self.expect("P1", mutate=lambda t: wtext(t.p("metadata", "status.tsv"), C.STATUS_HEAD + "\n%s\tReported\t2026-12-19\t#1\tcafé\n" % t.id_of("Gold max")), level="WARN")

    def test_v_rules(self):
        def stale(t):
            gid = t.id_of("Gold max")
            wtext(t.p("disabled", "disabled.tsv"), C.DIS_HEAD + "\n%s\t%s\t%s/%s\tother\t2026-12-19\tx\n" % (TID, gid, "0" * 16, "0" * 16))
        self.expect("V1", mutate=stale)

        def stale_ov(t):
            gid = t.id_of("Gold max")
            wtext(t.p("overrides", TID + ".txt"), "[Gold max]\n*id %s\n*date 2026-12-19\n*why x\n*base %s/%s\n00100000 00000001\n" % (gid, "0" * 16, "0" * 16))
        self.expect("V1", mutate=stale_ov)

        def retired(t):
            gid = t.id_of("Gold max")
            t.set_upstream(TID + ".txt", BASIC.replace(cheat("Gold max", "00100000 0098967F"), ""))
            t.reconcile()
            wtext(t.p("metadata", "status.tsv"), C.STATUS_HEAD + "\n%s\tReported\t2026-12-19\t#1\tx\n" % gid)
        self.expect("V2", mutate=retired)

    def test_m5_m6(self):
        t = self.tree()
        lic = os.path.join(self.tmp, "shipped.txt")
        wtext(lic, "Other\n")
        d = C.Diag()
        C.check_license(t.root, lic, d)
        self.assertEqual([i[3] for i in d.errors()], ["M5"])
        wtext(lic, "Lic\n")
        d = C.Diag()
        C.check_license(t.root, lic, d)
        self.assertEqual(d.errors(), [])
        db = os.path.join(self.tmp, "x.db")
        notices = os.path.join(self.tmp, "NOTICES.txt")
        wtext(notices, "Other\n\nSharkive\nModified by the Peel project; last modified 2026-01-01; ...\n")
        rc, out = run(t.root, "release", "--date", "2026-12-19", "--device-db", db, "--shipped-license", lic, "--notices", notices)
        self.assertEqual(rc, 0, out)
        self.assertIn("last modified 2026-12-19;", rtext(notices))
        rc, out = run(t.root, "check", "--device-db", db, "--shipped-license", lic, "--notices", notices)
        self.assertEqual(rc, 0, out)
        wtext(notices, rtext(notices).replace("2026-12-19", "2026-12-18"))
        rc, out = run(t.root, "check", "--device-db", db, "--shipped-license", lic, "--notices", notices)
        self.assertEqual(rc, 1)
        self.assertIn(" M6 ", out)
        # Both notice files are dated by release and checked.
        repo = os.path.join(self.tmp, "THIRD_PARTY.md")
        wtext(repo, "Sharkive: last modified 2026-12-19; see the notices.\n")
        rc, out = run(t.root, "release", "--date", "2026-12-21", "--device-db", db, "--shipped-license", lic,
                      "--notices", notices, "--notices", repo)
        self.assertEqual(rc, 0, out)
        self.assertIn("last modified 2026-12-21;", rtext(notices))
        self.assertIn("last modified 2026-12-21;", rtext(repo))
        wtext(repo, rtext(repo).replace("2026-12-21", "2026-12-19"))
        rc, out = run(t.root, "check", "--device-db", db, "--shipped-license", lic, "--notices", notices, "--notices", repo)
        self.assertEqual(rc, 1)
        self.assertIn("THIRD_PARTY.md - M6 ", out)

    def test_build_with_error_writes_nothing(self):
        t = self.tree({TID + ".txt": BASIC + cheat("Spin", *LOOP_SPIN)})
        out_db = os.path.join(self.tmp, "out.db")
        rc, out = run(t.root, "build", "--out", out_db)
        self.assertEqual(rc, 1)
        self.assertFalse(os.path.exists(out_db))
        self.assertRegex(out, r"(?m)^%s [0-9a-f]{8} C5 " % TID)
        rc, out = run(t.root, "validate", "--suggest-disabled", "--date", "2026-12-19")
        sid = t.id_of("Spin")
        row = next(l for l in out.splitlines() if ("\t%s\t" % sid) in l)
        wtext(t.p("disabled", "disabled.tsv"), C.DIS_HEAD + "\n" + row + "\n")
        self.assertIn("\tloop-budget\t", row)
        rc, out = run(t.root, "build", "--out", out_db)
        self.assertEqual(rc, 0, out)
        with open(out_db, "rb") as f:
            hd, blocks = C.read_db(f.read())
        self.assertEqual(hd["cheats"], 3)


# ---------------------------------------------------------------- C5 simulation

def sim_cost(code):
    return C.cheat_cost(list(code))


class SimTest(unittest.TestCase):
    def test_cond_in_loop_d2_spins_when_false(self):
        cost, hit = sim_cost(LOOP_SPIN)
        self.assertTrue(hit)
        ops = [C.op_of(x) for x in LOOP_SPIN]
        lines, stop = C.simulate([o[0] for o in ops], [o[1] for o in ops], None)
        self.assertEqual(stop, None)
        lines, stop = C.simulate([o[0] for o in ops], [o[1] for o in ops], 2)
        self.assertEqual(stop, "budget")
        self.assertEqual(lines, len(LOOP_SPIN) + C.BUDGET_EXTRA)

    def test_loop_without_terminator_runs_once(self):
        code = ["C8000000 00587A0E", "00100000 00000001", "00100004 00000001"]
        self.assertEqual(sim_cost(code), (3, False))

    def test_d1_loop_cost(self):
        for n in (0, 1, 5, 100):
            body = ["00100000 00000001", "D4000000 00000001", "D6000000 00200000"]
            code = ["C0000000 %08X" % n] + body + ["D1000000 00000000"]
            self.assertEqual(sim_cost(code), ((n + 1) * (len(body) + 2), False))

    def test_patch_payload_skipped(self):
        code = ["E0100000 00000010", "11111111 22222222", "33333333 44444444", "00100000 00000001"]
        self.assertEqual(sim_cost(code), (2, False))
        code = ["50000000 00000001", "E0100000 00000010", "11111111 22222222", "33333333 44444444", "D0000000 00000000"]
        ops = [C.op_of(x) for x in code]
        self.assertEqual(C.simulate([o[0] for o in ops], [o[1] for o in ops], -1), (3, None))
        self.assertEqual(C.simulate([o[0] for o in ops], [o[1] for o in ops], None), (3, None))

    def test_payload_not_checked_as_opcode(self):
        issues = []
        b = C.Block("x", 0)
        b.code = ["E0100000 00000008", "FFFFFFFF DFDFDFDF"]
        C.check_code(b, False, TID, None, issues)
        self.assertEqual([i for i in issues if i[0] == "ERROR"], [])


# ---------------------------------------------------------------- import

def have_git():
    try:
        return subprocess.run(["git", "--version"], stdout=subprocess.PIPE, stderr=subprocess.PIPE).returncode == 0
    except OSError:
        return False


GPL = "                    GNU GENERAL PUBLIC LICENSE\n                       Version 3, 29 June 2007\n"


class ImportTest(TmpCase):
    def g(self, repo, *args):
        p = subprocess.run(["git", "-C", repo] + list(args), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.assertEqual(p.returncode, 0, p.stderr)
        return p.stdout

    @unittest.skipUnless(have_git(), "git missing")
    def test_blob_bytes_with_autocrlf(self):
        repo = os.path.join(self.tmp, "up")
        os.makedirs(os.path.join(repo, "3ds"))
        self.g(repo, "init", "-q")
        self.g(repo, "config", "core.autocrlf", "false")
        self.g(repo, "config", "user.name", "Fixture Author")
        self.g(repo, "config", "user.email", "fixture@example.invalid")
        crlf = b"[Gold max]\r\n00100000 0098967F\r\n"
        lf = b"[Life lock]\n10200000 000003E7\n"
        for name, data in (("3ds/" + TID + ".txt", crlf), ("3ds/0004000000123500.txt", lf),
                           ("LICENSE", GPL.encode()), ("README.md", b"Readme\n")):
            with open(os.path.join(repo, *name.split("/")), "wb") as f:
                f.write(data)
        self.g(repo, "add", "-A")
        self.g(repo, "commit", "-q", "-m", "fixture")
        self.g(repo, "config", "core.autocrlf", "true")
        commit = self.g(repo, "rev-parse", "HEAD").decode().strip()
        root = os.path.join(self.tmp, "cheats")
        rc, out = run(root, "import-upstream", "--from", repo, "--commit", commit, "--date", "2026-12-19")
        self.assertEqual(rc, 0, out)
        with open(os.path.join(root, "upstream", "3ds", TID + ".txt"), "rb") as f:
            self.assertEqual(f.read(), crlf)
        with open(os.path.join(root, "upstream", "3ds", "0004000000123500.txt"), "rb") as f:
            self.assertEqual(f.read(), lf)
        self.assertEqual(rtext(os.path.join(root, "upstream", "CONTRIBUTORS.txt")), "Fixture Author\n")
        self.assertEqual(rtext(os.path.join(root, "LICENSE")), GPL)
        src = json.loads(rtext(os.path.join(root, "upstream", "SOURCE.json")))
        self.assertEqual(src["commit"], commit)
        d = C.Diag()
        C.check_sums(root, d)
        self.assertEqual(d.errors(), [])
        sums = rtext(os.path.join(root, "upstream", "SHA256SUMS"))
        self.assertIn("CONTRIBUTORS.txt", sums)
        self.assertNotIn("SOURCE.json", sums)

    def test_no_git_refuses_crlf_license(self):
        src = os.path.join(self.tmp, "plain")
        wtext(os.path.join(src, "3ds", TID + ".txt"), BASIC)
        wtext(os.path.join(src, "LICENSE"), GPL.replace("\n", "\r\n"))
        wtext(os.path.join(src, "README.md"), "Readme\n")
        root = os.path.join(self.tmp, "cheats")
        rc, out = run(root, "import-upstream", "--no-git", "--from", src, "--commit", "3" * 40)
        self.assertEqual(rc, 1)
        self.assertIn("CRLF", out)
        wtext(os.path.join(src, "LICENSE"), GPL)
        rc, out = run(root, "import-upstream", "--no-git", "--from", src, "--commit", "3" * 40)
        self.assertEqual(rc, 0, out)
        self.assertIn("WARN", out)
        wtext(os.path.join(src, "LICENSE"), "Some other licence\n")
        rc, out = run(root, "import-upstream", "--no-git", "--from", src, "--commit", "3" * 40)
        self.assertEqual(rc, 1)

    def test_repeated_import_keeps_old_code(self):
        src = os.path.join(self.tmp, "plain")
        wtext(os.path.join(src, "3ds", TID + ".txt"), BASIC)
        wtext(os.path.join(src, "LICENSE"), GPL)
        wtext(os.path.join(src, "README.md"), "Readme\n")
        root = os.path.join(self.tmp, "cheats")
        Tree(self.tmp, {TID + ".txt": BASIC}, reconcile=False)
        wtext(os.path.join(root, "LICENSE"), GPL)
        self.assertEqual(run(root, "import-upstream", "--no-git", "--from", src, "--commit", "3" * 40)[0], 0)
        t = Tree.__new__(Tree)
        t.root = root
        t.reconcile()
        gid = t.id_of("Gold max")
        wtext(os.path.join(src, "3ds", TID + ".txt"), BASIC.replace("00100000 0098967F", "00100000 0098967E"))
        for _ in range(2):  # a retry imports the same commit again
            self.assertEqual(run(root, "import-upstream", "--no-git", "--from", src, "--commit", "4" * 40)[0], 0)
        self.assertTrue(os.path.isdir(os.path.join(root, "build", "prev-upstream", "3" * 40, "3ds")))
        self.assertFalse(os.path.isdir(os.path.join(root, "build", "prev-upstream", "4" * 40)))
        self.assertIn("fix 1", t.reconcile())
        self.assertEqual(t.id_of("Gold max"), gid)
        # Without the old code the lost ID is reported, never silent.
        shutil.rmtree(os.path.join(root, "build"))
        wtext(os.path.join(src, "3ds", TID + ".txt"), BASIC.replace("00100000 0098967F", "00100000 0098967D"))
        self.assertEqual(run(root, "import-upstream", "--no-git", "--from", src, "--commit", "5" * 40)[0], 0)
        shutil.rmtree(os.path.join(root, "build"))
        self.assertIn("WARN %s %s old code unavailable" % (TID, gid), t.reconcile())


# ---------------------------------------------------------------- release / check / device DB

class ReleaseTest(TmpCase):
    def test_release_and_pending(self):
        t = self.tree()
        lic = t.p("LICENSE")
        db = os.path.join(self.tmp, "c.db")
        rc, out = run(t.root, "release", "--date", "2026-12-19", "--device-db", db, "--shipped-license", lic)
        self.assertEqual(rc, 0, out)
        self.assertNotIn("pending", rtext(t.p("metadata", "registry.tsv")))
        self.assertTrue(all(r[7] == "20261219.1" for r in t.registry()))
        rc, out = run(t.root, "check", "--device-db", db, "--shipped-license", lic)
        self.assertEqual(rc, 0, out)
        # a refresh without release
        t.set_upstream(TID + ".txt", BASIC + cheat("Fresh", "00120000 00000001"))
        t.reconcile()
        rc, out = run(t.root, "check", "--device-db", db, "--shipped-license", lic)
        self.assertEqual(rc, 1)
        self.assertIn("pending rows", out)
        rc, out = run(t.root, "release", "--date", "2026-12-19", "--device-db", db, "--shipped-license", lic)
        self.assertEqual(rc, 0, out)
        self.assertEqual(json.loads(rtext(t.p("metadata", "db.json")))["db_version"], "20261219.2")
        row = next(r for r in t.registry() if r[0] == t.id_of("Fresh"))
        self.assertEqual(row[7], "20261219.2")
        rc, out = run(t.root, "check", "--device-db", db, "--shipped-license", lic)
        self.assertEqual(rc, 0, out)
        rc, _ = run(t.root, "release", "--date", "2026-12-20", "--device-db", db, "--shipped-license", lic)
        self.assertEqual(json.loads(rtext(t.p("metadata", "db.json")))["db_version"], "20261220.1")
        for line in rtext(t.p("metadata", "CHANGELOG.md")).split("\n"):
            if line.startswith("## ") or line.startswith("- "):
                self.assertRegex(line, C.CHANGELOG_LINE_RE)
                self.assertNotIn("[", line)
        self.assertNotIn("Gold", rtext(t.p("metadata", "CHANGELOG.md")))

    def test_check_needs_paths(self):
        for args in (["check"], ["check", "--device-db", "x"], ["check", "--shipped-license", "x"],
                     ["release", "--date", "2026-12-19", "--device-db", "x"]):
            rc, out = run(MINI, *args)
            self.assertEqual(rc, 2, args)
        with open(C.__file__, encoding="utf-8") as f:
            self.assertNotIn("test-device", f.read())

    def test_check_committed_fixture(self):
        rc, out = run(MINI, "check", "--device-db", os.path.join(FIX, "mini.db"),
                      "--shipped-license", os.path.join(MINI, "LICENSE"))
        self.assertEqual(rc, 0, out)

    def test_fixture_db_content(self):
        with open(os.path.join(FIX, "mini.db"), "rb") as f:
            data = f.read()
        hd, blocks = C.read_db(data)
        magic, schema, flags, nt, nc, ver, commit, content, ioff = C.HDR.unpack_from(data, 0)
        self.assertEqual((magic, schema, flags, ioff, C.HDR.size), (b"PEELCHT1", 1, 0, 112, 112))
        self.assertEqual(ver.rstrip(b"\0"), b"20261219.1")
        self.assertEqual([t for t, _ in blocks], ["0004000000123400", "0004000000123600"])
        tm, recs = C.parse_block(blocks[0][1])
        self.assertEqual(tm, ["5216=1.5"])
        by = {r[0][6]: r for r in recs}
        names = [r[0][6] for r in recs]
        # disabled, system title and Incompatible are gone; override and addition applied
        for gone in ("Loop spin", "Bad opcode", "Note only", "Have all keys", "Speed x2", "Menu tweak"):
            self.assertNotIn(gone, names)
        self.assertEqual(names[-1], "Fast walk")
        self.assertEqual(by["Speed x2 (fixed)"][1], ["00500000 40400000"])
        self.assertEqual(by["Speed x2 (fixed)"][0][3], "move")
        self.assertEqual(by["Max money"][0][1], "V")
        self.assertEqual(by["Infinite HP v1.5"][0][1:5], ["R", "1.5", "health", "b"])
        self.assertEqual(by["(L+R) Moon jump"][0][4], "b")
        self.assertEqual(by["All items v1.2"][0][2:5], ["1.2", "items", "u"])
        self.assertEqual(nc, sum(len(C.parse_block(b)[1]) for _, b in blocks))

    def test_round_trip_and_determinism(self):
        t = self.tree({TID + ".txt": BASIC + cheat("Hold (L+R) Name v1.1", "DD000000 00000300", "00300000 3F800000",
                                                    "D0000000 00000000"),
                       "0004000000123300.txt": cheat("Coins", "00100000 00000001")})
        m = C.Model(t.root, C.Diag()).load()
        eff, _ = C.effective(m)
        a, ca = C.build_db(m, eff, "20261219.1", "2" * 40)
        b, cb = C.build_db(m, eff, "20261219.1", "2" * 40)
        self.assertEqual((a, ca), (b, cb))
        hd, blocks = C.read_db(a)
        self.assertEqual([x for x, _ in blocks], sorted(x for x, _ in blocks))
        self.assertEqual(blocks[0][0], "0004000000123300")
        self.assertEqual((hd["titles"], hd["cheats"]), (2, 5))
        for tid, blk in blocks:
            _, recs = C.parse_block(blk)
            want = eff[tid]
            self.assertEqual([r[0][0] for r in recs], [c.cid for c in want])
            self.assertEqual([r[1] for r in recs], [c.code for c in want])
            self.assertEqual([r[0][6] for r in recs], [c.name for c in want])
        # identical blocks share one offset
        twin = dict(eff)
        twin["0004000000123500"] = eff[TID]
        data, _ = C.build_db(m, twin, "20261219.1", "2" * 40)
        off = {}
        for i in range(3):
            tid, o, clen, ulen = C.IDX.unpack_from(data, 112 + i * 20)
            off[tid] = o
        self.assertEqual(off[0x0004000000123400], off[0x0004000000123500])
        self.assertEqual(len(set(off.values())), 2)

    def test_version_parser(self):
        cases = {"Max HP v1.1": "1.1", "Coins Ver.1.0": "1.0", "Coins version 2.0": "2.0", "Coins v1.0.0": "1.0",
                 "Coins v1.01": "any", "v1.0 and v1.1": "any", "Coins 1.1": "any", "Rev 2 cheat": "any",
                 "Coins (V1.2)": "1.2", "Coins v1.10": "1.10"}
        for name, want in cases.items():
            self.assertEqual(C.parse_ver(name), want, name)

    def test_categories_in_order(self):
        m = C.Model(MINI, C.Diag())
        m.load_meta()
        self.assertEqual(C.category(m, "Unlock all money"), "unlock")
        self.assertEqual(C.category(m, "Max money and HP"), "money")
        self.assertEqual(C.category(m, "Infinite HP"), "health")
        self.assertEqual(C.category(m, "All ITEMS x99"), "items")
        self.assertEqual(C.category(m, "Moon jump"), "move")
        self.assertEqual(C.category(m, "Something"), "other")


# ---------------------------------------------------------------- real tree

class RealTreeTest(unittest.TestCase):
    @unittest.skipUnless(os.path.isdir(os.path.join(REAL, "upstream", "3ds")), "no upstream tree")
    def test_suggest_disabled_real(self):
        rc, out = run(REAL, "validate", "--suggest-disabled", "--date", "2026-12-19")
        self.assertEqual(rc, 0)
        rows = [l.split("\t") for l in out.splitlines()]
        loops = {(r[0], int(re.search(r" #(\d+):", r[5]).group(1))) for r in rows if r[3] == "loop-budget"}
        for tid, idx in (("000400000004A100", 6), ("0004000000172600", 2), ("0004000000172700", 2),
                         ("0004000000172800", 2), ("000400000018EF00", 11), ("0004000000199700", 34),
                         ("00040000001BC500", 8)):
            self.assertIn((tid, idx), loops)
        self.assertNotIn("0004000000033600", {r[0] for r in rows if r[3] == "loop-budget"})
        self.assertIn(("00040000001B4100", "bad-line"), {(r[0], r[3]) for r in rows})
        self.assertEqual(sorted(r[0] for r in rows if r[3] == "system-title"), ["0004001000020800", "0004001000022800"])
        self.assertEqual(sum(1 for r in rows if r[3] == "noop-write"), 4)

    @unittest.skipUnless(have_git(), "git missing")
    def test_upstream_not_text(self):
        top = subprocess.run(["git", "-C", REAL, "rev-parse", "--show-toplevel"], stdout=subprocess.PIPE,
                             stderr=subprocess.PIPE)
        if top.returncode:
            self.skipTest("not a git checkout")
        up = os.path.join(REAL, "upstream")
        files = [os.path.relpath(os.path.join(dp, f), REAL).replace(os.sep, "/")
                 for dp, _, fs in os.walk(up) for f in fs]
        p = subprocess.run(["git", "-C", REAL, "check-attr", "text", "--"] + files, stdout=subprocess.PIPE)
        lines = p.stdout.decode().splitlines()
        self.assertEqual(len(lines), len(files))
        self.assertTrue(all(l.endswith(": text: unset") for l in lines), lines[:3])


if __name__ == "__main__":
    unittest.main()
