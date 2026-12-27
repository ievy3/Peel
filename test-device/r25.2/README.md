# Peel 3DS v0.1.8 · r25.2 distribution build

The patches named on this page are the separate ones used through v0.2.11. Their code is now in the [core patches sorted by feature](../../patches/core/README.md).

The input is the r24u source tree in the release source archive. The fixed core uses the streaming save-state changes in `standalone/state`, then `peel-core-r25.patch` and `distribution.patch`. The dynamic build also uses `dynamic-core-r25.patch`. The two cores share the r24u state folder. Use regular in-game saves when changing games, updates or builds.

The r25.2 changes release resources after state loads, detach waiting threads on shutdown, adjust GPU work and shader updates, and add title management, runtime counters and exit reporting. See [API.md](API.md). The distribution patch removes the ClCertA fallback, requires matching DLC tickets and makes TMD content hashes mandatory. The two fallback headers are absent from the source bundle. Built-in key data stays disabled. See the [build guide](../README.md#build-from-pinned-inputs).

For v0.1.8, apply the [r25.3 changes](../../docs/archive/r25.3/README.md) followed by [r26](../r26/README.md) and [r27](../../docs/archive/r27/README.md) before building either variant.

## Build settings

Use Ubuntu 24.04, GCC 13 for AArch64, Cortex-A55, Ninja and `PEEL_PGO=1` for LTO and profile feedback. The supplied GCC counters contain execution frequencies. The release used the path `/root/build/peel-r22-9467905/build`, and GCC matches the counters by object and source path. `state/release-path.sh` therefore shows any build directory at that path to the compiler. The parallel build defaults to six jobs. Set `JOBS` to adjust it. Leave PEEL_PGO unset for a functional build without profile feedback. Local builds use the +local suffix. Compiler and profile differences can change binary hashes.

The training profile of this release came from four local training sessions. Current builds use the [profiles of each renderer](../pgo/README.md). Regeneration is optional. For instrumented local builds use GCC profile generation on both C and C++, enable the PEEL_PGO_GEN hook, collect the counters at shutdown, and use a consistent build directory. No game data is needed for a normal rebuild. Shader cache pin and key blob settings come from `r22/rt11-build-command.json`.

## Validation

From the source root, with the release unpacked in a separate directory and qemu-user installed, run

```sh
app=/path/to/store/apps/peel3ds
QEMU=1 python3 -B standalone/r25.2/test-install.py "$app"
bash standalone/r25.2/test-flags.sh "$app/runtime"
bash standalone/play-card/test-session-arm.sh "$PWD" "$app/runtime"
```

The installer tests use synthetic packages and disposable save directories. They do not establish ownership or validate publisher signatures. The SHA256SUMS file pins the distributed pair and Mesa driver, not locally rebuilt objects.

## Driver sources

The v0.1.8 app build took the r26 driver from the v0.1.8 installation ZIP. Current builds use [mesa/build.sh](../../drivers/mesa/README.md). To rebuild the r26 driver separately, use Python 3.12 and the [v0.1.4 source asset](https://github.com/ievy3/Peel-3DS/releases/download/v0.1.4/Peel-3DS-v0.1.4-source.tar.gz). From the root of the v0.1.8 source archive run

```sh
python3 standalone/r25.2/mesa-source.py /path/to/Peel-3DS-v0.1.4-source.tar.gz
patch --batch --fuzz=0 -d driver-source/mesa -p1 < standalone/r26/mesa-pool-r26.patch
meson setup driver-build driver-source/mesa --cross-file r24u/cross-aarch64.ini $(awk '/^\[properties\]/{exit} / = /{printf "-D%s=%s ",$1,$3}' r24u/mesa-settings.ini)
ninja -C driver-build src/gallium/targets/dri/libgallium-26.3.1.so
```

See [the r26 notes](../r26/README.md) for the shader cache build ID and the r24u instructions for the matching Mesa toolchain. The source extraction verifies SHA-256 first. The core and library build does not need this additional download.
