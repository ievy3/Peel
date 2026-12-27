# SPDX-License-Identifier: GPL-3.0-or-later
"""Regenerate vendor/pinyin.bin from Unihan 17.0 and the BananaOS Fusion Pixel font.
Usage: python build-pinyin.py Unihan.zip fusion-pixel-12px-proportional-zh_hans.ttf
Requires fontTools only when refreshing the bundled dictionary.
"""
from collections import defaultdict
from hashlib import sha256
from pathlib import Path
import re
import struct
import sys
from unicodedata import normalize
from zipfile import ZipFile
from fontTools.ttLib import TTFont

archive, font = map(Path, sys.argv[1:])
# https://www.unicode.org/Public/17.0.0/ucd/Unihan.zip
if sha256(archive.read_bytes()).hexdigest() != "f7a48b2b545acfaa77b2d607ae28747404ce02baefee16396c5d2d7a8ef34b5e":
    raise ValueError("Expected Unicode 17.0 Unihan.zip")
glyphs = TTFont(font).getBestCmap()
props = defaultdict(dict)
with ZipFile(archive) as z:
    for section in ["Variants", "IRGSources", "Readings"]:
        for line in z.read("Unihan_"+section+".txt").decode().splitlines():
            if not line.startswith("U+"):
                continue
            cp, prop, value = line.split("\t")
            cp = int(cp[2:],16)
            if 0x4e00 <= cp <= 0x9fff and prop in {
                    "kMandarin","kHanyuPinlu","kHanyuPinyin","kIICore",
                    "kTraditionalVariant","kSimplifiedVariant"}:
                props[cp][prop]=value

def spelling(s):
    # A literal v is the umlauted u in lv / nv / lve / nve.
    return normalize("NFD",s.lower()).replace("u\u0308","v").encode("ascii","ignore").decode()

def variants(cp,key):
    mapped = props[cp].get(key,"")
    return [int(x,16) for x in re.findall(r"U\+([0-9A-F]+)",mapped)] or [cp]

tables = defaultdict(lambda: [{},{}])
# Prefer useful name characters and familiar first examples over homophones.
prefer = dict(ni="你",hao="好",zhong="中",guo="国國",wo="我",ai="爱愛",long="龙龍",
              lv="绿綠吕呂",nv="女",shi="是时時事市十石师師",zhang="张張",ming="明名",tai="台臺",wan="湾灣")
for cp, p in list(props.items()):
    freq = defaultdict(int)
    for reading, number in re.findall(r"(\S+)\((\d+)\)",p.get("kHanyuPinlu","")):
        freq[spelling(reading)] += int(number)
    primary = {spelling(s) for s in p.get("kMandarin","").split()}
    other = {spelling(s) for row in p.get("kHanyuPinyin","").split() for s in row.split(":")[-1].split(",")}
    for syllable in primary | other | freq.keys():
        if not re.fullmatch("[a-z]{1,7}",syllable):
            continue
        for traditional, key in enumerate(("kSimplifiedVariant","kTraditionalVariant")):
            for target in variants(cp,key):
                if target not in glyphs or not 0x4e00 <= target <= 0x9fff:
                    continue
                # Unihan includes some historical forms in both sets. Keep
                # shared forms such as 台, but demote mainland-only spellings.
                region=props[target].get("kIICore","")
                if traditional and region=="AG" and any(x != target for x in variants(target,key)):
                    continue
                order=prefer.get(syllable,"")
                rank=(order.index(chr(target)) if chr(target) in order else 100,
                      -freq[syllable],syllable not in primary,p.get("kIICore","Z")[0],target)
                dest=tables[syllable][traditional]
                dest[target]=min(dest.get(target,rank),rank)

# Fixed-width index entries reference two consecutive arrays of BMP codepoints.
index=bytearray(struct.pack("<4sI",b"PY01",len(tables)))
data=bytearray()
for key, scripts in sorted(tables.items()):
    index+=struct.pack("<8sIHH",key.encode(),8+len(tables)*16+len(data),*map(len,scripts))
    for table in scripts:
        for cp in sorted(table,key=table.get):
            data+=struct.pack("<H",cp)
blob=index+data
app = Path(__file__).resolve().parents[1]
output = (app if app.name == "standalone" else app.parent) / "vendor/pinyin.bin"
output.write_bytes(blob)
print(len(tables),"syllables",len(blob),"bytes",sha256(blob).hexdigest())
for n in (0,1):
    print(len(set().union(*(t[n] for t in tables.values()))),"unique characters")
