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
vm() { ssh -q -i "$base/ssh-key" -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=3 -p $port root@127.0.0.1 "$@"; }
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
cd store/apps/peel3ds
test -x library && test -x runtime/peel
test -s probe.3dsx
if grep -Eq "zram|/proc/sys/|/usr/lib/peel" run-peel; then exit 1; fi
/lib/ld-linux-aarch64.so.1 --list ./library
export LD_LIBRARY_PATH=$PWD/runtime/mesa
for f in peel azahar_libretro.so mesa/gbm/dri_gbm.so; do
    /lib/ld-linux-aarch64.so.1 --list "./runtime/$f" >/dev/null
done' < "$archive"
# Simulate the Store yielding the displays. All changes disappear on exit.
vm "printf '#!/bin/sh\nexec sleep 180\n' >/run/pause-menu; chmod 755 /run/pause-menu; mount -o bind /run/pause-menu /usr/bin/banana-ui-session; killall -TERM banana-ui; sleep 2"
vm 'set -e
mkdir -p /data/roms/3ds /data/banana
echo "language = ko" >>/data/banana/settings.conf
touch "/data/roms/3ds/Pocket Native.sh" "/data/roms/3ds/.hidden.3ds"
cat >/run/test-tile <<EOF
export BANANA_TOP=Virtual-2 BANANA_TOUCH=virtio
timeout 50 /usr/libexec/banana/run-store-app "/data/store/tiles/Peel 3DS.sh"
EOF'
start_tile() {
    vm 'sh /run/test-tile' &
    tile=$!
}
expect_log() {
    vm "for i in \$(seq 1 25); do grep -F '$1' /data/peel/standalone.log 2>/dev/null && exit 0; sleep 1; done; cat /data/peel/standalone.log; exit 1"
}
start_tile
expect_log 'Library: 0 games, selected 1'
qmp capture empty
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
expect_log 'Library: 5 games, selected 6'
qmp key up
expect_log 'Library: 5 games, selected 5'
qmp capture picker
qmp key ret
status=0
wait "$tile" || status=$?
test "$status" -ne 124
expect_log 'Launching /run/card/roms/3ds/demo/테스트 & Peel.3DSX'
vm 'set -e
cd /data/peel
cat standalone.log last.log
grep -Fq "core=/data/store/apps/peel3ds/runtime/azahar_libretro.so game=/run/card/roms/3ds/demo/테스트 & Peel.3DSX save=/data/peel/save" last.log
grep -q Virtual-1 last.log
grep -q Virtual-2 last.log
# The bundled Panfrost build cannot create a device on virtio-gpu.
grep -Fq "virtio_gpu: driver missing" standalone.log
grep -Fq "FATAL: gbm_create_device" last.log'
echo 'Picker and frontend handoff verified. GPU and gameplay still require hardware.'
