#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Peel cheat database tool: import, reconcile, mint, validate, build, check and release.

Stdlib only. Reads and writes only below the cheats/ root (or --root), except the paths
passed explicitly (--from, --device-db, --shipped-license, --notices, --out).
"""
import argparse
import datetime
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import unicodedata
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_ROOT = os.path.dirname(HERE)

MAGIC = b"PEELCHT1"
SCHEMA = 1
HDR = struct.Struct("<8sHHII16s40s32sI")
IDX = struct.Struct("<QIII")
BUDGET_EXTRA = 0x100000
COST_MAX = 0x10000
MAX_LINES = 1024
MAX_PATCH = 1024
MAX_TITLE_CHEATS = 4096
MAX_BLOCK = 256 * 1024
MAX_CBLOCK = MAX_INDEX = 64 * 1024  # the device reader's limits (manage.py db_title)
NOTE_MAX = 200
ID_SALT = "peel-cheat-id/1"

COND = frozenset((3, 4, 5, 6, 7, 8, 9, 0xA, 0xDD))
KNOWN_OPS = frozenset(list(range(0, 0xD)) + list(range(0xD0, 0xDE)) + [0xE])
CATS = ("money", "health", "items", "stats", "unlock", "time", "move", "other")
REASONS = ("bad-line", "unsupported-op", "loop-budget", "patch-overflow", "noop-write", "unsafe",
           "duplicate", "system-title", "incompatible", "other")
STATUS = {"Unverified": "U", "Verified": "V", "Reported": "R", "Incompatible": None}
RULE_REASON = {"C1": "bad-line", "C2": "unsupported-op", "C3": "patch-overflow", "C4": "unsupported-op",
               "C5": "loop-budget", "C7": "noop-write"}

TID_RE = re.compile(r"^[0-9A-F]{16}$")
FILE_RE = re.compile(r"^[0-9A-F]{16}\.txt$")
ID_RE = re.compile(r"^[0-9a-f]{8}$")
SHA16_RE = re.compile(r"^[0-9a-f]{16}$")
BASE_RE = re.compile(r"^[0-9a-f]{16}/[0-9a-f]{16}$")
DATE_RE = re.compile(r"^\d{4}-\d{2}-\d{2}$")
DBVER_RE = re.compile(r"^\d{8}\.\d{1,7}$")
MM_RE = re.compile(r"^\d{1,2}\.\d{1,2}$")
CODE_RE = re.compile(r"^[0-9A-F]{8} [0-9A-F]{8}$")
CODE_ANY_RE = re.compile(r"^[0-9A-Fa-f]{8} [0-9A-Fa-f]{8}$")
HANDLE_RE = re.compile(r"^[A-Za-z0-9](?:[A-Za-z0-9-]{0,38})$")
REF_RE = re.compile(r"^#\d+$")
VER_TOKEN_RE = re.compile(r"(?i)\b(?:v|ver\.?|version)\s?(\d{1,2})\.(\d{1,2})(?:\.(\d{1,2}))?\b")
KEYS_RE = re.compile(r"(?i)\b(?:a|b|x|y|l|r|zl|zr|start|select|up|down|left|right)\b")
CTRL_TAB_RE = re.compile(rb"[\x00-\x08\x0b-\x0c\x0e-\x1f\x7f]")
CTRL_NOTAB_RE = re.compile(rb"[\x00-\x09\x0b-\x0c\x0e-\x1f\x7f]")
COPY_LINE_RE = re.compile(r"^# [0-9A-F]{8} [0-9A-F]{8}$")
NOTICE_RE = re.compile(r"(last modified )(\d{4}-\d{2}-\d{2})")
CHANGELOG_LINE_RE = re.compile(r"^(## \d{8}\.\d+ — \d{4}-\d{2}-\d{2}|- [A-Za-z ]+: [0-9a-f, ]*|- [A-Za-z ]+ \d+.*)$")
CREDITS_BEGIN = "<!-- peel-contributors -->"
CREDITS_END = "<!-- /peel-contributors -->"
CHANGELOG_HEAD = ("# Cheat DB changelog\n\nWritten by `cheatdb.py release`. IDs and counts only, never names.\n")

REG_HEAD = "#id\ttid\torigin\tsrc\tstate\tname_sha\tbody_sha\tfirst_db\tlast_db"
STATUS_HEAD = "#id\tstatus\tdate\tref\tnote"
ATTR_HEAD = "#id\tkey\tvalue"
DIS_HEAD = "#tid\tid\tbase\treason\tdate\tnote"
CAT_HEAD = "#order\tcategory\tregex (Python, applied to the casefolded normalised name)"


class Fail(Exception):
    pass


# ---------------------------------------------------------------- diagnostics

class Diag:
    def __init__(self):
        self.items = []  # (level, tid, cid, rule, detail)

    def add(self, level, tid, cid, rule, detail):
        self.items.append((level, tid or "-", cid or "-", rule, detail))

    def err(self, tid, cid, rule, detail):
        self.add("ERROR", tid, cid, rule, detail)

    def warn(self, tid, cid, rule, detail):
        self.add("WARN", tid, cid, rule, detail)

    def info(self, tid, cid, rule, detail):
        self.add("INFO", tid, cid, rule, detail)

    def errors(self):
        return [i for i in self.items if i[0] == "ERROR"]


# ---------------------------------------------------------------- helpers

def sha(data):
    return hashlib.sha256(data).hexdigest()


def norm_name(name):
    return " ".join(unicodedata.normalize("NFC", name).split())


def norm_body(code):
    return "\n".join(c.strip().upper() for c in code)


def sha16(text):
    return sha(text.encode("utf-8"))[:16]


def mint_id(tid, nname, nbody, taken):
    salt = 0
    while True:
        cid = sha(("%s\0%s\0%s\0%s\0%d" % (ID_SALT, tid, nname, nbody, salt)).encode("utf-8"))[:8]
        if cid not in taken:
            return cid
        salt += 1


def fold_tid(src):
    """Program ID the entries of an upstream file belong to (3.1)."""
    if src.startswith("0004000E"):
        return "00040000" + src[8:]
    return src


def parse_ver(name):
    toks = list(VER_TOKEN_RE.finditer(name))
    if len(toks) != 1:
        return "any"
    minor = toks[0].group(2)
    if len(minor) == 2 and minor.startswith("0"):
        return "any"
    return "%d.%s" % (int(toks[0].group(1)), minor)


def op_of(line):
    if not CODE_ANY_RE.match(line):
        return -1, 0
    t = int(line[0], 16)
    if t == 0xD:
        t = int(line[:2], 16)
    return t, int(line[9:17], 16)


def read_bytes(path):
    with open(path, "rb") as f:
        return f.read()


def write_bytes(path, data):
    d = os.path.dirname(path)
    if d:
        os.makedirs(d, exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(data)
    os.replace(tmp, path)


def write_text(path, text):
    write_bytes(path, text.encode("utf-8"))


def today():
    return datetime.date.today().isoformat()


def valid_date(s):
    if not DATE_RE.match(s):
        return False
    try:
        datetime.date.fromisoformat(s)
    except ValueError:
        return False
    return True


# ---------------------------------------------------------------- file checks

def check_text(data, rel, diag, own, tsv=False):
    """F2/F3/F4. Returns decoded text with LF line ends, or None on F2."""
    tid = rel
    if data.startswith(b"\xef\xbb\xbf"):
        diag.err(tid, None, "F2", "BOM")
        return None
    bad = (CTRL_TAB_RE if tsv else CTRL_NOTAB_RE).search(data)
    if bad:
        diag.err(tid, None, "F2", "control byte 0x%02x" % bad.group(0)[0])
        return None
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError:
        diag.err(tid, None, "F2", "invalid UTF-8")
        return None
    if b"\r" in data.replace(b"\r\n", b""):
        diag.err(tid, None, "F2", "lone CR")
        return None
    issues = []
    if b"\r\n" in data:
        issues.append("CRLF")
    lines = text.replace("\r\n", "\n").split("\n")
    if any(l != l.rstrip() for l in lines):
        issues.append("trailing whitespace")
    if data and not data.endswith(b"\n"):
        issues.append("no final newline")
    if issues:
        (diag.err if own else diag.warn)(tid, None, "F4" if own else "F3", ", ".join(issues))
    return text.replace("\r\n", "\n")


# ---------------------------------------------------------------- cheat text

class Block:
    __slots__ = ("name", "nname", "code", "line", "dirs", "src", "tid", "idx", "cid", "flags",
                 "origin", "nsha", "bsha", "bad")

    def __init__(self, name, line):
        self.name = name
        self.nname = norm_name(name)
        self.code = []
        self.line = line
        self.dirs = {}
        self.src = self.tid = self.cid = None
        self.idx = 0
        self.flags = set()
        self.origin = "u"
        self.nsha = self.bsha = None
        self.bad = []

    def body(self):
        return norm_body(self.code)

    def hashes(self):
        self.nsha = sha16(self.nname)
        self.bsha = sha16(self.body())


DIRECTIVES = {
    "o": {"id": True, "date": True, "why": True, "keep-code": False, "ver": False, "base": True},
    "a": {"id": True, "date": True, "why": False, "by": True, "license": True, "ver": False},
}


def parse_cheats(text, kind, tid, diag):
    """kind: u (upstream), o (override), a (addition). Returns blocks in file order."""
    own = kind != "u"
    blocks = []
    cur = None
    for ln, line in enumerate(text.split("\n"), 1):
        s = line.strip()
        if not s or s.startswith("#"):
            continue
        if s.startswith("["):
            if len(s) >= 2 and s.endswith("]"):
                cur = Block(s[1:-1], ln)
                blocks.append(cur)
            else:
                diag.err(tid, None, "S3", "line %d: unclosed header" % ln)
            continue
        if s.startswith("*"):
            if not own or cur is None:
                diag.err(tid, None, "S3", "line %d: directive outside an own block" % ln)
                continue
            key, _, val = s[1:].partition(" ")
            if key not in DIRECTIVES[kind]:
                diag.err(tid, cur.dirs.get("id"), "S3", "line %d: unknown directive *%s" % (ln, key))
            elif key in cur.dirs:
                diag.err(tid, cur.dirs.get("id"), "S4", "line %d: repeated *%s" % (ln, key))
            else:
                cur.dirs[key] = val.strip()
            continue
        if cur is None:
            diag.err(tid, None, "S1", "line %d: code before the first header" % ln)
            continue
        cur.code.append(s)
    return blocks


def check_dirs(b, kind, tid, diag):
    d = b.dirs
    cid = d.get("id")
    for key, req in DIRECTIVES[kind].items():
        if req and key not in d:
            diag.err(tid, cid, "S4", "missing *%s" % key)
    if "id" in d and not ID_RE.match(d["id"]):
        diag.err(tid, cid, "S4", "bad *id")
    if "date" in d and not valid_date(d["date"]):
        diag.err(tid, cid, "M2", "bad *date")
    if "why" in d:
        if not d["why"] or len(d["why"]) > NOTE_MAX:
            diag.err(tid, cid, "M2", "*why empty or too long")
        if not d["why"].isascii():
            diag.warn(tid, cid, "P1", "non-ASCII *why")
    if "by" in d and not HANDLE_RE.match(d["by"]):
        diag.err(tid, cid, "M2", "bad *by")
    if "license" in d and d["license"] != "GPL-3.0":
        diag.err(tid, cid, "M2", "*license must be GPL-3.0")
    if "keep-code" in d and d["keep-code"]:
        diag.err(tid, cid, "M2", "*keep-code takes no value")
    if "ver" in d and not (d["ver"] == "any" or MM_RE.match(d["ver"])):
        diag.err(tid, cid, "M2", "bad *ver")
    if "base" in d and not BASE_RE.match(d["base"]):
        diag.err(tid, cid, "M2", "bad *base")


# ---------------------------------------------------------------- code rules

def simulate(ops, vals, false_at):
    """Executed lines of one GatewayCheat::Execute run (gateway_cheat.cpp:253-469).

    false_at: None = every conditional true, -1 = every conditional false, k = only line k false.
    Returns (lines, stopped) with stopped in (None, "budget", "patch")."""
    n = len(ops)
    budget = n + BUDGET_EXTRA
    cur = run = if_flag = loop_count = loop_back = 0
    loop_flag = False
    while cur < n:
        run += 1
        if run > budget:
            return run - 1, "budget"
        t = ops[cur]
        if if_flag > 0:
            if t in COND:
                if_flag += 1
            elif t == 0xE:
                cur += (vals[cur] + 7) // 8
            elif t == 0xD0:
                if_flag -= 1
            elif t == 0xD2:
                if loop_flag:
                    cur = loop_back - 1
                else:
                    if_flag = loop_count = 0
                    loop_flag = False
            cur += 1
            continue
        if t in COND:
            if false_at is not None and (false_at == -1 or false_at == cur):
                if_flag += 1
        elif t == 0xC:
            loop_flag = loop_count < vals[cur]
            loop_count += 1
            loop_back = cur
        elif t == 0xD1:
            if loop_flag:
                cur = loop_back - 1
            else:
                loop_count = 0
        elif t == 0xD2:
            if loop_flag:
                cur = loop_back - 1
            else:
                if_flag = loop_count = 0
                loop_flag = False
        elif t == 0xE:
            need = (vals[cur] + 7) // 8
            if need > n - cur - 1:
                return run, "patch"
            cur += need
        cur += 1
    return run, None


def cheat_cost(code):
    """C5: worst executed lines over the forced-condition runs, and whether a run hit the budget."""
    ops, vals = zip(*(op_of(c) for c in code)) if code else ((), ())
    conds = [i for i, t in enumerate(ops) if t in COND]
    worst = 0
    for mode in [None, -1] + conds:
        lines, stop = simulate(ops, vals, mode)
        worst = max(worst, lines)
        if stop == "budget":
            return worst, True
    return worst, False


def check_code(b, own, tid, cid, out):
    """Code rules C1-C8 for one block. out: list of (level, rule, detail). Returns cost."""
    code = b.code
    for i, c in enumerate(code):
        if CODE_RE.match(c):
            continue
        if CODE_ANY_RE.match(c):
            out.append(("ERROR" if own else "WARN", "C1", "lowercase hex in line %d" % (i + 1)))
        else:
            out.append(("ERROR", "C1", "bad line %d" % (i + 1)))
    if len(code) > MAX_LINES:
        out.append(("ERROR", "C8", "%d code lines" % len(code)))
    i = 0
    loop_open = False
    effective = []
    while i < len(code):
        t, v = op_of(code[i])
        if t == 0xE:
            need = (v + 7) // 8
            if v > MAX_PATCH or need > len(code) - i - 1:
                out.append(("ERROR", "C3", "patch of %d bytes at line %d" % (v, i + 1)))
            effective.append(code[i])
            i += 1 + need
            continue
        if t >= 0 and t not in KNOWN_OPS:
            out.append(("ERROR", "C2", "opcode %X at line %d" % (t, i + 1)))
        if t == 0xC:
            if loop_open:
                out.append(("ERROR", "C4", "nested loop at line %d" % (i + 1)))
            if v > 0x400:
                out.append(("WARN", "C6", "loop count %d" % v))
            loop_open = True
        elif t in (0xD1, 0xD2):
            loop_open = False
        if t not in (0xD0, 0xD1, 0xD2):
            effective.append(code[i].upper())
        i += 1
    if loop_open:
        out.append(("WARN", "C6", "loop without D1/D2"))
    if code and (not effective or effective == ["00000000 00000000"]):
        out.append(("ERROR", "C7", "no effective write"))
    cost, hit = cheat_cost(code)
    if hit:
        out.append(("ERROR", "C5", "loop hits the core budget (%d lines)" % cost))
    elif cost > COST_MAX:
        out.append(("ERROR", "C5", "cost %d" % cost))
    return cost


def check_name(b, out):
    n = b.nname
    if not n:
        out.append(("ERROR", "N1", "empty name"))
        return
    if "\t" in b.name or any(ch in "[]" or unicodedata.category(ch).startswith("C") for ch in n):
        out.append(("ERROR", "N2", "bad character in name"))
    if len(n.encode("utf-8")) > 255:
        out.append(("ERROR", "N3", "name over 255 bytes"))
    elif len(n) > 120:
        out.append(("WARN", "N4", "name over 120 characters"))


# ---------------------------------------------------------------- TSV

def read_tsv(root, rel, head, ncols, diag, must_exist=True):
    path = os.path.join(root, rel)
    if not os.path.exists(path):
        if must_exist:
            diag.err(rel, None, "M2", "missing file")
        return []
    text = check_text(read_bytes(path), rel, diag, True, tsv=True)
    if text is None:
        return []
    lines = text.split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    if not lines or lines[0] != head:
        diag.err(rel, None, "M2", "header must be %r" % head)
        return []
    rows = []
    for ln, line in enumerate(lines[1:], 2):
        f = line.split("\t")
        if len(f) != ncols:
            diag.err(rel, None, "M2", "line %d: %d fields, want %d" % (ln, len(f), ncols))
            continue
        rows.append(f)
    return rows


def write_tsv(root, rel, head, rows):
    write_text(os.path.join(root, rel), "".join(l + "\n" for l in [head] + ["\t".join(r) for r in rows]))


def check_sorted(rows, key, rel, diag):
    keys = [key(r) for r in rows]
    if keys != sorted(keys):
        diag.err(rel, None, "M2", "rows not sorted")


def bkey(s):
    return s.encode("utf-8")


# ---------------------------------------------------------------- model

class Model:
    """Everything below cheats/, parsed."""

    def __init__(self, root, diag, upstream_dir=None):
        self.root = root
        self.diag = diag
        self.up = upstream_dir or os.path.join(root, "upstream")
        self.source = {}
        self.titles = {}      # tid -> [Block] upstream after folding and dedupe
        self.raw_issues = {}  # id -> [(level, rule, detail)] raw upstream
        self.registry = []
        self.reg = {}
        self.overrides = {}   # tid -> [Block]
        self.additions = {}   # tid -> [Block]
        self.status = {}
        self.attrs = {}       # id -> {key: value}, tid -> {"tmdmap": [..]}
        self.disabled = {}    # (tid, id) -> row
        self.categories = []
        self.db = {}

    # -- upstream
    def load_upstream(self):
        d = os.path.join(self.up, "3ds")
        files = sorted(os.listdir(d)) if os.path.isdir(d) else []
        per_src = {}
        for fn in files:
            if not FILE_RE.match(fn):
                self.diag.err(fn, None, "F1", "bad file name")
                continue
            src = fn[:16]
            text = check_text(read_bytes(os.path.join(d, fn)), src, self.diag, False)
            if text is None:
                continue
            blocks = parse_cheats(text, "u", src, self.diag)
            for i, b in enumerate(blocks):
                b.src, b.idx = src, i
            per_src[src] = blocks
        base_first = sorted(per_src, key=lambda s: (fold_tid(s), s.startswith("0004000E"), s))
        for src in base_first:
            tid = fold_tid(src)
            title = self.titles.setdefault(tid, [])
            seen = {(b.nname, b.body()): b.src for b in title}
            for b in per_src[src]:
                b.tid = tid
                if not b.code:
                    # dropped, as the core drops it (GatewayCheat::LoadFile)
                    self.diag.warn(tid, None, "S2", "%s #%d header without code" % (src, b.idx))
                    continue
                key = (b.nname, b.body())
                if key in seen:
                    if seen[key] != src:
                        continue  # update file repeats a base cheat (3.2)
                    self.diag.warn(tid, None, "D1", "%s #%d duplicate dropped" % (src, b.idx))
                    continue
                seen[key] = src
                if src.startswith("0004000E"):
                    b.flags.add("u")
                b.hashes()
                title.append(b)

    def load_registry(self):
        rows = read_tsv(self.root, "metadata/registry.tsv", REG_HEAD, 9, self.diag, must_exist=False)
        rel = "metadata/registry.tsv"
        for r in rows:
            cid, tid, origin, src, state, nsha, bsha, first, last = r
            ok = (ID_RE.match(cid) and TID_RE.match(tid) and origin in ("u", "a") and TID_RE.match(src)
                  and state in ("active", "retired") and SHA16_RE.match(nsha) and SHA16_RE.match(bsha)
                  and (first == "pending" or DBVER_RE.match(first))
                  and (last in ("-", "pending") or DBVER_RE.match(last))
                  and (state == "active") == (last == "-"))
            if not ok:
                self.diag.err(tid, cid, "M2", "bad registry row")
            if cid in self.reg:
                self.diag.err(tid, cid, "M2", "duplicate registry id")
            self.reg[cid] = r
        self.registry = rows
        check_sorted(rows, lambda r: (r[1], r[0]), rel, self.diag)

    def load_own(self, kind):
        sub = "overrides" if kind == "o" else "additions"
        d = os.path.join(self.root, sub)
        out = {}
        for fn in sorted(os.listdir(d)) if os.path.isdir(d) else []:
            if fn.startswith("."):
                continue
            if not FILE_RE.match(fn):
                self.diag.err(sub + "/" + fn, None, "F1", "bad file name")
                continue
            tid = fn[:16]
            text = check_text(read_bytes(os.path.join(d, fn)), tid, self.diag, True)
            if text is None:
                continue
            blocks = parse_cheats(text, kind, tid, self.diag)
            for b in blocks:
                b.tid = b.src = tid
                b.origin = kind
                b.cid = b.dirs.get("id")
                b.hashes()
            out[tid] = blocks
        return out

    def load_meta(self):
        diag = self.diag
        rel = "metadata/status.tsv"
        rows = read_tsv(self.root, rel, STATUS_HEAD, 5, diag)
        check_sorted(rows, lambda r: r[0], rel, diag)
        for cid, st, date, ref, note in rows:
            if st not in STATUS or not valid_date(date) or not (ref == "-" or REF_RE.match(ref)) or len(note) > NOTE_MAX:
                diag.err(rel, cid, "M2", "bad status row")
            if st == "Verified" and ref == "-":
                diag.err(rel, cid, "M3", "Verified without ref")
            if not note.isascii():
                diag.warn(rel, cid, "P1", "non-ASCII note")
            if cid in self.status:
                diag.err(rel, cid, "M2", "duplicate status row")
            self.status[cid] = st
        rel = "metadata/attributes.tsv"
        rows = read_tsv(self.root, rel, ATTR_HEAD, 3, diag)
        check_sorted(rows, lambda r: (r[0], r[1], r[2]), rel, diag)
        for key0, key, val in rows:
            if key == "tmdmap":
                m = re.match(r"^(\d{1,5})=(\d{1,2}\.\d{1,2})$", val)
                if not TID_RE.match(key0) or not m:
                    diag.err(rel, key0, "M2", "bad tmdmap row")
                self.attrs.setdefault(key0, {}).setdefault("tmdmap", []).append(val)
                continue
            ok = {"ver": lambda v: v == "any" or MM_RE.match(v), "cat": lambda v: v in CATS,
                  "keys": lambda v: v in ("0", "1")}.get(key)
            if not ID_RE.match(key0) or not ok or not ok(val):
                diag.err(rel, key0, "M2", "bad attribute row")
                continue
            if key in self.attrs.setdefault(key0, {}):
                diag.err(rel, key0, "M2", "repeated attribute %s" % key)
            self.attrs[key0][key] = val
        rel = "disabled/disabled.tsv"
        rows = read_tsv(self.root, rel, DIS_HEAD, 6, diag)
        check_sorted(rows, lambda r: (r[0], r[1]), rel, diag)
        for r in rows:
            tid, cid, base, reason, date, note = r
            ok = (TID_RE.match(tid) and (cid == "*" and base == "-" or ID_RE.match(cid) and BASE_RE.match(base))
                  and reason in REASONS and valid_date(date) and len(note) <= NOTE_MAX)
            if not ok:
                diag.err(rel, cid, "M2", "bad disabled row")
            if not note.isascii():
                diag.warn(rel, cid, "P1", "non-ASCII note")
            if (tid, cid) in self.disabled:
                diag.err(rel, cid, "M2", "duplicate disabled row")
            self.disabled[(tid, cid)] = r
        rel = "metadata/categories.tsv"
        rows = read_tsv(self.root, rel, CAT_HEAD, 3, diag)
        check_sorted(rows, lambda r: int(r[0]) if r[0].isdigit() else -1, rel, diag)
        for order, cat, rx in rows:
            try:
                self.categories.append((cat, re.compile(rx)))
            except re.error:
                diag.err(rel, None, "M2", "bad regex for %s" % cat)
                continue
            if cat not in CATS or not order.isdigit():
                diag.err(rel, None, "M2", "bad category row")
        path = os.path.join(self.root, "metadata", "db.json")
        if os.path.exists(path):
            self.db = json.loads(read_bytes(path).decode("utf-8"))
        path = os.path.join(self.up, "SOURCE.json")
        if os.path.exists(path):
            self.source = json.loads(read_bytes(path).decode("utf-8"))

    def load(self):
        self.load_upstream()
        self.load_registry()
        self.overrides = self.load_own("o")
        self.additions = self.load_own("a")
        self.load_meta()
        return self

    # -- lookups
    def assign_ids(self):
        """Look upstream entries up in the registry. Never derives an ID."""
        index = {}
        for r in self.registry:
            if r[4] == "active" and r[2] == "u":
                index[(r[1], r[5], r[6])] = r[0]
        used = set()
        for tid, blocks in self.titles.items():
            for b in blocks:
                b.cid = index.get((tid, b.nsha, b.bsha))
                if b.cid is None:
                    self.diag.err(tid, None, "R1", "%s #%d not in the registry (run reconcile)" % (b.src, b.idx))
                else:
                    used.add(b.cid)
        for r in self.registry:
            if r[4] == "active" and r[2] == "u" and r[0] not in used:
                self.diag.err(r[1], r[0], "R1", "active registry id has no upstream entry (run reconcile)")

    def title_disabled(self, tid):
        return (tid, "*") in self.disabled

    def is_disabled(self, tid, cid):
        return self.title_disabled(tid) or (tid, cid) in self.disabled


# ---------------------------------------------------------------- effective set

class Cheat:
    __slots__ = ("tid", "cid", "name", "code", "S", "ver", "cat", "flags", "cost", "origin", "block")


def category(model, nname):
    low = nname.casefold()
    for cat, rx in model.categories:
        if rx.search(low):
            return cat
    return "other"


def effective(model):
    """Validate and return {tid: [Cheat]} for the device DB, plus raw-upstream issues by id."""
    diag = model.diag
    model.assign_ids()
    regs = model.reg
    # own-file structure and references
    seen_ids = {}
    for kind, files in (("o", model.overrides), ("a", model.additions)):
        for tid, blocks in files.items():
            for b in blocks:
                check_dirs(b, kind, tid, diag)
                cid = b.cid
                if cid:
                    if (kind, cid) in seen_ids:
                        diag.err(tid, cid, "S4", "duplicate *id")
                    seen_ids[(kind, cid)] = tid
                    r = regs.get(cid)
                    if r is None or r[1] != tid or (kind == "a" and r[2] != "a"):
                        diag.err(tid, cid, "S4", "*id unknown or of another title")
                    elif r[4] == "retired":
                        diag.err(tid, cid, "V2", "references a retired id")
                    elif kind == "o" and b.dirs.get("base") and b.dirs["base"] != "%s/%s" % (r[6], r[5]):
                        diag.err(tid, cid, "V1", "*base is stale (run rebase)")
                if not b.code and not (kind == "o" and "keep-code" in b.dirs):
                    diag.err(tid, cid, "S2", "header without code")
                if kind == "o" and "keep-code" in b.dirs and b.code:
                    diag.err(tid, cid, "S4", "*keep-code with code lines")
    # metadata references
    for cid in sorted(set(model.status) | {k for k in model.attrs if ID_RE.match(k)}):
        r = regs.get(cid)
        if r is None:
            diag.err("metadata", cid, "M1", "unknown id")
        elif r[4] == "retired":
            diag.err("metadata", cid, "V2", "references a retired id")
    for (tid, cid), row in sorted(model.disabled.items()):
        if cid == "*":
            continue
        r = regs.get(cid)
        if r is None or r[1] != tid:
            diag.err(tid, cid, "M1", "disabled id unknown for this title")
        elif r[4] == "retired":
            diag.err(tid, cid, "V2", "disabled row references a retired id")
        elif row[2] != "%s/%s" % (r[6], r[5]):
            diag.err(tid, cid, "V1", "disabled base is stale (run rebase)")
    # assemble
    ov = {}
    for tid, blocks in model.overrides.items():
        for b in blocks:
            if b.cid:
                ov[(tid, b.cid)] = b
    out = {}
    raw = {}
    tids = sorted(set(model.titles) | set(model.additions))
    for tid in tids:
        items = []
        for b in model.titles.get(tid, []):
            issues = []
            check_name(b, issues)
            check_code(b, False, tid, b.cid, issues)
            raw[(tid, b.cid, b.src, b.idx)] = issues
            o = ov.get((tid, b.cid))
            items.append((b, o))
        for b in model.additions.get(tid, []):
            items.append((b, ov.get((tid, b.cid))))
        cheats = []
        for b, o in items:
            cid = b.cid
            if cid is None:
                continue
            name = o.nname if o else b.nname
            code = b.code if (o is None or "keep-code" in o.dirs) else o.code
            src_block = o if (o and "keep-code" not in o.dirs) else b
            own = src_block.origin != "u"
            issues = []
            nb = Block(o.name if o else b.name, 0)
            nb.code = code
            check_name(nb, issues)
            cost = check_code(nb, own, tid, cid, issues)
            off = model.is_disabled(tid, cid)
            for level, rule, detail in issues:
                if off and level == "ERROR":
                    diag.info(tid, cid, rule, "(disabled) " + detail)
                else:
                    diag.add(level, tid, cid, rule, detail)
            st = model.status.get(cid, "Unverified")
            if off or STATUS.get(st, "U") is None:
                continue
            c = Cheat()
            c.tid, c.cid, c.name, c.origin, c.block = tid, cid, name, b.origin, b
            c.code = [x.upper() for x in code]
            c.S = STATUS.get(st) or "U"
            at = model.attrs.get(cid, {})
            ver = parse_ver(name)
            dv = (o.dirs.get("ver") if o else None) or b.dirs.get("ver")
            if dv:
                ver = dv
            ver = at.get("ver", ver)
            c.ver = "-" if ver == "any" else ver
            c.cat = at.get("cat") or category(model, name)
            flags = set(b.flags)
            m = re.match(r"^\(([^)]*)\)", name)
            keys = any(op_of(x)[0] == 0xDD for x in code) or bool(m and KEYS_RE.search(m.group(1)))
            if "keys" in at:
                keys = at["keys"] == "1"
            if keys:
                flags.add("b")
            c.flags = flags
            c.cost = cost
            cheats.append(c)
        # N5 / D2
        by_name = {}
        by_body = {}
        for c in cheats:
            by_name.setdefault(c.name, set()).add(norm_body(c.code))
            by_body.setdefault(norm_body(c.code), set()).add(c.name)
        for c in cheats:
            if len(by_name[c.name]) > 1:
                c.flags.add("d")
        for name, bodies in by_name.items():
            if len(bodies) > 1:
                diag.warn(tid, None, "N5", "a name is used by %d different codes" % len(bodies))
        for body, names in by_body.items():
            if len(names) > 1:
                diag.warn(tid, None, "D2", "same code under %d names" % len(names))
        if len(cheats) > MAX_TITLE_CHEATS:
            diag.err(tid, None, "L1", "%d cheats" % len(cheats))
        if cheats:
            out[tid] = cheats
    return out, raw


# ---------------------------------------------------------------- device DB

def block_text(model, tid, cheats):
    lines = []
    tm = model.attrs.get(tid, {}).get("tmdmap")
    if tm:
        lines.append("#tmdmap " + ",".join(tm))
    for c in cheats:
        fl = "".join(f for f in "bud" if f in c.flags) or "-"
        lines.append("@%s\t%s\t%s\t%s\t%s\t%d\t%s" % (c.cid, c.S, c.ver, c.cat, fl, c.cost, c.name))
        lines.extend(c.code)
    return "".join(l + "\n" for l in lines).encode("utf-8")


def build_db(model, eff, db_version, commit):
    diag = model.diag
    tids = sorted(eff, key=lambda t: int(t, 16))
    blocks = []
    for tid in tids:
        data = block_text(model, tid, eff[tid])
        if len(data) > MAX_BLOCK:
            diag.err(tid, None, "L1", "block of %d bytes" % len(data))
        blocks.append(data)
    h = hashlib.sha256()
    for tid, data in zip(tids, blocks):
        h.update(struct.pack("<Q", int(tid, 16)) + data)
    content = h.digest()
    off = HDR.size + IDX.size * len(tids)
    shared = {}
    index = []
    body = []
    for tid, data in zip(tids, blocks):
        if data not in shared:
            comp = zlib.compress(data, 9)
            if len(comp) > MAX_CBLOCK:
                diag.err(tid, None, "L1", "compressed block of %d bytes" % len(comp))
            shared[data] = (off, len(comp))
            body.append(comp)
            off += len(comp)
        else:
            diag.info(tid, None, "D3", "identical to another title, stored once")
        o, clen = shared[data]
        index.append(IDX.pack(int(tid, 16), o, clen, len(data)))
    count = sum(len(eff[t]) for t in tids)
    if len(tids) * IDX.size > MAX_INDEX:
        diag.err("-", None, "L1", "%d titles" % len(tids))
    if len(db_version) > 16 or len(commit) != 40:
        raise Fail("bad db_version or upstream commit for the header")
    head = HDR.pack(MAGIC, SCHEMA, 0, len(tids), count, db_version.encode("ascii"), commit.encode("ascii"),
                    content, HDR.size)
    return head + b"".join(index) + b"".join(body), content.hex()


def read_db(data):
    """Parse a device DB. Returns (header dict, [(tid, block bytes)])."""
    if len(data) < HDR.size:
        raise Fail("truncated header")
    magic, schema, flags, nt, nc, ver, commit, content, ioff = HDR.unpack_from(data, 0)
    if magic != MAGIC or schema != SCHEMA:
        raise Fail("bad magic or schema")
    hd = {"titles": nt, "cheats": nc, "db_version": ver.rstrip(b"\0").decode("ascii"),
          "commit": commit.decode("ascii"), "content_sha256": content.hex(), "flags": flags}
    out = []
    h = hashlib.sha256()
    last = -1
    for i in range(nt):
        tid, off, clen, ulen = IDX.unpack_from(data, ioff + i * IDX.size)
        if tid <= last:
            raise Fail("index not sorted")
        last = tid
        blk = zlib.decompress(data[off:off + clen])
        if len(blk) != ulen:
            raise Fail("block length")
        out.append(("%016X" % tid, blk))
        h.update(struct.pack("<Q", tid) + blk)
    if h.hexdigest() != hd["content_sha256"]:
        raise Fail("content_sha256 mismatch")
    return hd, out


def parse_block(blk):
    """Records of one uncompressed block: (tmdmap list, [(fields, code lines)])."""
    tm = []
    recs = []
    for line in blk.decode("utf-8").split("\n"):
        if not line:
            continue
        if line.startswith("#tmdmap "):
            tm = line[8:].split(",")
        elif line.startswith("@"):
            recs.append((line[1:].split("\t", 6), []))
        else:
            recs[-1][1].append(line)
    return tm, recs


# ---------------------------------------------------------------- commands: upstream import

def git(checkout, *args, data=None):
    p = subprocess.run(["git", "-C", checkout, "-c", "core.autocrlf=false", "-c", "core.eol=lf"] + list(args),
                       input=data, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if p.returncode:
        raise Fail("git %s: %s" % (args[0], p.stderr.decode("utf-8", "replace").strip()))
    return p.stdout


def blobs(checkout, commit, paths):
    """Blob bytes for path list via one git cat-file --batch (no eol conversion)."""
    req = "".join("%s:%s\n" % (commit, p) for p in paths).encode("utf-8")
    out = git(checkout, "cat-file", "--batch", data=req)
    res = {}
    pos = 0
    for p in paths:
        nl = out.index(b"\n", pos)
        head = out[pos:nl].split()
        if len(head) != 3 or head[1] != b"blob":
            raise Fail("not a blob: %s" % p)
        size = int(head[2])
        res[p] = out[nl + 1:nl + 1 + size]
        pos = nl + 1 + size + 1
    return res


def is_gpl3(data):
    return b"GNU GENERAL PUBLIC LICENSE" in data and b"Version 3, 29 June 2007" in data


def sums_text(files):
    return "".join("%s  %s\n" % (sha(files[p]), p) for p in sorted(files, key=bkey))


def cmd_import(args, root):
    up = os.path.join(root, "upstream")
    files = {}
    if args.no_git:
        src = args.src
        d = os.path.join(src, "3ds")
        for fn in sorted(os.listdir(d)):
            if os.path.isfile(os.path.join(d, fn)):
                files["3ds/" + fn] = read_bytes(os.path.join(d, fn))
        for p in ("LICENSE", "README.md"):
            files[p] = read_bytes(os.path.join(src, p))
            if b"\r\n" in files[p]:
                raise Fail("%s has CRLF; upstream stores it LF (checkout converted it?)" % p)
        commit = args.commit
        if not re.match(r"^[0-9a-f]{40}$", commit or ""):
            raise Fail("--no-git needs --commit <40 hex>")
        cdate = args.commit_date or "-"
        cpath = os.path.join(up, "CONTRIBUTORS.txt")
        files["CONTRIBUTORS.txt"] = read_bytes(cpath) if os.path.exists(cpath) else b""
        print("WARN: --no-git keeps the existing CONTRIBUTORS.txt")
    else:
        co = args.src
        commit = git(co, "rev-parse", "--verify", (args.commit or "HEAD") + "^{commit}").decode().strip()
        ct = int(git(co, "show", "-s", "--format=%ct", commit).decode().strip())
        cdate = datetime.datetime.fromtimestamp(ct, datetime.timezone.utc).date().isoformat()
        names = []
        for ent in git(co, "ls-tree", "-r", "-z", "--full-tree", commit, "3ds").split(b"\0"):
            if not ent:
                continue
            meta, path = ent.split(b"\t", 1)
            path = path.decode("utf-8")
            if meta.split()[1] == b"blob" and path.count("/") == 1:
                names.append(path)
            else:
                print("WARN: skipped %s" % path)
        files = blobs(co, commit, names + ["LICENSE", "README.md"])
        log = git(co, "-c", "i18n.logOutputEncoding=UTF-8", "log", "--format=%an", commit, "--", "3ds")
        authors = sorted({a for a in log.split(b"\n") if a.strip()})
        files["CONTRIBUTORS.txt"] = b"".join(a + b"\n" for a in authors)
    lic = os.path.join(root, "LICENSE")
    if os.path.exists(lic):
        if read_bytes(lic) != files["LICENSE"]:
            raise Fail("upstream LICENSE differs from cheats/LICENSE; refusing the import")
    else:
        if not is_gpl3(files["LICENSE"]):
            raise Fail("upstream LICENSE is not GPLv3 text")
        write_bytes(lic, files["LICENSE"])
    # Keep every replaced tree, one folder per commit, for reconcile pass 3. A repeated
    # import of the same commit or an import before reconcile then loses no old code.
    old = os.path.join(up, "3ds")
    if os.path.isdir(old):
        sj = os.path.join(up, "SOURCE.json")
        oldc = json.loads(read_bytes(sj).decode("utf-8")).get("commit", "") if os.path.exists(sj) else ""
        oldc = oldc if re.match(r"^[0-9a-f]{40}$", oldc) else "unknown"
        prev = os.path.join(root, "build", "prev-upstream", oldc, "3ds")
        if oldc != commit and (oldc == "unknown" or not os.path.isdir(prev)):
            os.makedirs(prev, exist_ok=True)
            for fn in os.listdir(old):
                write_bytes(os.path.join(prev, fn), read_bytes(os.path.join(old, fn)))
        keep = {p[4:] for p in files if p.startswith("3ds/")}
        for fn in os.listdir(old):
            if fn not in keep:
                os.remove(os.path.join(old, fn))
    for p, data in files.items():
        write_bytes(os.path.join(up, *p.split("/")), data)
    write_text(os.path.join(up, "SHA256SUMS"), sums_text(files))
    srcj = {"url": args.url, "commit": commit, "commit_date": cdate, "imported": args.date or today(),
            "path": "3ds/", "license": "GPL-3.0"}
    write_text(os.path.join(up, "SOURCE.json"), json.dumps(srcj, indent=1) + "\n")
    print("imported %d files from %s" % (sum(1 for p in files if p.startswith("3ds/")), commit[:7]))
    return 0


def check_sums(root, diag):
    """M4."""
    up = os.path.join(root, "upstream")
    path = os.path.join(up, "SHA256SUMS")
    if not os.path.exists(path):
        diag.err("upstream", None, "M4", "SHA256SUMS missing")
        return
    listed = {}
    for line in read_bytes(path).decode("utf-8").splitlines():
        h, _, p = line.partition("  ")
        listed[p] = h
    present = {"3ds/" + f for f in os.listdir(os.path.join(up, "3ds"))} if os.path.isdir(os.path.join(up, "3ds")) else set()
    present |= {f for f in os.listdir(up) if os.path.isfile(os.path.join(up, f))} - {"SHA256SUMS", "SOURCE.json"}
    for p in sorted(present | set(listed)):
        fp = os.path.join(up, *p.split("/"))
        if p not in listed:
            diag.err("upstream", None, "M4", "%s not listed" % p)
        elif not os.path.exists(fp):
            diag.err("upstream", None, "M4", "%s missing" % p)
        elif sha(read_bytes(fp)) != listed[p]:
            diag.err("upstream", None, "M4", "%s does not match" % p)


# ---------------------------------------------------------------- reconcile / mint

def similar(old, new):
    if len(old) == len(new) and [op_of(x)[0] for x in old] == [op_of(x)[0] for x in new]:
        return True
    ns = set(new)
    return sum(1 for x in old if x in ns) * 2 >= len(old) > 0


def write_registry(root, rows):
    rows.sort(key=lambda r: (r[1], r[0]))
    write_tsv(root, "metadata/registry.tsv", REG_HEAD, rows)


def write_status_rows(root, rows):
    rows.sort(key=lambda r: r[0])
    write_tsv(root, "metadata/status.tsv", STATUS_HEAD, rows)


def cmd_reconcile(args, root):
    diag = Diag()
    m = Model(root, diag)
    m.load_upstream()
    m.load_registry()
    prev_dir = args.prev or os.path.join(root, "build", "prev-upstream")
    prev = {}
    # prev_dir/3ds (as given with --prev) and every prev_dir/<commit>/3ds kept by import
    dirs = [prev_dir] if os.path.isdir(os.path.join(prev_dir, "3ds")) else []
    if os.path.isdir(prev_dir):
        dirs += [os.path.join(prev_dir, d) for d in sorted(os.listdir(prev_dir))
                 if os.path.isdir(os.path.join(prev_dir, d, "3ds"))]
    for pd in dirs:
        pm = Model(root, Diag(), upstream_dir=pd)
        pm.load_upstream()
        for tid, blocks in pm.titles.items():
            for b in blocks:
                prev[(tid, b.nsha, b.bsha)] = [x.upper() for x in b.code]
    if not dirs:
        print("WARN: no previous upstream at %s; code fixes get new IDs" % prev_dir)
    rows = [list(r) for r in m.registry]
    taken = {r[0] for r in rows}
    srows = read_tsv(root, "metadata/status.tsv", STATUS_HEAD, 5, diag, must_exist=False)
    status = {r[0]: r for r in srows}
    date = args.date or today()
    rep = {"exact": 0, "rename": 0, "fix": 0, "new": 0, "retired": 0, "reset": 0}
    # A row retired in this unreleased cycle never shipped as retired: it may match again.
    active = {}
    for r in rows:
        if r[2] == "u" and (r[4] == "active" or r[8] == "pending"):
            active.setdefault(r[1], []).append(r)
    for tid in sorted(set(m.titles) | set(active)):
        new = list(m.titles.get(tid, []))
        old = sorted(active.get(tid, []), key=lambda r: r[4] != "active")
        # pass 1: exact
        idx = {}
        for r in old:
            idx.setdefault((r[5], r[6]), []).append(r)
        rest = []
        for b in new:
            cand = idx.get((b.nsha, b.bsha))
            if cand:
                r = cand.pop(0)
                old.remove(r)
                r[3], r[4], r[8] = b.src, "active", "-"
                rep["exact"] += 1
            else:
                rest.append(b)
        new = rest
        # pass 2: rename (same unique body)
        cn = {}
        co = {}
        for b in new:
            cn[b.bsha] = cn.get(b.bsha, 0) + 1
        for r in old:
            co[r[6]] = co.get(r[6], 0) + 1
        rest = []
        for b in new:
            if cn[b.bsha] == 1 and co.get(b.bsha) == 1:
                r = next(x for x in old if x[6] == b.bsha)
                old.remove(r)
                r[5], r[3], r[4], r[8] = b.nsha, b.src, "active", "-"
                rep["rename"] += 1
            else:
                rest.append(b)
        new = rest
        # pass 3: code fix (same unique name, similar body)
        cn = {}
        co = {}
        for b in new:
            cn[b.nsha] = cn.get(b.nsha, 0) + 1
        for r in old:
            co[r[5]] = co.get(r[5], 0) + 1
        rest = []
        for b in new:
            r = next((x for x in old if x[5] == b.nsha), None) if cn[b.nsha] == 1 and co.get(b.nsha) == 1 else None
            oldcode = prev.get((tid, r[5], r[6])) if r else None
            if r and oldcode is None:
                print("WARN %s %s old code unavailable; minted a new ID" % (tid, r[0]))
            if r and oldcode is not None and similar(oldcode, [x.upper() for x in b.code]):
                old.remove(r)
                r[6], r[3], r[4], r[8] = b.bsha, b.src, "active", "-"
                rep["fix"] += 1
                s = status.get(r[0])
                if s and s[1] != "Unverified":
                    status[r[0]] = [r[0], "Unverified", date, "-", "code changed upstream"]
                    rep["reset"] += 1
            else:
                rest.append(b)
        # mint
        for b in rest:
            cid = mint_id(tid, b.nname, b.body(), taken)
            taken.add(cid)
            rows.append([cid, tid, "u", b.src, "active", b.nsha, b.bsha, "pending", "-"])
            rep["new"] += 1
        for r in old:
            if r[4] == "active":
                r[4], r[8] = "retired", "pending"
                rep["retired"] += 1
    # additions: retire IDs whose block is gone, revive unreleased retirements that are back
    adds = m.load_own("a")
    present = {(t, b.cid) for t, bl in adds.items() for b in bl if b.cid}
    for r in rows:
        if r[2] == "a" and r[4] == "active" and (r[1], r[0]) not in present:
            r[4], r[8] = "retired", "pending"
            rep["retired"] += 1
        elif r[2] == "a" and r[4] == "retired" and r[8] == "pending" and (r[1], r[0]) in present:
            r[4], r[8] = "active", "-"
    write_registry(root, rows)
    if os.path.exists(os.path.join(root, "metadata", "status.tsv")) or status:
        write_status_rows(root, list(status.values()))
    print("reconcile: " + ", ".join("%s %d" % kv for kv in rep.items()))
    for i in diag.items:
        if i[0] != "INFO":
            print("%s %s %s %s %s" % i)
    return 0


def cmd_mint(args, root):
    diag = Diag()
    m = Model(root, diag)
    m.load_registry()
    rows = [list(r) for r in m.registry]
    taken = {r[0] for r in rows}
    d = os.path.join(root, "additions")
    n = 0
    for fn in sorted(os.listdir(d)) if os.path.isdir(d) else []:
        if not FILE_RE.match(fn):
            continue
        tid = fn[:16]
        path = os.path.join(d, fn)
        text = read_bytes(path).decode("utf-8")
        blocks = parse_cheats(text, "a", tid, diag)
        lines = text.split("\n")
        inserts = []
        for b in blocks:
            if "id" in b.dirs:
                continue
            b.hashes()
            cid = mint_id(tid, b.nname, b.body(), taken)
            taken.add(cid)
            rows.append([cid, tid, "a", tid, "active", b.nsha, b.bsha, "pending", "-"])
            inserts.append((b.line, "*id " + cid))
            n += 1
        for ln, line in sorted(inserts, reverse=True):
            lines.insert(ln, line)
        if inserts:
            write_text(path, "\n".join(lines))
    write_registry(root, rows)
    print("minted %d addition IDs" % n)
    return 0


# ---------------------------------------------------------------- override / rebase

def upstream_entry(m, cid):
    r = m.reg.get(cid)
    if r is None or r[2] != "u" or r[4] != "active":
        raise Fail("%s is not an active upstream id" % cid)
    for b in m.titles.get(r[1], []):
        if b.nsha == r[5] and b.bsha == r[6]:
            return r, b
    raise Fail("%s: upstream entry not found (run reconcile)" % cid)


def copy_lines(b):
    return ["# upstream copy:", "# [%s]" % b.name] + ["# " + c.upper() for c in b.code]


def cmd_override(args, root):
    m = Model(root, Diag())
    m.load_upstream()
    m.load_registry()
    r, b = upstream_entry(m, args.id)
    path = os.path.join(root, "overrides", r[1] + ".txt")
    text = read_bytes(path).decode("utf-8") if os.path.exists(path) else ""
    if re.search(r"(?m)^\*id %s$" % args.id, text):
        raise Fail("an override for %s already exists" % args.id)
    blk = ["[%s]" % b.nname, "*id " + args.id, "*date " + (args.date or today()),
           "*base %s/%s" % (r[6], r[5])] + copy_lines(b)
    if text and not text.endswith("\n\n"):
        text += "\n" if text.endswith("\n") else "\n\n"
    write_text(path, text + "\n".join(blk) + "\n")
    print("wrote %s: add *why and the code (or *keep-code)" % os.path.relpath(path, root))
    return 0


def drop_copy(lines):
    """Remove the "# upstream copy:" lines written by override/rebase. Other comments stay."""
    out = []
    copying = False
    for x in lines:
        t = x.strip()
        if t == "# upstream copy:":
            copying = True
            continue
        if copying and (t.startswith("# [") or COPY_LINE_RE.match(t)):
            continue
        copying = False
        out.append(x)
    return out


def cmd_rebase(args, root):
    m = Model(root, Diag())
    m.load_upstream()
    m.load_registry()
    r = m.reg.get(args.id)
    if r is None or r[4] != "active":
        raise Fail("%s is not an active id" % args.id)
    base = "%s/%s" % (r[6], r[5])
    done = 0
    path = os.path.join(root, "overrides", r[1] + ".txt")
    if os.path.exists(path):
        _, b = upstream_entry(m, args.id)
        lines = read_bytes(path).decode("utf-8").split("\n")
        out = []
        i = 0
        while i < len(lines):
            line = lines[i]
            if line.strip() == "*id " + args.id:
                # this block: from its header (already in out) to the next header
                j = i
                while j < len(lines) and not lines[j].strip().startswith("["):
                    j += 1
                body = drop_copy(lines[i:j])
                body = ["*base " + base if x.strip().startswith("*base ") else x for x in body]
                k = max(n for n, x in enumerate(body) if x.strip().startswith("*")) + 1
                trail = []
                while body and body[-1] == "":
                    trail.append(body.pop())
                out.extend(body[:k] + copy_lines(b) + body[k:] + trail)
                i = j
                done += 1
                continue
            out.append(line)
            i += 1
        write_text(path, "\n".join(out))
    rows = read_tsv(root, "disabled/disabled.tsv", DIS_HEAD, 6, Diag(), must_exist=False)
    hit = False
    for row in rows:
        if row[1] == args.id:
            row[2] = base
            hit = True
            done += 1
    if hit:
        write_tsv(root, "disabled/disabled.tsv", DIS_HEAD, rows)
    if not done:
        raise Fail("no override or disabled row for %s" % args.id)
    print("rebased %s (%d place%s)" % (args.id, done, "" if done == 1 else "s"))
    return 0


# ---------------------------------------------------------------- validate / build / check / release

def run_validate(root, diag=None):
    diag = diag or Diag()
    m = Model(root, diag).load()
    check_sums(root, diag)
    eff, raw = effective(m)
    # upstream/ stays pristine: a title disabled with "*" waives its file-level errors
    for i, item in enumerate(diag.items):
        level, tid = item[0], item[1]
        key = fold_tid(tid) if isinstance(tid, str) and TID_RE.match(tid or "") else tid
        if level == "ERROR" and item[3] in ("F2", "S1", "S2", "S3", "R1") and m.title_disabled(key):
            diag.items[i] = ("INFO", tid, item[2], item[3], "(disabled title) " + item[4])
    for path in sorted_changelog_lines(root):
        if not path.isascii() and not path.startswith("## "):
            diag.warn("metadata/CHANGELOG.md", None, "P1", "non-ASCII line")
    return m, eff, raw


def sorted_changelog_lines(root):
    p = os.path.join(root, "metadata", "CHANGELOG.md")
    if not os.path.exists(p):
        return []
    return read_bytes(p).decode("utf-8", "replace").split("\n")


def report(diag, quiet_warn=False):
    for level, tid, cid, rule, detail in diag.items:
        if level == "ERROR" or (level == "WARN" and not quiet_warn):
            print("%s %s %s %s %s" % (level, tid, cid, rule, detail))
    counts = {}
    for i in diag.items:
        counts[(i[0], i[3])] = counts.get((i[0], i[3]), 0) + 1
    if counts:
        print("summary: " + ", ".join("%s %s %d" % (k[0], k[1], v) for k, v in sorted(counts.items())))


def suggest_rows(m, raw, date):
    rows = []
    for (tid, cid, src, idx), issues in sorted(raw.items(), key=lambda kv: (kv[0][0], kv[0][1] or "")):
        errs = [x for x in issues if x[0] == "ERROR"]
        if not errs or cid is None:
            continue
        prio = ["C1", "C2", "C3", "C4", "C5", "C7"]
        errs.sort(key=lambda x: prio.index(x[1]) if x[1] in prio else 99)
        rule, detail = errs[0][1], errs[0][2]
        reason = RULE_REASON.get(rule, "other")
        if tid.startswith("00040010"):
            continue
        r = m.reg[cid]
        rows.append([tid, cid, "%s/%s" % (r[6], r[5]), reason, date, "%s %s #%d: %s" % (rule, src, idx, detail)])
    for tid in sorted(m.titles):
        if tid.startswith("00040010"):
            rows.append([tid, "*", "-", "system-title", date, "system applet, not launched by Peel"])
    rows.sort(key=lambda r: (r[0], r[1]))
    return rows


def cmd_validate(args, root):
    diag = Diag()
    m, eff, raw = run_validate(root, diag)
    if args.suggest_disabled:
        for r in suggest_rows(m, raw, args.date or today()):
            print("\t".join(r))
        return 0
    report(diag, args.quiet)
    n = len(diag.errors())
    print("validate: %d error(s), %d titles, %d cheats" % (n, len(eff), sum(len(v) for v in eff.values())))
    return 1 if n else 0


def dbver(m):
    v = m.db.get("db_version", "")
    return v if DBVER_RE.match(v or "") else "00000000.0"


def cmd_build(args, root):
    diag = Diag()
    m, eff, _ = run_validate(root, diag)
    commit = m.source.get("commit", "0" * 40)
    try:
        data, content = build_db(m, eff, dbver(m), commit)
    except Fail as e:
        diag.err("-", None, "L1", str(e))
    errs = diag.errors()
    if errs:
        for e in errs:
            print("%s %s %s %s" % (e[1], e[2], e[3], e[4]))
        print("build: %d error(s), nothing written" % len(errs))
        return 1
    out = args.out or os.path.join(root, "build", "cheats.db")
    write_bytes(out, data)
    print("build: %s, %d bytes, %d titles, %d cheats, content %s" % (
        out, len(data), len(eff), sum(len(v) for v in eff.values()), content))
    return 0


def check_license(root, shipped, diag):
    """M5."""
    a = os.path.join(root, "LICENSE")
    b = os.path.join(root, "upstream", "LICENSE")
    if not (os.path.exists(a) and os.path.exists(b) and os.path.exists(shipped)):
        diag.err("LICENSE", None, "M5", "licence file missing")
        return
    if not (read_bytes(a) == read_bytes(b) == read_bytes(shipped)):
        diag.err("LICENSE", None, "M5", "licence files differ")


def notice_date(path):
    text = read_bytes(path).decode("utf-8")
    pos = text.find("Sharkive")
    if pos < 0:
        return None, text
    m = NOTICE_RE.search(text, pos)
    return (m, text)


def ver_date(v):
    return "%s-%s-%s" % (v[0:4], v[4:6], v[6:8])


def cmd_check(args, root):
    diag = Diag()
    m, eff, _ = run_validate(root, diag)
    check_license(root, args.shipped_license, diag)
    ver = dbver(m)
    for path in args.notices or []:
        mm, _ = notice_date(path)
        if not mm or mm.group(2) != ver_date(ver):
            diag.err(path, None, "M6", "Sharkive 'last modified' date must be %s" % ver_date(ver))
    commit = m.source.get("commit", "")
    if m.db.get("upstream_commit") != commit:
        diag.err("metadata/db.json", None, "M2", "upstream_commit differs from upstream/SOURCE.json")
    try:
        built, content = build_db(m, eff, ver, commit or "0" * 40)
    except Fail as e:
        diag.err("-", None, "L1", str(e))
        built, content = b"", ""
    shipped = read_bytes(args.device_db) if os.path.exists(args.device_db) else b""
    try:
        hd, _ = read_db(shipped)
    except Fail as e:
        diag.err("device-db", None, "DB", "unreadable: %s" % e)
        hd = {}
    pending = any("pending" in (r[7], r[8]) for r in m.registry)
    if pending and hd.get("db_version") == m.db.get("db_version"):
        diag.err("metadata/registry.tsv", None, "DB", "pending rows: run release")
    if hd:
        if hd["db_version"] != ver or hd["commit"] != commit:
            diag.err("device-db", None, "DB", "header version/commit differ from db.json")
        if hd["content_sha256"] != content or m.db.get("content_sha256") != content:
            diag.err("device-db", None, "DB", "content_sha256 differs from a fresh build (run release)")
        if m.db.get("device_db_sha256") != sha(shipped):
            diag.err("device-db", None, "DB", "device_db_sha256 in db.json differs from the file")
        if hd["titles"] != len(eff) or hd["cheats"] != sum(len(v) for v in eff.values()):
            diag.err("device-db", None, "DB", "title/cheat counts differ")
    report(diag, args.quiet)
    errs = diag.errors()
    if not errs and built != shipped:
        print("zlib differs (ok)")
    print("check: %s (%d error(s))" % ("FAIL" if errs else "ok", len(errs)))
    return 1 if errs else 0


def next_version(old, date):
    d = date.replace("-", "")
    if old.startswith(d + "."):
        return "%s.%d" % (d, int(old.split(".")[1]) + 1)
    return d + ".1"


def ids_line(label, ids, always=False):
    ids = sorted(ids)
    if not ids:
        return []
    if len(ids) > 64 and not always:
        return ["- %s %d cheats" % (label, len(ids))]
    return ["- %s: %s" % (label, ", ".join(ids))]


def cmd_release(args, root):
    if not valid_date(args.date):
        raise Fail("--date must be YYYY-MM-DD")
    diag = Diag()
    m, eff, _ = run_validate(root, diag)
    lic = os.path.join(root, "LICENSE")
    if not os.path.exists(args.shipped_license) and os.path.exists(lic):
        write_bytes(args.shipped_license, read_bytes(lic))
    check_license(root, args.shipped_license, diag)
    notices = []
    for path in args.notices or []:
        nm, ntext = notice_date(path)
        if not nm:
            diag.err(path, None, "M6", "no Sharkive 'last modified' date found")
        notices.append((path, nm, ntext))
    old = dbver(m)
    ver = next_version(old, args.date)
    commit = m.source.get("commit", "")
    if not re.match(r"^[0-9a-f]{40}$", commit):
        diag.err("upstream/SOURCE.json", None, "M2", "no upstream commit")
    data = content = None
    if not diag.errors():
        try:
            data, content = build_db(m, eff, ver, commit)
        except Fail as e:
            diag.err("-", None, "L1", str(e))
    errs = diag.errors()
    if errs:
        for e in errs:
            print("%s %s %s %s" % (e[1], e[2], e[3], e[4]))
        print("release: %d error(s), nothing written" % len(errs))
        return 1
    rows = [list(r) for r in m.registry]
    added = [r[0] for r in rows if r[7] == "pending" and r[4] == "active"]
    retired = [r[0] for r in rows if r[8] == "pending"]
    for r in rows:
        r[7] = ver if r[7] == "pending" else r[7]
        r[8] = ver if r[8] == "pending" else r[8]
    write_registry(root, rows)
    sec = ["## %s — %s" % (ver, args.date),
           "- Upstream Sharkive: %s" % commit[:7],
           "- Titles %d, cheats %d" % (len(eff), sum(len(v) for v in eff.values()))]
    sec += ids_line("Added", added) + ids_line("Retired", retired)
    sec += ids_line("Overridden", [b.cid for bl in m.overrides.values() for b in bl if b.cid])
    sec += ids_line("Disabled", [k[1] for k in m.disabled if k[1] != "*"], True)
    nt = sum(1 for k in m.disabled if k[1] == "*")
    if nt:
        sec.append("- Disabled titles %d" % nt)
    sec += ids_line("Incompatible", [c for c, s in m.status.items() if s == "Incompatible"], True)
    cl = os.path.join(root, "metadata", "CHANGELOG.md")
    text = read_bytes(cl).decode("utf-8") if os.path.exists(cl) else CHANGELOG_HEAD
    write_text(cl, text.rstrip("\n") + "\n\n" + "\n".join(sec) + "\n")
    credits = os.path.join(root, "CREDITS.md")
    if os.path.exists(credits):
        ct = read_bytes(credits).decode("utf-8")
        a, b = ct.find(CREDITS_BEGIN), ct.find(CREDITS_END)
        if 0 <= a < b:
            handles = sorted({bl.dirs["by"] for v in m.additions.values() for bl in v
                              if bl.dirs.get("by") and bl.dirs["by"] != "peel"}, key=str.lower)
            body = "".join("- @%s\n" % h for h in handles) or "- none yet\n"
            ct = ct[:a + len(CREDITS_BEGIN)] + "\n" + body + ct[b:]
            write_text(credits, ct)
    write_bytes(args.device_db, data)
    m.db.update({"schema": SCHEMA, "db_version": ver, "upstream_commit": commit,
                 "device_db_sha256": sha(data), "content_sha256": content})
    dbj = {k: m.db[k] for k in ("schema", "db_version", "upstream_commit", "device_db_sha256", "content_sha256")}
    write_text(os.path.join(root, "metadata", "db.json"), json.dumps(dbj, indent=1) + "\n")
    for path, nm, ntext in notices:
        write_text(path, ntext[:nm.start(2)] + ver_date(ver) + ntext[nm.end(2):])
    print("release %s: %d bytes, %d titles, %d cheats, sha256 %s" % (
        ver, len(data), len(eff), sum(len(v) for v in eff.values()), sha(data)))
    return 0


def cmd_stats(args, root):
    diag = Diag()
    m, eff, raw = run_validate(root, diag)
    cheats = [c for v in eff.values() for c in v]
    up = sum(len(v) for v in m.titles.values())
    print("upstream files %d, upstream titles %d, upstream cheats %d" % (
        len(os.listdir(os.path.join(m.up, "3ds"))), len(m.titles), up))
    print("additions %d, overrides %d" % (sum(len(v) for v in m.additions.values()),
                                          sum(len(v) for v in m.overrides.values())))
    reasons = {}
    for (tid, cid), r in m.disabled.items():
        k = ("title " if cid == "*" else "") + r[3]
        reasons[k] = reasons.get(k, 0) + 1
    print("disabled rows: " + (", ".join("%s %d" % kv for kv in sorted(reasons.items())) or "none"))
    print("device titles %d, device cheats %d" % (len(eff), len(cheats)))
    for key, fn in (("status", lambda c: c.S), ("category", lambda c: c.cat), ("version", lambda c: "any" if c.ver == "-" else "tagged")):
        cnt = {}
        for c in cheats:
            cnt[fn(c)] = cnt.get(fn(c), 0) + 1
        print("%s: %s" % (key, ", ".join("%s %d" % kv for kv in sorted(cnt.items()))))
    fl = {}
    for c in cheats:
        for f in c.flags:
            fl[f] = fl.get(f, 0) + 1
    print("flags: " + ", ".join("%s %d" % kv for kv in sorted(fl.items())))
    if cheats:
        top = max(cheats, key=lambda c: c.cost)
        print("max cost %d (%s %s), max cheats per title %d" % (
            top.cost, top.tid, top.cid, max(len(v) for v in eff.values())))
    try:
        data, content = build_db(m, eff, dbver(m), m.source.get("commit", "0" * 40))
        print("device DB %d bytes, blocks %d bytes uncompressed, content %s" % (
            len(data), sum(len(block_text(m, t, v)) for t, v in eff.items()), content))
    except Fail as e:
        print("device DB: %s" % e)
    print("errors %d, warnings %d" % (len(diag.errors()), sum(1 for i in diag.items if i[0] == "WARN")))
    return 0


# ---------------------------------------------------------------- CLI

def main(argv=None):
    ap = argparse.ArgumentParser(prog="cheatdb.py", description=__doc__.split("\n")[0])
    ap.add_argument("--root", default=DEFAULT_ROOT, help="cheats/ tree (default: the parent of tools/)")
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("import-upstream")
    p.add_argument("--from", dest="src", required=True)
    p.add_argument("--commit")
    p.add_argument("--commit-date")
    p.add_argument("--no-git", action="store_true")
    p.add_argument("--date")
    p.add_argument("--url", default="https://github.com/FlagBrew/Sharkive")
    p = sub.add_parser("reconcile")
    p.add_argument("--prev")
    p.add_argument("--date")
    sub.add_parser("mint")
    p = sub.add_parser("override")
    p.add_argument("id")
    p.add_argument("--date")
    p = sub.add_parser("rebase")
    p.add_argument("id")
    p = sub.add_parser("validate")
    p.add_argument("--suggest-disabled", action="store_true")
    p.add_argument("--date")
    p.add_argument("-q", "--quiet", action="store_true", help="print errors only")
    p = sub.add_parser("build")
    p.add_argument("--out")
    p = sub.add_parser("check")
    p.add_argument("--device-db", required=True)
    p.add_argument("--shipped-license", required=True)
    p.add_argument("--notices", action="append", help="notice file with the Sharkive date; repeatable")
    p.add_argument("-q", "--quiet", action="store_true")
    p = sub.add_parser("release")
    p.add_argument("--date", required=True)
    p.add_argument("--device-db", required=True)
    p.add_argument("--shipped-license", required=True)
    p.add_argument("--notices", action="append", help="notice file with the Sharkive date; repeatable")
    sub.add_parser("stats")
    args = ap.parse_args(argv)
    root = os.path.abspath(args.root)
    fn = {"import-upstream": cmd_import, "reconcile": cmd_reconcile, "mint": cmd_mint,
          "override": cmd_override, "rebase": cmd_rebase, "validate": cmd_validate, "build": cmd_build,
          "check": cmd_check, "release": cmd_release, "stats": cmd_stats}[args.cmd]
    try:
        return fn(args, root)
    except Fail as e:
        print("error: %s" % e, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
