# Mesa driver

The app ships its own Mesa 26.3.1 with the Panfrost driver for the Mali-G52. `build.sh` makes it from the upstream commit and ten Peel patches. No Peel release ZIP is needed.

## Sources

[sources.lock](sources.lock) pins the upstream commit, its Git tree, every patch and the patched result.

| Order | Patch | First used in |
| --- | --- | --- |
| 1 | [Shader reuse and NIR cache](patches/01-mesa-26.3.1-panfrost.patch) | Peel r14 and earlier |
| 2 | [Buffer mappings and GL thread](patches/02-mesa-bocache-glthread.patch) | Peel r14 |
| 3 | [Index ranges](patches/03-mesa26-glthread-keep-index-range.patch) | PeeledOS v8.1 |
| 4 | [Job overlap](patches/04-mesa26-panfrost-jm-overlap.patch) | PeeledOS v8.2 |
| 5 | [GL thread queue size](patches/05-mesa26-glthread-queue-size.patch) | PeeledOS v8.6 |
| 6 | [GL thread fences](patches/06-mesa26-glthread-async-fence-q2.patch) | PeeledOS v8.6 |
| 7 | [r24u](../../test-device/r24u/mesa-r22.1-to-r24u.patch) | v0.1.2 |
| 8 | [r26 memory pool](../../test-device/r26/mesa-pool-r26.patch) | v0.1.8 |
| 9 | [r28 fragment shader reuse](../../test-device/r28/mesa-draw-link-r28.patch) | v0.1.9 |
| 10 | [r29 shader cache](../../test-device/r29/mesa-cache-r29.patch) | v0.2.0 |

Patches 1 to 6 are unchanged copies from the [PeeledOS v8.6 tree](https://github.com/ievy3/PeeledOS/tree/v8.6/tools/peeledos). Only the file names have a number added. Patches 7 to 10 do not apply to upstream Mesa without them.

`source.sh` stops if the commit, the tree, a patch or the result differs, or if a patch needs fuzz or an offset. The result equals the driver sources in the v0.1.4 source archive with patches 8 to 10 applied. That archive only leaves out repository files such as CI settings.

## Build

The [build command](../../docs/build.md) for the whole app includes the driver. To build only the driver, run `bash tools/setup-ubuntu.sh` from the repository root on Ubuntu 24.04. It [sets up apt](../../docs/build.md) for arm64 packages and installs the compilers, LLVM 18, the arm64 libraries, `python3-venv` and the Python modules that Mesa needs (`python3-mako`, `python3-packaging`, `python3-yaml`).

It also installs Meson 1.12.1 in a virtual environment. Ubuntu's own Meson is too old for this Mesa. `--system-site-packages` lets Meson find the Python modules above. Without it the setup fails. `--ignore-installed` puts the pinned Meson into the environment even if the system has one.

```sh
PATH="$HOME/.local/share/peel-3ds/meson/bin:$PATH" bash drivers/mesa/build.sh /path/to/new-mesa
```

The script downloads Mesa from freedesktop.org. `PEEL_MESA_GIT` names another Git URL or a local repository, which must still give the pinned commit. The script first builds the shader tools for the PC, which need LLVM 18, then the driver with the [r24u settings](../../test-device/r24u/mesa-settings.ini) and [cross file](../../test-device/r24u/cross-aarch64.ini). The output has the files of `runtime/mesa` and `build.json` with the sources, tool versions, hashes and build ID. `JOBS=4` limits the load. `MESA_WORK=/path` keeps the build directories.

LLVM, Clang, libclc, the SPIRV translator and Meson run only on the PC. The shipped libraries need the same system libraries as before.

## Check

```sh
python3 drivers/mesa/driver.py verify /path/to/new-mesa
python3 drivers/mesa/driver.py compare /path/to/old/runtime/mesa /path/to/new-mesa
```

`verify` is also run by `build.sh`, `build-updater.sh` and `package.py` in test-device. It compares the whole source entry of `build.json` with [sources.lock](sources.lock), for a release and for a local build. A release must match [SHA256SUMS](SHA256SUMS) exactly. A local `--rebuilt` package accepts other bytes, but only with a complete `build.json` for the pinned sources.

`compare` fails on a different architecture, SONAME, library list or exported symbol, and when either driver has an RPATH or RUNPATH tag. Meson removes the tags when it installs. A string of X that stays in `.dynstr` is not a run path. It lists other differences by section. Those need an explanation and a test on the device.

## Build ID and shader cache

Panfrost uses the build ID of `libgallium` as the key of its shader cache. A driver with another ID does not read the old entries and compiles those shaders again. This protects users from shaders made by a different compiler.

The drivers of v0.1.8 to v0.2.10 were given the ID of the v0.1.2 driver after the build with [bid.py](../../test-device/r26/bid.py), because the shader compiler had not changed and the caches could stay. `build.sh` does not do that. It keeps the ID of the actual build.

The first start with a source-built driver therefore fills the driver cache again. The driver also refuses the linked programs that the core stored under the old ID. The core rebuilds each one when a game next draws with it, so a place visited before can pause once more. Going back to an older app version refuses the new programs in the same way, but the old driver entries are still valid if they are on the card, so those pauses are shorter.

## Compared with the driver in v0.2.10

The reference build used GCC 13.3.0-6ubuntu2~24.04.2 and the other versions in its `build.json`. All five libraries have the same code, data, exported symbols, SONAME, needed libraries and run path as the files in v0.2.10. Two sections differ.

| Section | Reason |
| --- | --- |
| `.comment` | It names the compiler package. The old `libgallium` mixed objects from two Ubuntu revisions of GCC 13.3.0, and the other four libraries came from the older one. |
| `.note.gnu.build-id` | The linker derives the ID from the contents, including `.comment`. The old `libgallium` also had its ID replaced. |

Neither section holds code that runs. The ID still matters, because it selects the shader cache.
