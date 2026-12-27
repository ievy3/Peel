# Peel 3DS v0.2.3 · r29

The patches named on this page are the separate ones used through v0.2.11. Their code is now in the [core patches sorted by feature](../../patches/core/README.md).

This pair adds [per-game shared fonts](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r29/shared-font.patch) after the r29 patch. [XJChan's original contribution](https://github.com/ievy3/Peel-3DS/pull/20) introduced the priority change. Peel opts in from a single game profile and validates the font with [shared-font.h](shared-font.h) before relocation. The pinned Mesa binary is unchanged. For the earlier binaries use [the v0.2.2 checksums](https://github.com/ievy3/Peel-3DS/blob/v0.2.2/test-device/r29/SHA256SUMS).

The two cores and Mesa form one runtime. Use all three files in [SHA256SUMS](SHA256SUMS). The cores reuse compiled vertex shaders across programs. Mesa skips unnecessary file lookups and spends less CPU time compressing new records. The cache format, save format and [r27 API](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r27/peel_api.h) are unchanged. A driver built from source keeps the same format but has another build ID, so caches are [filled again once](../../drivers/mesa/README.md#build-id-and-shader-cache).

## Package the pinned binaries

Use a fresh input directory with these paths. `runtime/mesa` is the complete output of [mesa/build.sh](../../drivers/mesa/README.md), including `build.json`.

```text
runtime/azahar_libretro.so
runtime/azahar_dynamic_libretro.so
runtime/mesa/
```

From the repository root, choose an unused output path. The script checks the cores against [r35net/SHA256SUMS](../r35net/SHA256SUMS) and the driver against [mesa/SHA256SUMS](../../drivers/mesa/SHA256SUMS) before the build, and the packager checks them again. The extracted v0.1.4 source supplies the base manifest. The menu helper is compiled from [menutrim.c](../menutrim/menutrim.c). The font, artwork, input test and notices come from the [asset list](../assets/README.md). No installation ZIP is an input.

```sh
bash test-device/build-updater.sh /path/to/extracted-v0.1.4-source /path/to/output.zip /path/to/inputs
```

## Rebuild from source

Follow the [build guide](../README.md#build-from-pinned-inputs). The core build applies [core-r29.patch](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r29/core-r29.patch) after r28 and before the dynamic scaling patch. It uses the existing r25.2 profile with PEEL_PGO=1. Keep ENABLE_BUILTIN_KEYBLOB off and SHADER_CACHE_VERSION_PIN at b82e1fb660199119d9179f90487cd2f9.

Build Mesa with [mesa/build.sh](../../drivers/mesa/README.md). It starts from upstream Mesa 26.3.1 and applies all ten Peel patches, including six from before r24u that the v0.1.4 source archive already contains. The SHA256SUMS file in this directory lists the driver shipped up to v0.2.10, which had the build ID of the v0.1.2 driver. Local core rebuilds are marked +local.

The driver probes the in-memory index before opening each cache part. Entries added by another process may become visible only at the next start. A missed entry can be recompiled. The default zlib compression level for new writes is 1. Entries written by a driver with the same build ID remain readable. Each compiler thread retains at most four vertex shaders and drops them when trimming below 200 MiB of available memory.

For comparisons only, PEEL_GL_KEEP_VS=0 disables this reuse, RGDS_DB_PROBE=0 disables the index check and RGDS_ZLIB_LEVEL=9 restores the previous compression level. Keep the experimental PEEL_GL_GENERAL_SHADOW switch off. Normal launches need no new variables.

The core patch follows the core's GPL-2.0-or-later license. The Mesa patch follows the MIT license of the affected files.
