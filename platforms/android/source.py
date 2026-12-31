#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Pack everything that build-core.sh and build.sh read, for a release.

usage: source.py <work directory> <commit> <output .tar.gz>

peel/ is the repository at the commit, work/ is the work directory. work/vk/core-src holds only the
files that differ from work/core-src, because the two core trees are almost the same.
"""
import filecmp
import gzip
import io
import subprocess
import sys
import tarfile
from pathlib import Path

work, commit, output = Path(sys.argv[1]).resolve(), sys.argv[2], Path(sys.argv[3])
root = Path(__file__).resolve().parents[2]
top = output.name.removesuffix('.tar.gz')
README = '''Source of the Android beta of Peel.

1. Copy work/core-src over a new directory, then copy work/vk/core-src on top of it.
   Put the result back as work/vk/core-src. Delete the files listed in work/vk/removed.txt from it.
2. Install the Android SDK (a platform such as android-37.0, build-tools 35, CMake, NDK 27), JDK 17 and Python 3.
3. In peel/, with a Linux shell or Git Bash:
     export work=<absolute path of work> SDK=<SDK> JAVA_HOME=<JDK>
     bash platforms/android/build-core.sh
     RENDERER=vulkan bash platforms/android/build-core.sh
     bash platforms/android/build.sh
The core trees already contain the patches in peel/patches and peel/platforms/android.
'''


def files(base):
    return {p.relative_to(base).as_posix(): p for p in base.rglob('*') if p.is_file() and '.git' not in p.relative_to(base).parts}


def clean(info):
    info.uid = info.gid = 0
    info.uname = info.gname = ''
    info.mode = 0o755 if info.name.endswith('.sh') or info.name.endswith('/configure') else 0o644
    return info


with gzip.GzipFile(output, 'xb', 9, mtime=0) as z, tarfile.open(fileobj=z, mode='w') as out:
    def text(name, value):
        info = clean(tarfile.TarInfo(f'{top}/{name}'))
        info.size = len(value.encode())
        out.addfile(info, io.BytesIO(value.encode()))

    text('README.txt', README)
    with tarfile.open(fileobj=io.BytesIO(subprocess.run(['git', '-C', str(root), 'archive', commit], check=True,
                                                         stdout=subprocess.PIPE).stdout)) as tree:
        for info in tree:
            if info.isfile():
                data = tree.extractfile(info)
                info.name = f'{top}/peel/{info.name}'
                out.addfile(info, data)
    gl, vk = files(work / 'core-src'), files(work / 'vk/core-src')
    for name, path in sorted(gl.items()):
        out.add(path, f'{top}/work/core-src/{name}', filter=clean)
    for name, path in sorted(vk.items()):
        if name not in gl or not filecmp.cmp(path, gl[name], shallow=False):
            out.add(path, f'{top}/work/vk/core-src/{name}', filter=clean)
    text('work/vk/removed.txt', ''.join(n + '\n' for n in sorted(gl.keys() - vk.keys())))
    for part in ('banana-ui', 'zest', 'freetype', 'libpng', 'fonts'):
        for name, path in sorted(files(work / part).items()):
            out.add(path, f'{top}/work/{part}/{name}', filter=clean)
    out.add(work / 'build-command.json', f'{top}/work/build-command.json', filter=clean)
print(output, output.stat().st_size)
