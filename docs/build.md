# Build the package

The default target is RG DS and RG DS Plus. Explicit `--target rgds` uses the same path.
For experimental Duo Lite instructions, see [Duo Lite](#duo-lite).

Two commands on Ubuntu 24.04 (64-bit x86, WSL works too) turn a checkout into an installable ZIP.

```sh
bash tools/setup-ubuntu.sh          # once, installs packages with sudo
bash build.sh /path/to/new-output
```

`setup-ubuntu.sh` sets up apt for arm64 packages, installs the packages in [toolchain.lock](../tools/build/toolchain.lock) and puts the pinned Meson into `~/.local/share/peel-3ds/meson`. Set `PEEL_MESON` for both commands to use another directory.

Ubuntu serves arm64 packages from another server than the usual ones. The script therefore makes two changes to the apt sources. `python3 tools/build/apt_arm64.py plan` shows them without changing anything.

- Entries for Ubuntu's own archive (`archive.ubuntu.com`, `security.ubuntu.com` and the country servers) get `Architectures-Remove: arm64`, or `arch-=arm64` in a `.list` file. If they leave out another architecture already, arm64 joins it. To undo it, take that out again.
- `/etc/apt/sources.list.d/peel-3ds-arm64.sources` is added, unless a source for arm64 is there already. An own arm64 mirror is used as it is.

No other entry is changed. If one is in the way, such as a mirror of Ubuntu that does not say which architectures it has, the script names it and stops before the first change. It also stops if apt itself would then read anything else differently. Disabled entries do not count. Running it again changes nothing.

`build.sh` downloads the pinned [v0.2.10 source archive](../tools/ci/inputs.lock) and the pinned [Mesa commit](../drivers/mesa/README.md), then builds the driver, both renderer cores with PGO and LTO, the menus and the package. No installation ZIP is used. The output directory appears only when every step has passed.

| Output | Content |
| --- | --- |
| `Peel-3DS-local.zip` | the package, marked `+local` |
| `azahar_libretro.so`, `azahar_vulkan_libretro.so`, `peel`, `library`, `peel-cia`, `menutrim`, `mesa/` | the programs inside it |
| `build.json` | commit, source archive, tool versions and file hashes |
| `SHA256SUMS` | the hash of every file above |

| Option | Use |
| --- | --- |
| `--fast` | cores without PGO and LTO, to check that the sources build. CI uses it |
| `--source <file>` | a local copy of the source archive. It must have the pinned hash |
| `--strict` | stop if a build tool has another version than the lock |

`build.sh` takes these settings from the environment and drops all others, such as `CC`, `CMAKE_CXX_COMPILER_LAUNCHER`, `PKG_CONFIG_PATH` and `SOURCE_DATE_EPOCH`. Programs come from Ubuntu's own directories, and the build sees an empty home directory. The settings of your git do not count for `build.json` either.

| Variable | Use |
| --- | --- |
| `JOBS=4` | limit the load |
| `MESA_DRIVER=<directory>` | reuse a finished `drivers/mesa/build.sh` output. It is taken as it is |
| `GPU_DRIVER=<directory>` | add the [Vulkan driver](../drivers/vulkan/BUILD.md#driver) binaries. Without them the package has no Vulkan driver of its own |
| `PEEL_MESON` | directory of the pinned Meson, as for `setup-ubuntu.sh` |
| `PEEL_MESA_GIT` | another server for the pinned Mesa commit |
| `PEEL_CI_CACHE` | directory with downloaded inputs. They must have the pinned hashes |
| `TMPDIR` | place for the temporary files, about 3 GB |
| `HOME` | only to find Meson |
| `http_proxy`, `https_proxy`, `all_proxy`, `no_proxy` | network access, in lower or upper case |

A local package is not a release. A release needs the pinned cores and driver and a [signature](release-signing.md).

## Same input, same output

The same commit and tool versions give the same files in any directory, also inside the checkout. `build.json` notes whether the checkout had changes before the build started. An output of an earlier build in it counts as one. `SHA256SUMS` of two builds can be compared directly.

- The cores are compiled at the path of the release build, `/root/build/peel-r22-9467905`. GCC matches part of the PGO profile by source path, so another path gives a different, less optimized core. `state/release-path.sh` shows the temporary build directory there in a mount namespace that only the compiler sees. This needs unprivileged user namespaces, root or sudo. With `--fast` only the path inside error messages is fixed, which needs none of them.
- The build time in the core is fixed in `state/build-core.sh`.
- Settings from the caller's environment are dropped, except those listed above.
- Text files have LF line ends in every checkout, also with Git for Windows.
- The PGO profile, the source archive, the Mesa sources, Meson and the assets are pinned by SHA-256 or commit.

The v0.2.10 archive supplies the base sources. This checkout adds the [core patches](../patches/core/README.md) before building any of the cores. [`tree.lock`](../patches/core/tree.lock) pins the common sources and the complete OpenGL and Vulkan trees. Both renderers include automatic scaling. The [Vulkan patches](../drivers/vulkan/BUILD.md) must apply without fuzz. The [Core sources](ci.md) workflow, which runs when the comparison itself changes or when started by hand, compares the resulting sources with a reference commit. The game frontend is compiled from [src/frontend](../src/frontend/README.md), not from the archive. A local package reports `v0.3.3+local`. The [runtime checksums](../test-device/r35net/SHA256SUMS) pin both release cores and Mesa for v0.3.3. The earlier v0.2.10 binaries predate edits to the published sources and have their own [checksums](https://github.com/ievy3/Peel-3DS/blob/v0.2.10/test-device/r35net/SHA256SUMS).

Ubuntu updates its packages. With another compiler version the files can differ. `build.sh` then names each package that differs from the lock and notes it in `build.json`. Change the lock only together with a comparison of the results.

The [Reproducible build](../.github/workflows/reproduce.yml) workflow builds twice on separate runners and compares every file. One of them uses a longer directory, an output inside the checkout and unsuitable settings in its environment. Start it by hand before a release or after a change to the build.

For older build notes, checksums and development plans, see the [development archive](archive/README.md).

## Shared app sources

Edit the [game frontend](../src/frontend/README.md) in `src/frontend/`, the picker in
`src/library/` and [Play Card and pause menu sources](../src/menu/) in `src/menu/`.
Both builds use [sources.sh](../test-device/sources.sh) to assemble a temporary
`standalone/` tree with the paths expected by the pinned build scripts.

The [shared runtime](../src/runtime/) supplies `play.sh`, `run-peel` and `manage.py`
at the app root, `core-options.cfg` in `runtime/` and headers in the build tree’s
`standalone/play-card/` directory. Each target supplies its own tile launcher in
[platforms/](../platforms/README.md). The RG DS package still installs
`store/tiles/Peel 3DS.sh`.

### Drivers, patches and bundled files

| Checkout | Build tree |
| --- | --- |
| [drivers/mesa](../drivers/mesa/README.md) | `standalone/mesa/` |
| [drivers/vulkan](../drivers/vulkan/BUILD.md) and [patches/vulkan](../patches/vulkan/) | `standalone/vulkan/` |
| [patches/core](../patches/core/README.md) | `standalone/patches/core/` |
| [patches/ui](../patches/ui/) | `standalone/play-card/` |
| [vendor](../vendor/) | `standalone/vendor/` |

The Mesa source lock records paths relative to `standalone/`. The last four
patches still come from `test-device/r24u`, `r26`, `r28` and `r29`. Keep device-specific
patches with their target in `platforms/`.

Keep `test-device/whats-new.tsv` in each release tag. Installed updaters request that
exact path before downloading the package. The installed file remains
`runtime/whats-new.tsv`. Run `python3 -B tests/test-update.py` to check the preview
and updater compatibility on Linux.

## Duo Lite

Build from a Linux filesystem. Use a fresh output directory.

```sh
bash tools/setup-ubuntu.sh qemu-user libgles2:arm64 libegl1 libgles2 libgl1-mesa-dri
JOBS=4 PEEL_PROBE=1 bash build.sh --target duolite /path/to/duolite-output
```

The output contains `Peel-DuoLite-local.zip` and `SHA256SUMS`. It uses the installed OS's
Mesa stack. Do not set `MESA_DRIVER` or `GPU_DRIVER` for this target. Both cores use the
shared patch series, ARMv8-A and no PGO or LTO. The tile checks the board marker. The build sets the paths
in the launcher and Python tools. Saves stay under `/data/peel-duolite`. The Duo Lite app cannot install RG DS updates.

The tile launches Peel’s own library. The library, pause menu, settings and game frontend
ship together. Firmware maintainers can provide their own menu integration separately.
The app does not require a particular firmware fork or call a system Peel launcher.
A firmware copy that also uses `/data/peel-duolite` will share the same profile.
Use a private data mount for comparisons.

The [platform guide](../platforms/README.md) explains the build entry points, display
and input hooks, runtime paths and checks for each target. The Duo Lite staging step
patches the pinned external BananaOS UI and writes the target settings into the staged
launchers. The checkout keeps the RG DS defaults.

For local iteration only, `--reuse-cores RUN` accepts a trusted Duo Lite work directory
containing `base/` and `cores/`. Rebuild after changes to the core sources, patches or
compiler configuration. The default build and CI always compile the cores.
[Device checks and optional ARM64 Mesa tests](../platforms/duolite/README.ko.md)
cover the remaining steps. Software tests cannot confirm electrical panel routing,
physical controls or Adreno scanout.
