#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Stage only a fresh Duo Lite frontend. Patch only the external BananaOS UI."""
import runpy
import shutil
import subprocess
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
td, base, cache, out = map(lambda x: Path(x).resolve(), sys.argv[1:])
out.mkdir()
app = out / 'standalone'
subprocess.run(['bash', td / 'sources.sh', app], check=True)
runpy.run_path(str(here.parent / 'common/runtime.py'))['configure'](here / 'platform.h', app)
ui = out / 'banana/ui/src'
shutil.copytree(base / 'banana/ui', ui.parent)
for name in ['kms.cpp', 'kms.h']:
    shutil.copyfile(cache / 'vendor/ui/src' / name, ui / name)
for name in ['scanout.h', 'plane-selection.h', 'touch_geometry.h']:
    shutil.copyfile(cache / name, ui / name)

def patch(directory, path):
    subprocess.run(['patch','--batch','--fuzz=0','-p1','-d',directory,'-i',path],check=True)

patch(out / 'banana', cache / 'display.patch')
inp = ui / 'input.cpp'
inp.write_text(inp.read_text())
patch(ui, app / 'play-card/stick-input.patch')
patch(ui, here/'library-panel.patch')
for name in ['state','play-card','include','lcd','front']:
    (out/name).symlink_to(app/name)
for name in ['core','zest','mesa']:
    (out/name).symlink_to(base/name)
(out/'build/zest').mkdir(parents=True)
import json
for src in (base/'zest/light').glob('*.comp'):
    (out/'build/zest'/(src.stem+'.inc')).write_text(json.dumps(src.read_text())+'\n')
