# Build the package

Two commands on Ubuntu 24.04 (64-bit x86, WSL works too) turn a checkout into an installable ZIP.

```sh
bash tools/setup-ubuntu.sh          # once, installs packages with sudo
bash build.sh /path/to/new-output
```

`setup-ubuntu.sh` adds Ubuntu's arm64 package source, installs the packages in [toolchain.lock](../tools/build/toolchain.lock) and puts the pinned Meson into `~/.local/share/peel-3ds/meson`. Set `PEEL_MESON` for both commands to use another directory.

`build.sh` downloads the pinned [v0.2.10 source archive](../tools/ci/inputs.lock) and the pinned [Mesa commit](../test-device/mesa/README.md), then builds the driver, both cores with PGO and LTO, the menus and the package. No installation ZIP is used. The output directory appears only when every step has passed.

| Output | Content |
| --- | --- |
| `Peel-3DS-local.zip` | the package, marked `+local` |
| `azahar_libretro.so`, `azahar_dynamic_libretro.so`, `peel`, `library`, `peel-cia`, `menutrim`, `mesa/` | the programs inside it |
| `build.json` | commit, source archive, tool versions and file hashes |
| `SHA256SUMS` | the hash of every file above |

| Option | Use |
| --- | --- |
| `--fast` | cores without PGO and LTO, to check that the sources build. CI uses it |
| `--source <file>` | a local copy of the source archive. It must have the pinned hash |
| `--strict` | stop if a build tool has another version than the lock |
| `JOBS=4` | limit the load |
| `MESA_DRIVER=<directory>` | reuse a finished `test-device/mesa/build.sh` output |

A local package is not a release. A release needs the pinned cores and driver and a [signature](release-signing.md).

## Same input, same output

The same commit and tool versions give the same files in any directory. `SHA256SUMS` of two builds can be compared directly.

- The cores are compiled at the path of the release build, `/root/build/peel-r22-9467905`. GCC matches part of the PGO profile by source path, so another path gives a different, less optimized core. `state/release-path.sh` shows the temporary build directory there in a mount namespace that only the compiler sees. This needs unprivileged user namespaces, root or sudo. With `--fast` only the path inside error messages is fixed, which needs none of them.
- The build time in the core is fixed in `state/build-core.sh`.
- Flags and build settings from the caller's environment are dropped, and Ubuntu's own tools come first in `PATH`.
- The PGO profile, the source archive, the Mesa sources, Meson and the assets are pinned by SHA-256 or commit.

The cores in v0.2.10 have other hashes than a build from this repository. They were compiled before some comments, one function name with its log line and the amiibo series names were reworded for the published sources. The other C and C++ code is the same, and from the earlier sources this build gives the fixed v0.2.10 core byte for byte. `r35net/SHA256SUMS` still pins the v0.2.10 cores, and a release package accepts only those.

Ubuntu updates its packages. With another compiler version the files can differ. `build.sh` then names each package that differs from the lock and notes it in `build.json`. Change the lock only together with a comparison of the results.

The [Reproducible build](../.github/workflows/reproduce.yml) workflow builds twice on separate runners in directories of different length and compares every file. Start it by hand before a release or after a change to the build.
