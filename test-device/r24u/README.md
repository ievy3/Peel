# Peel 3DS v0.1.2 · r24u

The [complete source archive](https://github.com/ievy3/Peel-3DS/releases/download/v0.1.2/Peel-3DS-v0.1.2-source.tar.gz) includes the patched core, Mesa 26.3.1, dependencies, menu, build scripts and notices. The core uses Azahar RF at 249b6c58e719dddc5a4aad1b5d2d432047e42320 as its upstream base. See [credits](../../THIRD_PARTY.md) for earlier work.

## v0.1.4 pre-release

The checksums and manifest here describe the v0.1.2 base. The [state build](../state/build-core.sh) now adds save states to both core variants. The v0.1.4 source archive includes an updated top-level runtime manifest and preserves the base manifest under r24u/.

## Release inputs

These steps belong to the v0.1.2 source archive and the v0.1.2 checkout. Current packages use the driver from [mesa/build.sh](../../drivers/mesa/README.md), which keeps its own build ID, so caches are [filled again once](../../drivers/mesa/README.md#build-id-and-shader-cache).

- Apply the core patch once to the v0.1.1 source archive's core directory. The Mesa patch starts from Peel's modified v0.1.1 driver sources. Both are already applied in the v0.1.2 archive.
- The source bundle keeps the base game frontend in `front/`. The build applies [`standalone/play-card/front.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.1.2/test-device/play-card/front.patch) to a temporary copy. The second core also applies `dynamic-core.patch` and adds `peel_dynamic.h` to `src/video_core/` in a separate tree.
- The original r24u binary and the optional dynamic variant use the same shader cache pin and Mesa driver. The driver build ID is 7079c2e718ed15602c902e85e9c3b2f1588737f9. Keep its generated ID when rebuilding. The release driver uses a new cache namespace.
- The checksum list records the input kit paths. The runtime paths start inside the application. Both patches are in this directory. The [runtime manifest](peel-runtime.json) describes the installed files.

The menu memory helper source is in `standalone/menutrim/` in this archive. Its checksum is in the runtime manifest. The launcher restricts it to RG DS Plus on BananaOS 0.7.0, 0.8.0 or 0.8.1.

## Rebuild

From the root of an empty extraction of the complete source archive, run the commands below. See [dependencies](../README.md#build-from-pinned-inputs). The first installation ZIP supplies Store artwork, homebrew, fonts and notices. The second supplies the pinned Mesa files. Local builds carry a +local marker.

~~~sh
python3 r22/build.py --check-only
bash packaging/build.sh ../Peel-3DS-v0.1.0-BananaOS-aarch64.zip "$PWD" ../Peel-3DS-v0.1.2-BananaOS-aarch64.zip ../Peel-3DS-local.zip
~~~

For a separate Mesa rebuild, use the cross file and options in this directory. Install the matching host mesa-clc and precomp compiler tools, Meson, Ninja and AArch64 build dependencies first. Run from the source bundle root.

~~~sh
meson setup driver-build mesa --cross-file r24u/cross-aarch64.ini $(awk '/^\[properties\]/{exit} / = /{printf "-D%s=%s ",$1,$3}' r24u/mesa-settings.ini)
ninja -C driver-build src/gallium/targets/dri/libgallium-26.3.1.so
aarch64-linux-gnu-strip -s driver-build/src/gallium/targets/dri/libgallium-26.3.1.so
~~~

Generated code and build IDs may differ between Mesa builds. Packaging verifies the original driver bytes, so use the bundled libraries to reproduce the release layout.
