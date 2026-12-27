# Peel 3DS v0.1.10 · r28

The patches named on this page are the separate ones used through v0.2.11. Their code is now in the [core patches sorted by feature](../../patches/core/README.md).

The two cores and Mesa form one runtime. Use all three files in [SHA256SUMS](SHA256SUMS). The cores write shader cache records on a background thread. The Panfrost driver can reuse fragment shader variants after a program binary is loaded by matching the vertex layout at draw time. The cache format, save format and [r27 API](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r27/peel_api.h) are unchanged.

## Package the pinned binaries

These steps belong to the v0.1.10 checkout. Current packages use the driver from [mesa/build.sh](../../drivers/mesa/README.md), which keeps its own build ID, so caches are [filled again once](../../drivers/mesa/README.md#build-id-and-shader-cache).

Use a fresh input directory with these paths. The driver belongs under Mesa in the app.

```text
runtime/azahar_libretro.so
runtime/azahar_dynamic_libretro.so
runtime/mesa/libgallium-26.3.1.so
```

From the repository root, choose an unused output path. Other Mesa files come from the v0.1.4 installation ZIP. The script checks all three hashes before the build and the packager checks them again.

```sh
bash test-device/build-updater.sh /path/to/v0.1.0.zip /path/to/extracted-v0.1.4-source /path/to/v0.1.4.zip /path/to/output.zip /path/to/inputs
```

## Rebuild from source

Follow the [build guide](../README.md#build-from-pinned-inputs). The core build applies [core-r28.patch](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r28/core-r28.patch) after r27 and before the dynamic scaling patch. It uses the existing r25.2 profile with PEEL_PGO=1. Keep ENABLE_BUILTIN_KEYBLOB off and SHADER_CACHE_VERSION_PIN at b82e1fb660199119d9179f90487cd2f9.

To reconstruct Mesa in an extracted source tree, run the following after replacing standalone with the current test-device directory.

```sh
python3 standalone/r25.2/mesa-source.py /path/to/Peel-3DS-v0.1.4-source.tar.gz
patch -d driver-source/mesa --batch --fuzz=0 -p1 < standalone/r26/mesa-pool-r26.patch
patch -d driver-source/mesa --batch --fuzz=0 -p1 < standalone/r28/mesa-draw-link-r28.patch
```

Use the [r26 settings](../r26/README.md) and build src/gallium/targets/dri/libgallium-26.3.1.so with Ninja. The supplied driver keeps the previous build ID because the shader compiler is unchanged. Preserve the newly generated ID if the compiler changes. Local core rebuilds use the pinned r28 driver and are marked +local.

For diagnosis, PAN_DRAW_LINK=0 disables the draw-time match. PEEL_GL_VERTEX_CACHE_LOG enables vertex cache statistics when set to an output path. Neither variable is needed for normal use.

The core patch follows the core's GPL-2.0-or-later license. The Mesa patch follows the MIT license of the affected files.
