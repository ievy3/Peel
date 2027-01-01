#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Stage a copy of Peel's sources for Android. The checkout itself is never changed.

usage: stage.py <BananaOS ui directory> <core source> <zest directory> <new output directory>
"""
import hashlib
import json
import re
import runpy
import shutil
import subprocess
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
root = here.parents[1]
ui, core, zest, out = (Path(p).resolve() for p in sys.argv[1:5])
out.mkdir()
app = out / 'standalone'

# The same tree as test-device/sources.sh makes, without needing a Linux shell.
shutil.copytree(root / 'test-device', app)
shutil.copytree(root / 'src/frontend', app / 'front')
for p in [root / 'src/library/library.cpp', *(root / 'src/library').glob('*.h')]:
    shutil.copy(p, app)
shutil.copytree(root / 'vendor', app / 'vendor')
for pattern in ('src/menu/*.cpp', 'src/menu/*.h', 'src/runtime/*.h', 'patches/ui/*.patch'):
    for p in root.glob(pattern):
        shutil.copy(p, app / 'play-card')
for name in ('play.sh', 'run-peel', 'manage.py'):
    shutil.copy(root / 'src/runtime' / name, app)
(app / 'runtime').mkdir(exist_ok=True)
shutil.copy(root / 'src/runtime/core-options.cfg', app / 'runtime')
runpy.run_path(str(here.parent / 'common/runtime.py'))['configure'](here / 'platform.h', app)

# BananaOS's input code and rasterizer are used as they are. Its display is replaced.
banana = out / 'banana/ui'
shutil.copytree(ui / 'src', banana / 'src')
shutil.copytree(ui / 'rnds', banana / 'rnds')
(banana / 'src/kms.cpp').unlink()
shutil.copy(here / 'host/src-kms.h', banana / 'src/kms.h')
for tree in (app, banana):  # a checkout on Windows may have CRLF
    for p in tree.rglob('*'):
        if p.suffix in ('.c', '.cpp', '.h', '.sh', '.patch', '.py', '.cfg') or p.name == 'run-peel':
            p.write_bytes(p.read_bytes().replace(b'\r\n', b'\n'))
subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '--binary', '-d', str(banana / 'src'), '-i',
                str((app / 'play-card/stick-input.patch').resolve())], check=True)
(out / 'inc').mkdir()
for src in (zest / 'light').glob('*.comp'):
    (out / 'inc' / (src.stem + '.inc')).write_text(json.dumps(src.read_text(encoding='utf-8')) + '\n', newline='\n')

header = (here / 'platform.h').read_text(encoding='utf-8')
data = json.loads(re.search(r'^#define PEEL_DATA_ROOT (.+)$', header, re.M)[1])
app_root = json.loads(re.search(r'^#define PEEL_APP_ROOT (.+)$', header, re.M)[1])
run = app_root.rsplit('/', 1)[0] + '/run'
storage = data.rsplit('/', 1)[0]

# Paths of BananaOS -> paths that the app provides. Longer ones first.
paths = [
    ('/usr/libexec/banana/', '/banana/'),  # host.cpp answers the volume command
    ('/usr/share/banana', app_root + '/share'),
    ('/sys/class/power_supply', run + '/power'),
    ('/sys/class/backlight', run + '/backlight'),
    ('/sys/class/input', run + '/sysinput'),
    ('/dev/input', run + '/input'),
    ('/data/screenshots', data + '/screenshots'),
    ('/data/banana', data + '/system-settings'),
    ('/data/roms', storage + '/roms'),
    ('/run/', run + '/'),
]
once = [  # (file, old, new)
    ('front/peel.c', '"libgbm.so.1"', '"libpeel_game.so"'),
    ('front/peel.c', '"libEGL.so.1"', '"libEGL.so"'),
    ('front/peel.c', '"libGLESv2.so.2"', '"libGLESv2.so"'),
    ('front/peel.c', 'dlsym(legl, "eglGetPlatformDisplay")', 'dlsym(lgbm, "peel_egl_display")'),
    ('front/peel.c', 'dlsym(legl, "eglCreateContext")', 'dlsym(lgbm, "peel_egl_context")'),
    ('front/peel.c', 'dlsym(legl, "eglMakeCurrent")', 'dlsym(lgbm, "peel_egl_current")'),
    ('front/peel.c', 'dlsym(legl, "eglGetProcAddress")', 'dlsym(lgbm, "peel_egl_symbol")'),
    ('front/pmenu.h', '"libfreetype.so.6"', '"libpeel_freetype.so"'),
    ('play-card/diagnostic.h', 'strncmp(path,"/run/peel-range.",16) || strchr(path+16',
     'strncmp(path,"/run/peel-range.",sizeof "/run/peel-range."-1) || strchr(path+sizeof "/run/peel-range."-1'),
    # The NDK's C++ library has other names and a shorter std::string.
    ('play-card/keyboard.cpp', 'KeyboardESt10shared_ptrIN8Frontend16SoftwareKeyboardEE"',
     'KeyboardENSt6__ndk110shared_ptrIN8Frontend16SoftwareKeyboardEEE"'),
    ('play-card/keyboard.cpp', 'FinalizeERKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEh"',
     'FinalizeERKNSt6__ndk112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEEh"'),
    ('play-card/keyboard.cpp', 'ValidateInputERKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE"',
     'ValidateInputERKNSt6__ndk112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEE"'),
    ('play-card/keyboard.cpp', 'sizeof(KeyboardConfig)==88 && sizeof(SoftwareKeyboard)==144',
     'sizeof(KeyboardConfig)==80 && sizeof(SoftwareKeyboard)==128'),
    # A driver that shows no picture must not keep Vulkan off with another one.
    ('run-peel', 'vulkan_key="$(uname -r) $gpu_key $(cat',
     'vulkan_key="$(uname -r) $(cat "$runtime/../../driver/current" 2>/dev/null) $(cat'),
    ('library.cpp', 'execl("/bin/sh", "sh", "./play.sh"', 'execl("/system/bin/sh", "sh", "./play.sh"'),
    ('library.cpp', 'execl("/bin/sh","sh","./run-peel"', 'execl("/system/bin/sh","sh","./run-peel"'),
]
def read(p): return p.read_text(encoding='utf-8')
def write(p, t): p.write_text(t, encoding='utf-8', newline='\n')
for name, old, new in once:
    text = read(app / name)
    if text.count(old) != 1:
        raise ValueError(f'{name}: {text.count(old)} x {old}')
    write(app / name, text.replace(old, new))
targets = [app / 'play.sh', app / 'run-peel', app / 'library.cpp', *app.glob('*.h')]
for d in (app / 'front', app / 'play-card', app / 'state', app / 'lcd', banana / 'src'):
    targets += [p for p in d.rglob('*') if p.suffix in ('.c', '.cpp', '.h')]
for p in targets:
    text = read(p).replace('\r\n', '\n')
    for old, new in paths:
        # Whole paths only: the start of a word in a script or a string in C.
        text = re.sub(r'(?<![\w.}])' + re.escape(old), lambda m: new, text)
    write(p, text)

# What the launcher expects in its directory, as APK assets.
assets = out / 'assets/app'
(assets / 'runtime/licenses').mkdir(parents=True)
for name in ('play.sh', 'run-peel', 'runtime/core-options.cfg'):
    shutil.copy(app / name, assets / name)
for name in ('pinyin.bin', 'opendsp.cdc', 'cheats.db'):
    shutil.copy(app / 'vendor' / name, assets / 'runtime')
for name in ('Unicode-License.txt', 'OpenDSP-LICENSE.txt', 'Sharkive-GPL-3.0.txt', 'THIRD-PARTY-NOTICES.txt'):
    shutil.copy(app / 'vendor' / name, assets / 'runtime/licenses')
shutil.copy(root / 'LICENSE', assets / 'runtime/licenses/Peel.txt')
for line in read(app / 'assets/assets.lock').splitlines():
    if line.startswith('#') or not line.strip():
        continue
    digest, _, dest, src = line.split('\t')[:4]
    if 'Mesa' in dest:
        continue  # Android's own graphics driver is used
    content = (app / src).read_bytes()
    if hashlib.sha256(content).hexdigest() != digest:
        content = content.replace(b'\r\n', b'\n')  # a text file checked out on Windows
    if hashlib.sha256(content).hexdigest() != digest:
        raise ValueError(f'{src} differs from assets.lock')
    (assets / dest).parent.mkdir(parents=True, exist_ok=True)
    (assets / dest).write_bytes(content)
print(out)
