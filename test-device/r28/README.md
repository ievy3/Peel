# Peel 3DS v0.1.10 · r28

The two cores and Mesa form one runtime. Use all three files in [SHA256SUMS](SHA256SUMS). The cores write shader cache records on a background thread. The Panfrost driver can reuse fragment shader variants after a program binary is loaded by matching the vertex layout at draw time. The cache format, save format and [r27 API](../r27/peel_api.h) are unchanged.

## Package the pinned binaries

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

Follow the [build guide](../README.md#build-from-pinned-inputs). The core build applies [core-r28.patch](core-r28.patch) after r27 and before the dynamic scaling patch. It then applies [shared-font-r28.patch](shared-font-r28.patch) so a user-supplied `/data/peel/save/Azahar/sysdata/shared_font.bin` (or the matching path under `/data/3ds-dev/save` when that legacy folder exists) takes priority over the NAND shared font, and [resolution-r28.patch](resolution-r28.patch) to allow 2.5× and 3× internal resolution. It uses the existing r25.2 profile with PEEL_PGO=1. Keep ENABLE_BUILTIN_KEYBLOB off and SHADER_CACHE_VERSION_PIN at b82e1fb660199119d9179f90487cd2f9.

To reconstruct Mesa in an extracted source tree, run the following after replacing standalone with the current test-device directory.

```sh
python3 standalone/r25.2/mesa-source.py /path/to/Peel-3DS-v0.1.4-source.tar.gz
patch -d driver-source/mesa --batch --fuzz=0 -p1 < standalone/r26/mesa-pool-r26.patch
patch -d driver-source/mesa --batch --fuzz=0 -p1 < standalone/r28/mesa-draw-link-r28.patch
```

Use the [r26 settings](../r26/README.md) and build src/gallium/targets/dri/libgallium-26.3.1.so with Ninja. The supplied driver keeps the previous build ID because the shader compiler is unchanged. Preserve the newly generated ID if the compiler changes. Local core rebuilds use the pinned r28 driver and are marked +local.

For diagnosis, PAN_DRAW_LINK=0 disables the draw-time match. PEEL_GL_VERTEX_CACHE_LOG enables vertex cache statistics when set to an output path. Neither variable is needed for normal use.

The core patch follows the core's GPL-2.0-or-later license. The Mesa patch follows the MIT license of the affected files.
