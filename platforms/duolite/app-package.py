#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Local-only package. This never accepts an upstream release ZIP or any SD card directory."""
import hashlib
import json
import runpy
import sys
import zipfile
from pathlib import Path

work, base, cache, gl, vk, output = map(Path,sys.argv[1:])
here=Path(__file__).resolve().parent
td=work/'standalone'
runpy.run_path(str(here.parent/'common/runtime.py'))['configure'](here/'platform.h', td, check=True)
build=work/'build'
version='v0.3.3-duolite.6'
app='store/apps/peel-duolite/'
tile='Peel Duo Lite'
files=runpy.run_path(str(td/'assets/bundle.py'))['load'](
    '6a2c4f69effaefe9f087481840296a85f426be10b7dd9a1c42fe0fac3a98f1cc')
for name in ('play.sh','run-peel','manage.py','vendor/qrcodegen.py','runtime/core-options.cfg'):
    files[name]=(td/name).read_bytes()
files['library']=(build/'library').read_bytes()
for name in ('peel','peel-cia'):
    files['runtime/'+name]=(build/name).read_bytes()
for name in ('pinyin.bin','opendsp.cdc','cheats.db'):
    files['runtime/'+name]=(td/'vendor'/name).read_bytes()
for name in ('Unicode-License.txt','OpenDSP-LICENSE.txt','Sharkive-GPL-3.0.txt','THIRD-PARTY-NOTICES.txt'):
    files['runtime/licenses/'+name]=(td/'vendor'/name).read_bytes()
files['runtime/licenses/Peel.txt']=(here.parents[1]/'LICENSE').read_bytes()
files['runtime/licenses/BananaOS-Duo-Lite.txt']=(cache/'donor-license').read_bytes()
files['runtime/licenses/Dynarmic-LICENSE.txt']=(base/'licenses/Dynarmic-LICENSE.txt').read_bytes()
files['runtime/licenses/Azahar-GPL-2.0.txt']=(td/'vulkan/driver/licenses/GPL-2.0.txt').read_bytes()
files['runtime/azahar_libretro.so']=gl.read_bytes()
files['runtime/azahar_vulkan_libretro.so']=vk.read_bytes()
if files['runtime/azahar_libretro.so']==files['runtime/azahar_vulkan_libretro.so']:
    raise ValueError('Both renderers point to the same binary')
files['runtime/duolite']=b'duolite\n'
files['tile.png']=(td/'tile.png').read_bytes()
files['VERSION']=(version.removeprefix('v')+'\n').encode()
meta={'release':version,'board':'duolite','system_mesa':True,'update_channel':None,
      'sha256':{n:hashlib.sha256(b).hexdigest() for n,b in sorted(files.items())}}
files['runtime/peel-runtime.json']=(json.dumps(meta,indent=2)+'\n').encode()
files={app+n:data for n,data in files.items()}
files[f'store/tiles/{tile}.sh']=(here/(tile+'.sh')).read_bytes().replace(b'\r\n',b'\n')
for kind in ('label','box'):
    files[f'store/tiles/media/{kind}/{tile}.png']=(td/'tile.png').read_bytes()
with zipfile.ZipFile(output,'x') as z:
    for name,b in sorted(files.items()):
        exe=name.endswith(('.sh','/run-peel','/library','/peel','/peel-cia'))
        if name.endswith(('/library','/peel','/peel-cia','.so')):
            if b[:5]!=b'\x7fELF\x02' or b[18:20]!=b'\xb7\x00':
                raise ValueError('Not ARM64: '+name)
        entry=zipfile.ZipInfo(name,(2026,12,24,0,0,0))
        entry.external_attr=(0o100755 if exe else 0o100644)<<16
        z.writestr(entry,b,compress_type=zipfile.ZIP_DEFLATED)
with zipfile.ZipFile(output) as z:
    assert z.testzip() is None and set(z.namelist())==set(files)
print(hashlib.sha256(output.read_bytes()).hexdigest(),output.name)
