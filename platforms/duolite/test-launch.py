#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Test the real launcher with a stand-in for the DRM process and private paths."""
from pathlib import Path
import runpy, subprocess, sys, tempfile

src = Path(sys.argv[1])/'standalone'
# Check the staged scripts without the tile's compatibility marker. A missing
# marker must never redirect an installed copy to another target's saves.
manager = runpy.run_path(str(src/'manage.py'))
assert manager['ROOT'] == Path('/data/peel-duolite')
assert manager['LEGACY'] == Path('/data/peel-duolite/legacy/save')
assert not manager['USE_MII_SD2']
assert "state=/data/peel-duolite\nlegacy=/data/peel-duolite/legacy\n" in (src/'play.sh').read_text()
with tempfile.TemporaryDirectory(prefix='duolite-') as tmp:
    root = Path(tmp)
    runtime = root/'runtime'
    runtime.mkdir()
    (root/'run').mkdir()
    state = root/'data/peel-duolite'
    state.mkdir(parents=True)
    script = (src/'run-peel').read_text()
    for absolute in ('/run/', '/data/', '/sys/'):
        script = script.replace(absolute, tmp+absolute)
    (root/'run-peel').write_text(script)
    (runtime/'core-options.cfg').write_bytes((src/'runtime/core-options.cfg').read_bytes())
    (root/'VERSION').write_text('test\n')
    for core in ('azahar_libretro.so','azahar_vulkan_libretro.so'):
        (runtime/core).touch()
    stub = runtime/'peel'
    stub.write_text("""#!/bin/sh
set -eu
test -z "${VK_ICD_FILENAMES:-}${GBM_BACKENDS_PATH:-}${VK_DRIVER_FILES:-}"
test -z "${PAN_JM_OVERLAP:-}${PAN_GLTHREAD_SAFE:-}${LD_LIBRARY_PATH:-}"
test "$PEEL_SAVE" = "$PWD/data/peel-duolite/save"
test "$PEEL_SYSTEM" = "$PWD/data/peel-duolite/system"
cp "$PEEL_OPTS" selected.cfg
env -0 > child.env
echo "${1##*/} ${PEEL_VK_DIRECT:-0}" >> calls
case "${1##*/}" in
    azahar_vulkan_libretro.so) test "$MESA_SHADER_CACHE_DISABLE $MALLOC_TRIM_THRESHOLD_" = "true 536870912" ;;
    *) test -z "${MESA_SHADER_CACHE_DISABLE:-}${MALLOC_TRIM_THRESHOLD_:-}" ;;
esac
if [ "${PEEL_VK_DIRECT:-0}" = 1 ] && [ "$simulate" = fail ]; then exit 1; fi
if [ -n "${PEEL_RENDERER_MARK:-}" ]; then unlink "$PEEL_RENDERER_MARK"; fi
exit 0
""")
    stub.chmod(0o755)
    calls = root/'calls'
    gl, vk = 'azahar_libretro.so 0', 'azahar_vulkan_libretro.so 1'
    for renderer,simulate,expected in [('', 'ok', [gl]),('vulkan','ok',[vk]),
                                      ('vulkan','fail',[vk,gl]),('vulkan','ok',[gl])]:
        calls.write_text('')
        (state/'settings.conf').write_text('peel_renderer = '+renderer+'\n')
        env = dict(PATH='/usr/bin:/bin', HOME=tmp, PEEL_SUPERVISED='1', simulate=simulate,
                   VK_ICD_FILENAMES='invalid', GBM_BACKENDS_PATH='invalid', VK_DRIVER_FILES='invalid')
        subprocess.run(['sh','./run-peel',str((src/'assets/files/probe.3dsx').resolve())],
                       cwd=root, env=env, check=True,timeout=45)
        if calls.read_text().splitlines()!=expected:
            raise SystemExit(f'{renderer} {simulate}: unexpected calls {calls.read_text()!r}')
        if renderer=='' and len(sys.argv)==3:
            # Preserve the actual renderer toggles, never the temporary paths.
            settings=(root/'child.env').read_bytes().split(b'\0')
            with Path(sys.argv[2]).open('xb') as out:
                for pair in settings:
                    if pair.startswith((b'AZAHAR_',b'PEEL_',b'MESA_')) and b'/' not in pair:
                        out.write(pair+b'\0')
    (state/'settings.conf').write_text('peel_screen_scaling = nearest\npeel_low_latency = on\n')
    subprocess.run(['sh','./run-peel',str((src/'assets/files/probe.3dsx').resolve())],
                   cwd=root, env=env, check=True,timeout=45)
    child=(root/'child.env').read_bytes().split(b'\0')
    assert b'PEEL_NEAREST=1' in child and b'PEEL_LOW_LATENCY=1' in child
    assert not (root/'data/peel').exists() and not (root/'data/3ds-dev').exists()
    for value, expected_dim in (('', b'60'), ('off', None), ('30', b'30'), ('180', b'180'), ('7', b'60')):
        (state/'settings.conf').write_text('peel_idle_dim = '+value+'\n' if value else '')
        subprocess.run(['sh','./run-peel',str((src/'assets/files/probe.3dsx').resolve())],
                       cwd=root,env=env,check=True,timeout=45)
        dims=[x[14:] for x in (root/'child.env').read_bytes().split(b'\0') if x.startswith(b'PEEL_IDLE_DIM=')]
        assert dims==([expected_dim] if expected_dim else []), (value,dims)
        child=(root/'child.env').read_bytes().split(b'\0')
        assert b'FD_MESA_DEBUG=sysmem' in child and b'TU_DEBUG=sysmem' in child
    for scale, expected_scale in (('1','1'),('2','2'),('3','3'),('4','1')):
        (state/'settings.conf').write_text('peel_resolution = '+scale+'\n')
        subprocess.run(['sh','./run-peel',str((src/'assets/files/probe.3dsx').resolve())],
                       cwd=root,env=env,check=True,timeout=45)
        cfg = dict(line.split(' = ', 1) for line in (root/'selected.cfg').read_text().splitlines() if ' = ' in line)
        assert cfg['citra_resolution_factor']=='"'+expected_scale+'"', (scale,cfg)
    # The menu entry opens the library and takes away only its own old name.
    tiles, app = root/'data/store/tiles', root/'data/store/apps/peel-duolite'
    (app/'runtime').mkdir(parents=True)
    for name in ('library','runtime/peel','runtime/peel-cia'):
        (app/name).write_text('#!/bin/sh\necho opened\n')
        (app/name).chmod(0o755)
    (app/'runtime/duolite').touch()
    (root/'board').write_text('duolite\n')
    entry = (Path(__file__).resolve().parent/'Peel.sh').read_text()
    for kind in ('label','box'):
        (tiles/'media'/kind).mkdir(parents=True)
    old = tiles/'Peel Duo Lite.sh'
    pictures = [tiles/'media'/kind/'Peel Duo Lite.png' for kind in ('label','box')]
    entry = entry.replace('/etc/banana/board', tmp+'/board')
    for text, stays in ((entry, False), ('#!/bin/sh\necho another app\n', True)):
        old.write_text(text)
        for picture in pictures:
            picture.touch()
        # The script compares the text of the old entry, which keeps the real path.
        here = entry.replace('/data/', tmp+'/data/').replace("'cd "+tmp, "'cd ")
        (tiles/'Peel.sh').write_text(here)
        subprocess.run(['bash',str(tiles/'Peel.sh')],env=dict(PATH='/usr/bin:/bin'),check=True,timeout=45)
        assert (state/'standalone.log').read_text()=='opened\n'
        assert [x.exists() for x in (old,*pictures)]==[stays]*3, text
        assert (tiles/'Peel.sh').exists() and (state/'settings.conf').exists()
    print('PASS menu entry: opens the library and removes only its former name')
    print('PASS launcher: default GLES, Vulkan, no-picture retry, scaling, latency and private paths')
