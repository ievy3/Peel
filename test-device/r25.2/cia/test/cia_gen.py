#!/usr/bin/env python3
"""Synthetic, decrypted CIAs without any real content. python3 cia_gen.py OUT_DIR writes a set."""
import hashlib
import random
import struct
import sys

APP, DEMO, UPDATE, DLC = 0x00040000, 0x00040002, 0x0004000E, 0x0004008C
ENCRYPTED, OPTIONAL = 1, 0x4000


def align(n):
    return (n + 63) & ~63


def smdh(names, region=0x7FFFFFFF):
    out = bytearray(0x36C0)
    out[:4] = b"SMDH"
    for slot, name in names.items():
        raw = name.encode("utf-16-le")[:0x80]
        out[8 + slot * 0x200:8 + slot * 0x200 + len(raw)] = raw
    struct.pack_into("<I", out, 0x2018, region)
    return bytes(out)


def ncch(tid, size=0x8000, names=None, product="CTR-P-TEST", crypto=False, executable=True, seed=0,
         magic=b"NCCH"):
    """An NCCH header, an ExeFS with an icon, and noise."""
    out = bytearray(random.Random(f"{tid:x}/{seed}/{size}").randbytes(size))
    head = bytearray(0x200)
    head[0x100:0x104] = magic
    struct.pack_into("<I", head, 0x104, size // 0x200)
    struct.pack_into("<Q", head, 0x118, tid)
    head[0x150:0x150 + len(product)] = product.encode()
    head[0x18C] = 1
    head[0x18D] = 3 if executable else 1
    head[0x18F] = 0 if crypto else 4
    if names is not None:
        icon = smdh(names)
        struct.pack_into("<II", head, 0x1A0, 2, (0x200 + len(icon)) // 0x200)
        exefs = bytearray(0x200)
        struct.pack_into("<8sII", exefs, 0, b"icon", 0, len(icon))
        out[0x400:0x600] = exefs
        out[0x600:0x600 + len(icon)] = icon
    out[:0x200] = head
    return bytes(out)


def ticket(tid, ticket_id=0x1234, console=0):
    body = bytearray(0x164)
    body[:0x1A] = b"Root-CA00000003-XS0000000c"
    body[0x7C] = 1
    struct.pack_into(">Q", body, 0x90, ticket_id)
    struct.pack_into(">I", body, 0x98, console)
    struct.pack_into(">Q", body, 0x9C, tid)
    index = bytearray(0xAC)
    struct.pack_into(">II", index, 0, 0x00010014, 0xAC)
    return struct.pack(">I", 0x10004) + bytes(0x100) + bytes(0x3C) + bytes(body) + bytes(index)


def tmd(tid, version, chunks):
    """chunks: (id, index, type, size, sha256)"""
    raw = b"".join(struct.pack(">IHHQ", i, n, t, s) + h for i, n, t, s, h in chunks)
    info = bytearray(0x24 * 64)
    struct.pack_into(">HH", info, 0, 0, len(chunks))
    info[4:0x24] = hashlib.sha256(raw).digest()
    body = bytearray(0xC4)
    body[:0x1A] = b"Root-CA00000003-CP0000000b"
    body[0x40] = 1
    struct.pack_into(">Q", body, 0x4C, tid)
    struct.pack_into(">I", body, 0x54, 0x40)
    struct.pack_into(">HHH", body, 0x9C, version, len(chunks), 0)
    body[0xA4:0xC4] = hashlib.sha256(info).digest()
    return struct.pack(">I", 0x10004) + bytes(0x100) + bytes(0x3C) + bytes(body) + bytes(info) + raw


def cia(tid, version, contents, absent=(), tik=None, meta=None, bad_hash=(), index=None, **header):
    """contents: (id, type, bytes). Returns the file and {content id: sha256} of the present ones."""
    chunks, present, data, hashes = [], bytearray(0x2000), b"", {}
    for pos, (cid, kind, blob) in enumerate(contents):
        n = index[pos] if index else pos
        digest = hashlib.sha256(blob).digest()
        if pos not in absent:
            present[n >> 3] |= 0x80 >> (n & 7)
            data += blob
            hashes[cid] = digest.hex()
        chunks.append((cid, n, kind, len(blob), bytes(32) if pos in bad_hash else digest))
    raw_tmd = tmd(tid, version, chunks)
    raw_tik = ticket(tid) if tik is None else tik
    cert = bytes(0xA00)
    h = dict(head=0x2020, type=0, version=0, cert=len(cert), tik=len(raw_tik), tmd=len(raw_tmd),
             meta=len(meta or b""), content=len(data))
    h.update(header)
    out = struct.pack("<IHHIIIIQ", h["head"], h["type"], h["version"], h["cert"], h["tik"],
                      h["tmd"], h["meta"], h["content"]) + bytes(present)
    for part in (cert, raw_tik, raw_tmd, data):
        out = out.ljust(align(len(out)), b"\0") + part
    if meta:
        out = out.ljust(align(len(out)), b"\0") + meta
    return out, hashes


LOW = 0x0ABCDE00
NAMES = {0: "テスト", 1: 'Test "Game"\nOne', 7: "시험 게임"}


def files(big=0x180000):
    """name: (bytes, hashes)"""
    app, upd, dlc = APP << 32 | LOW, UPDATE << 32 | LOW, DLC << 32 | LOW
    main = lambda seed, size=big, **k: ncch(app, size, NAMES, seed=seed, **k)
    manual = ncch(app, 0x4000, seed="manual", executable=False)
    dlcs = [(i, OPTIONAL if i else 0, ncch(dlc, 0x4000 + 0x200 * i, executable=False, seed=i))
            for i in range(6)]
    new_dlcs = dlcs[:5] + [(5, OPTIONAL, ncch(dlc, 0x4A00, executable=False, seed="other"))] + \
        [(6, OPTIONAL, ncch(dlc, 0x6000, executable=False, seed=6))]
    meta = bytes(0x400) + smdh(NAMES)
    good, good_hash = cia(app, 16, [(0, 0, main(1)), (1, 0, manual)], meta=meta)
    out = {
        "app-v16": (good, good_hash),
        "app-v16-other": cia(app, 16, [(0, 0, main(3)), (1, 0, manual)]),
        # The same content IDs and sizes as v16, other data: the stock installer overwrites in place
        "app-v32": cia(app, 32, [(0, 0, main(2)), (1, 0, manual)], meta=meta),
        "app-v48-ids": cia(app, 48, [(7, 0, main(4)), (9, 0, manual)]),
        # The manual is left out of the file
        "app-v64-no-manual": cia(app, 64, [(0, 0, main(5)), (1, 0, manual)], absent=[1]),
        "app-v96-other-manual": cia(app, 96, [(0, 0, main(5)), (1, 0, ncch(
            app, 0x4000, seed="another", executable=False))], absent=[1]),
        "app-sparse-index": cia(app, 80, [(0, 0, main(6, 0x8000)), (2, 0, manual)], index=[0, 2]),
        "demo": cia(DEMO << 32 | LOW, 1, [(0, 0, ncch(DEMO << 32 | LOW, names=NAMES))]),
        "update": cia(upd, 1040, [(3, 0, ncch(upd, 0x9000, NAMES, seed="u"))]),
        "dlc-full": cia(dlc, 0, dlcs),
        "dlc-partial": cia(dlc, 0, dlcs, absent=[2, 4]),
        "dlc-more": cia(dlc, 16, new_dlcs, absent=[1, 2, 3], tik=ticket(dlc, 0x5678)),
        "dlc-only-3": cia(dlc, 0, dlcs, absent=[0, 1, 2, 4, 5]),
        "dlc-swapped-index": cia(dlc, 0, dlcs, index=[0, 1, 2, 3, 4, 7]),
        "encrypted-title-key": cia(app, 16, [(0, ENCRYPTED, main(1, 0x8000))]),
        "encrypted-ncch": cia(app, 16, [(0, 0, main(1, 0x8000, crypto=True))]),
        "encrypted-ncch-second": cia(app, 16, [(0, 0, main(1, 0x8000)),
                                               (1, 0, ncch(app, 0x4000, crypto=True))]),
        "encrypted-absent": cia(dlc, 0, [dlcs[0], (1, OPTIONAL | ENCRYPTED, dlcs[1][2])],
                                absent=[1]),
        "not-ncch": cia(app, 16, [(0, 0, main(1, 0x8000, magic=b"\0\1\2\3"))]),
        "bad-hash": cia(app, 99, [(0, 0, main(1)), (1, 0, manual)], bad_hash=[1]),
        "system": cia(0x0004001000021000, 1, [(0, 0, ncch(0x0004001000021000))]),
        "twl": cia(0x0004800400001234, 1, [(0, 0, ncch(1))]),
        "nand-variation": cia(app | 2, 1, [(0, 0, ncch(app | 2))]),
        "ticket-other-title": cia(app, 16, [(0, 0, main(1, 0x8000))], tik=ticket(app + 0x100)),
        "ticket-garbage": cia(app, 16, [(0, 0, main(1, 0x8000))], tik=b"\xff" * 64),
        "truncated-1": (good[:-1], {}),
        "truncated-content": (good[:0x40000], {}),
        "truncated-header": (good[:0x1000], {}),
        "truncated-tmd": (good[:0x2E00], {}),
        "empty": (b"", {}),
        "text": (b"not a CIA at all\n" * 1000, {}),
    }
    small = [(0, 0, main(1, 0x8000))]
    plain = cia(app, 16, small)[0]
    out["huge-ticket"] = (patch(plain, 0x0C, "<I", 0xFFFFFFF0), {})
    at = align(0x2020) + align(0xA00) + align(len(ticket(app)))
    body = at + 0x140
    out["huge-cert"] = (patch(plain, 0x08, "<I", 0xFFFFFFFF), {})
    out["huge-tmd"] = (patch(plain, 0x10, "<I", 0xFFFFFFFF), {})
    out["tmd-4mib"] = (patch(plain, 0x10, "<I", 4 << 20), {})
    out["huge-meta"] = (patch(plain, 0x14, "<I", 0xFFFFFFFF), {})
    out["huge-content"] = (patch(plain, 0x18, "<Q", 0xFFFFFFFFFFFFFFF0), {})
    out["zero-content"] = (patch(plain, 0x18, "<Q", 0), {})
    out["count-65535"] = (patch(plain, body + 0x9E, ">H", 65535), {})
    out["count-0"] = (patch(plain, body + 0x9E, ">H", 0), {})
    out["chunk-size-huge"] = (patch(plain, body + 0x9C4 + 8, ">Q", 0xFFFFFFFFFFFFFFFF), {})
    out["chunk-size-huge-both"] = (patch(patch(plain, body + 0x9C4 + 8, ">Q", 1 << 62), 0x18,
                                         "<Q", 1 << 62), {})
    out["chunk-size-0"] = (patch(plain, body + 0x9C4 + 8, ">Q", 0), {})
    out["bad-signature-type"] = (patch(plain, at, ">I", 0x20000), {})
    out["duplicate-id"] = cia(app, 16, [(0, 0, small[0][2]), (0, 0, manual)])
    out["no-content-present"] = cia(app, 16, small, absent=[0], content=0x8000)
    out["exefs-wild"] = cia(app, 16, [(0, 0, wild(small[0][2]))])
    return out


def patch(blob, at, fmt, value):
    out = bytearray(blob)
    struct.pack_into(fmt, out, at, value)
    return bytes(out)


def wild(blob):
    """ExeFS offsets that point outside"""
    return patch(patch(blob, 0x1A0, "<I", 0xFFFFFFFF), 0x1A4, "<I", 0xFFFFFFFF)


if __name__ == "__main__":
    import pathlib
    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    for name, (blob, _) in files(int(sys.argv[2], 0) if len(sys.argv) > 2 else 0x180000).items():
        (folder / (name + ".cia")).write_bytes(blob)
