#!/usr/bin/env python3
"""Recompile r24u GL objects from a matching Ninja checkout without modifying it."""
from pathlib import Path
import concurrent.futures, hashlib, re, shlex, shutil, subprocess, sys

here=Path(__file__).resolve().parent
root=Path(sys.argv[1]).resolve()
out=Path(sys.argv[2]).resolve()
build=root/'build'
src=root/'core'
overlay=out/'overlay'
def run(cmd, **kw):
    subprocess.run(cmd,cwd=build,check=True,**kw)
def ninja(*args):
    return subprocess.check_output(['ninja','-t',*args],cwd=build,text=True)
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

base=build/'bin/Release/azahar_libretro.so'
if sha(base)!='55a62b7e49d482b01bbe24f0ff482130271d36eb2adf55282d5d4e778ee4b3a0':
    raise SystemExit('Check the source and Ninja objects against the r24u 14:24 build first')
out.mkdir(parents=True,exist_ok=False)
patch=(here/'dynamic-core.patch').read_text()
files=re.findall(r'^--- a/(src/video_core/\S+)$',patch,re.M)
for f in files:
    (overlay/f).parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(src/f,overlay/f)
shutil.copy2(here/'peel_dynamic.h',overlay/'src/video_core')
subprocess.run(['patch','-s','-p1'],cwd=overlay,input=patch,text=True,check=True)
old=Path(re.search(r'CMAKE_HOME_DIRECTORY:INTERNAL=(.*)',(build/'CMakeCache.txt').read_text()).group(1)).parent
cmds=ninja('commands','azahar_libretro').replace(str(old),str(root)).splitlines()
targets=set()
for line in ninja('deps').splitlines():
    if not line.startswith(' '):
        current=line.split(':')[0]
    elif any(line.endswith(f) for f in files):
        targets.add(current)
jobs={}
for line in cmds:
    if ' -c ' not in line or ' -o ' not in line: continue
    args=shlex.split(line)
    target=args[args.index('-o')+1]
    unit=Path(args[args.index('-c')+1])
    if target not in targets and unit not in [src/f for f in files]: continue
    if not target.startswith(('src/video_core/','src/citra_libretro/')):
        raise SystemExit('Additional dependency needs review: '+target)
    if '-include' in args:
        i=args.index('-include')
        hdr=Path(args[i+1])
        if hdr.name=='cmake_pch.hxx':
            inc=out/(hdr.parents[0].name+'.h')
            inc.write_text(hdr.read_text().replace(str(old),str(root)))
            args[i+1]=str(inc)
    if '-MD' in args:
        del args[args.index('-MD'):args.index('-o')]
    if unit in [src/f for f in files]:
        args[args.index('-c')+1]=str(overlay/unit.relative_to(src))
    (out/target).parent.mkdir(parents=True,exist_ok=True)
    args[args.index('-o')+1]=str(out/target)
    args.insert(1,'-I'+str(overlay/'src'))
    jobs[target]=args
if not targets.issubset(jobs) or len(jobs)<5: raise SystemExit('Incomplete Ninja dependency graph')
def compile_unit(item):
    target,args=item
    print('Building',target,flush=True)
    run(args)
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
    list(pool.map(compile_unit,jobs.items()))
lib='src/video_core/libvideo_core.a'
line=next(l for l in cmds if 'ar qcTP '+lib+' ' in l)
members=line.split('ar qcTP '+lib+' ',1)[1].split(' &&')[0].split()
run(['aarch64-linux-gnu-ar','qcTP',out/lib]+[str((out if f in jobs else build)/f) for f in members])
run(['aarch64-linux-gnu-ranlib',out/lib])
link=shlex.split(cmds[-1].split(' && ')[1])
assert link[0].endswith('g++') and link[link.index('-o')+1]=='bin/Release/azahar_libretro.so'
assert all(f in members or f in link for f in jobs)
core=out/'azahar_libretro.so'
link[link.index('-o')+1]=str(core)
run([str(out/a) if a in jobs or a==lib else a for a in link])
run(['aarch64-linux-gnu-strip','-s',core])
symbols=subprocess.check_output(['aarch64-linux-gnu-nm','-D',core],text=True)
for name in ('peel_dynamic_status','peel_mod_select','retro_run'):
    assert ' T '+name+'\n' in symbols
print(sha(core),core)
