#!/usr/bin/env bash
# Disposable stock image only. Use a private SSH key from the fixture.
set -euo pipefail
base=$(realpath "${1:?path to stock QEMU fixture with Image, card.img and ssh-key}")
archive=$(realpath "${2:?test zip}")
port=${PEEL_TEST_PORT:-22359}
d=$(mktemp -d)
echo "VM log directory: $d"
qemu-system-aarch64 -M virt -cpu cortex-a55 -smp 4 -m 1024 -kernel "$base/Image" -append "root=PARTLABEL=banana-root-a rootfstype=squashfs ro rootwait quiet loglevel=3 console=ttyAMA0 video=Virtual-1:640x480e video=Virtual-2:640x480e banana.console=1 banana.top=Virtual-2 banana.touch=virtio" -device sdhci-pci -drive if=none,id=sd,file="$base/card.img",format=raw,snapshot=on -device sd-card,drive=sd -device virtio-gpu-pci,id=gpu,max_outputs=2,xres=640,yres=480 -device virtio-keyboard-pci -device virtio-tablet-pci -device virtio-net-pci,netdev=n0 -netdev user,id=n0,hostfwd=tcp:127.0.0.1:$port-:22 -no-reboot -display none -serial file:"$d/serial.log" -qmp unix:"$d/qmp",server=on,wait=off >"$d/qemu.log" 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true' EXIT
vm() { ssh -q -i "$base/ssh-key" -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=12 -p $port root@127.0.0.1 "$@"; }
for ((i=0;i<65;i++)); do
 if vm true; then break; fi
 if ! kill -0 "$pid" 2>/dev/null; then cat "$d/qemu.log"; exit 1; fi
 sleep 1
done

qmp() {
    python3 - "$d" "$@" <<'PY'
import sys, socket, json
folder, action, arg = sys.argv[1:]
s = socket.socket(socket.AF_UNIX)
s.settimeout(10)
s.connect(folder + '/qmp')
f = s.makefile('rwb', buffering=0)
def request(name, **kwargs):
    f.write(json.dumps({'execute': name, 'arguments': kwargs}).encode() + b'\n')
    while True:
        msg = json.loads(f.readline())
        if 'error' in msg:
            raise RuntimeError(msg)
        if 'return' in msg:
            return
assert 'QMP' in json.loads(f.readline())
request('qmp_capabilities')
if action == 'key':
    request('send-key', keys=[dict(type='qcode', data=arg)])
else:
    for head in (0, 1):
        request('screendump', device='gpu', head=head, filename=f'{folder}/{arg}-{head}.ppm')
PY
}

vm 'set -e
cat /etc/banana/version
test "$(cat /etc/banana/version)" = 0.7.0
cat > /data/test-peel.zip
cd /data
/usr/bin/7zz x -y test-peel.zip >/dev/null
test -s "store/tiles/media/box/Peel 3DS.png"
test -s "store/tiles/media/label/Peel 3DS.png"
test "$(wc -c < "store/tiles/media/box/Peel 3DS.png")" -gt "$(wc -c < store/apps/peel3ds/icon.png)"
cd store/apps/peel3ds
test -x library && test -x runtime/peel
test -s probe.3dsx
if grep -Eq "zram|/proc/sys/|/usr/lib/peel" run-peel; then exit 1; fi
/lib/ld-linux-aarch64.so.1 --list ./library
export LD_LIBRARY_PATH=$PWD/runtime/mesa
for f in peel menutrim azahar_libretro.so azahar_dynamic_libretro.so mesa/gbm/dri_gbm.so; do
    /lib/ld-linux-aarch64.so.1 --list "./runtime/$f" >/dev/null
done' < "$archive"
# Simulate the Store yielding the displays. All changes disappear on exit.
vm "printf '#!/bin/sh\nexec sleep 300\n' >/run/pause-menu; chmod 755 /run/pause-menu; mount -o bind /run/pause-menu /usr/bin/banana-ui-session; killall -TERM banana-ui; sleep 2"
vm 'set -e
mkdir -p /data/roms/3ds /data/banana
echo "language = ko" >>/data/banana/settings.conf
touch "/data/roms/3ds/Pocket Native.sh" "/data/roms/3ds/.hidden.3ds"
cat >/run/test-tile <<EOF
export BANANA_TOP=Virtual-2 BANANA_TOUCH=virtio
timeout 130 /usr/libexec/banana/run-store-app "/data/store/tiles/Peel 3DS.sh"
EOF'
start_tile() {
    vm 'sh -x /run/test-tile' &
    tile=$!
    sleep 2
}
expect_log() {
    vm "for i in \$(seq 1 45); do grep -F '$1' /data/peel/standalone.log 2>/dev/null && exit 0; sleep 1; done; cat /data/peel/standalone.log; exit 1"
}
start_tile
expect_log 'Library: 0 games, selected 1'
qmp capture empty
qmp key x
expect_log 'Settings global peel_resolution=1'
qmp key right
expect_log 'Settings global peel_resolution=1.25'
qmp capture settings
qmp key esc
sleep 1
qmp key esc
wait "$tile"
vm 'set -e
mkdir -p /run/banana/sd2 /run/card/roms/3ds/demo
echo /run/card/roms >/run/banana/sd2/roms
for ext in 3ds cci CXI ZcCi; do touch "/data/roms/3ds/Sample.$ext"; done
cp /data/store/apps/peel3ds/probe.3dsx "/run/card/roms/3ds/demo/테스트 & Peel.3DSX"'
start_tile
expect_log 'Library: 5 games, selected 1'
qmp key up
expect_log 'Library: 5 games, selected 5'
qmp key y
sleep 1
vm 'grep -q "^fav\." /data/peel/library.conf'
qmp key pgup
expect_log 'Library: 5 games, selected 1, tab 2, visible 1'
qmp capture favorites
qmp key pgdn
sleep 1
qmp capture picker
qmp key x
expect_log 'Settings global peel_resolution=1.25'
qmp key y
expect_log 'Settings game peel_resolution=1.25'
qmp key right
expect_log 'Settings game peel_resolution=1.5'
qmp key x
sleep 1
vm 'test ! -s /data/peel/games/*.conf'
qmp key right
sleep 1
vm 'grep -Fx "peel_resolution = 1.5" /data/peel/games/*.conf'
qmp key down
expect_log 'Settings game peel_screen_fit=aspect'
qmp key right
expect_log 'Settings game peel_screen_fit=stretch'
qmp capture profile
qmp key esc
sleep 1
# Change Peel's menus without modifying the emulated language or BananaOS.
qmp key x
sleep 1
qmp key pgdn
sleep 1
qmp key pgdn
expect_log 'Settings global language=system'
qmp key right
expect_log 'Settings global language=en'
qmp key y
expect_log 'Settings game peel_language=English'
vm 'grep -Fx "language = en" /data/peel/settings.conf && ! grep -q "^language " /data/peel/games/*.conf'
qmp key esc
sleep 1
# Replace only the GPU process inside the disposable VM for one clean exit.
vm 'set -e
cd /data/store/apps/peel3ds/runtime
mv peel peel.real
printf "%s\n" "#!/bin/sh" "env > /run/peel-test-env" "exit 0" > peel
chmod +x peel'
qmp key pgup
sleep 1
qmp key ret
expect_log "Returning to Peel library"
vm 'set -e
grep -Fx PEEL_MENU_LANGUAGE=en /run/peel-test-env
grep -Fx PEEL_GL_FRAMESKIP=1 /run/peel-test-env
grep -Fx PEEL_GL_GENERAL_FS=1 /run/peel-test-env
grep -Fx PEEL_GL_SHADER_AHEAD=1 /run/peel-test-env
grep -Fx PEEL_GLSL_TIDY_VS=1 /run/peel-test-env
grep -Fx PEEL_GL_RENDER_PACE=auto /run/peel-test-env
grep -Fx PEEL_SCREEN_FIT=stretch /run/peel-test-env
cd /data/store/apps/peel3ds/runtime
mv -f peel.real peel'
sleep 2
vm 'tail -1 /data/peel/standalone.log | grep -F "selected 1, tab 2, visible 1"'
qmp key pgdn
sleep 1
vm 'tail -1 /data/peel/standalone.log | grep -F "selected 5, tab 0, visible 5"'
qmp key tab
sleep 1
qmp key ret
sleep 1
qmp key esc
sleep 1
qmp key x
sleep 1
qmp key pgdn
expect_log 'Settings global peel_sharpness=100'
qmp key pgdn
expect_log 'Settings global language=en'
qmp key right
expect_log 'Settings global language=ko'
qmp capture korean
qmp key right
expect_log 'Settings global language=zh-cn'
qmp capture simplified
qmp key right
expect_log 'Settings global language=zh-hant'
qmp capture traditional
qmp key x
expect_log 'Settings global language=system'
sleep 1
vm 'grep -Fx "language = ko" /data/banana/settings.conf && ! grep -q "^language " /data/peel/settings.conf'
qmp key down
expect_log 'Settings global peel_language=English'
qmp key pgdn
expect_log 'Settings global peel_right_stick=c_stick_and_touchscreen'
qmp key esc
sleep 1
qmp key ret
status=0
wait "$tile" || status=$?
test "$status" -ne 124
expect_log 'Launching /run/card/roms/3ds/demo/테스트 & Peel.3DSX'
vm 'set -e
cd /data/peel
cat standalone.log last.log
grep -Fq "core=/data/store/apps/peel3ds/runtime/azahar_libretro.so game=/run/card/roms/3ds/demo/테스트 & Peel.3DSX save=/data/peel/save" last.log
grep -Fq "/run/peel-options." last.log
grep -q "^run\." library.conf
grep -Fx "peel_resolution = 1.25" settings.conf
grep -Fx "peel_screen_fit = stretch" games/*.conf
! grep -q "^peel_resolution" /data/banana/settings.conf
grep -q Virtual-1 last.log
grep -q Virtual-2 last.log
# The bundled Panfrost build cannot create a device on virtio-gpu.
grep -Fq "virtio_gpu: driver missing" standalone.log
grep -Fq "FATAL: gbm_create_device" last.log'
echo 'Picker and frontend handoff verified. GPU and gameplay still require hardware.'
