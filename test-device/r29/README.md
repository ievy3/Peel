# Peel 3DS v0.2.3-dev · r29

This pair adds [per-game shared fonts](shared-font.patch) after the r29 patch. [XJChan's original contribution](https://github.com/ievy3/Peel-3DS/pull/20) introduced the priority change. Peel opts in from a single game profile and validates the font with [shared-font.h](shared-font.h) before relocation. The pinned Mesa binary is unchanged. For the earlier binaries use [the v0.2.2 checksums](https://github.com/ievy3/Peel-3DS/blob/v0.2.2/test-device/r29/SHA256SUMS).

The two cores and Mesa form one runtime. Use all three files in [SHA256SUMS](SHA256SUMS). The cores reuse compiled vertex shaders across programs. Mesa skips unnecessary file lookups and spends less CPU time compressing new records. The cache format, save format and [r27 API](../r27/peel_api.h) are unchanged.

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

Follow the [build guide](../README.md#build-from-pinned-inputs). The core build applies [core-r29.patch](core-r29.patch) after r28 and before the dynamic scaling patch. It uses the existing r25.2 profile with PEEL_PGO=1. Keep ENABLE_BUILTIN_KEYBLOB off and SHADER_CACHE_VERSION_PIN at b82e1fb660199119d9179f90487cd2f9.

To reconstruct Mesa in an extracted source tree, run the following after replacing standalone with the current test-device directory.

```sh
python3 standalone/r25.2/mesa-source.py /path/to/Peel-3DS-v0.1.4-source.tar.gz
patch -d driver-source/mesa --batch --fuzz=0 -p1 < standalone/r26/mesa-pool-r26.patch
patch -d driver-source/mesa --batch --fuzz=0 -p1 < standalone/r28/mesa-draw-link-r28.patch
patch -d driver-source/mesa --batch --fuzz=0 -p1 < standalone/r29/mesa-cache-r29.patch
```

Use the [r26 settings](../r26/README.md) and build src/gallium/targets/dri/libgallium-26.3.1.so with Ninja. The supplied driver keeps the previous build ID because the shader compiler is unchanged. Preserve the newly generated ID if the compiler changes. Local core rebuilds use the pinned r29 driver and are marked +local.

The driver probes the in-memory index before opening each cache part. Entries added by another process may become visible only at the next start. A missed entry can be recompiled. The default zlib compression level for new writes is 1. Existing entries remain readable. Each compiler thread retains at most four vertex shaders and drops them when trimming below 200 MiB of available memory.

For comparisons only, PEEL_GL_KEEP_VS=0 disables this reuse, RGDS_DB_PROBE=0 disables the index check and RGDS_ZLIB_LEVEL=9 restores the previous compression level. Keep the experimental PEEL_GL_GENERAL_SHADOW switch off. Normal launches need no new variables.

The core patch follows the core's GPL-2.0-or-later license. The Mesa patch follows the MIT license of the affected files.
