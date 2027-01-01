# Continuous integration

GitHub Actions runs the tests in `tests/`, `test-device/`, `drivers/`, `patches/` and `tools/` on GitHub's Ubuntu 24.04 runners. The scripts in `tools/ci/` call each test the way its README documents it.

## Workflows

| Workflow | When | What |
|---|---|---|
| `ci.yml` | every pull request, every push to `main` that changes more than `assets/`, by hand | the four jobs below |
| `duolite.yml` | pull requests changing the Duo Lite port, shared platform tools, shared app, build entry point, pinned inputs or workflow, by hand | cross-build both ARM64 cores and app, test homebrew under QEMU, check the local ZIP |
| `cross-build.yml` | pull requests that change `platforms/rgds/`, `platforms/common/`, `src/`, `drivers/`, `patches/`, `vendor/`, `test-device/`, `tools/`, `build.sh` or the workflow itself, by hand | AArch64 cross build, including Mesa |
| `reproduce.yml` | changes to this workflow, by hand | two release-mode builds must be identical |
| `core-sources.yml` | changes to this workflow or its script, by hand | two commits must give the compiler the same core sources |
| `cheats-check.yml` | cheat data changes (unchanged) | cheat database tests and checks |
| `release-badges.yml` | releases, hourly (unchanged) | README badges |

### `ci.yml` jobs

| Job | Inputs | Checks |
|---|---|---|
| Host tests | repository only | `tests/test-manage.py`, `tests/test-update.py`, `drivers/mesa/test-driver.py`, `assets/test-bundle.py`, `tools/build/test-build.py`, `tools/build/test-apt.py`, `play-card/test-launch.sh`, `play-card/test-recovery.sh`, `r22/test-launcher.sh`, `sh -n` on the launcher scripts, `test-renderer.c`, `test-rec-avi.c`, `test-rec.c`, `r22/menu-test.cpp`, and that the tests leave `test-device/` unchanged |
| Source checks | v0.2.10 source archive | source hashes (`r22/build.py --check-only`, `front-after.sha256`); all core patches at `--fuzz=0` and without line offsets, the comparison of the patched `peel_api.h` with `include/peel_api.h`, the check that `include/peel_api.h` is the only copy, and the hash of the whole patched tree (`PEEL_CHECK_ONLY=1 state/build-core.sh`); the OpenGL and Vulkan source hashes including automatic scaling, the OpenGL-only series and its save, viewport, concurrent read and shader probes; `patches/core/test-tree.py`; refusal of a changed PGO profile; both renderer versions of `test-scale.cpp` with ASan and UBSan; `test-loader.sh`; `state/test-stream.cpp`; `state/test-archive.cpp`; `state/test-construct.cpp` with ASan and UBSan; `state/test-slots.cpp` |
| Menu and library host test | v0.2.10 source archive, three BananaOS UI fonts | `play-card/test.sh` |
| AArch64 tests (qemu-user) | v0.2.10 source archive and app ZIP | `test-session-arm.sh`, `r25.2/test-flags.sh`, `r25.2/test-install.py` (`QEMU=1`), `r30/test-shadow.cpp`, `state/test-core.c` with the bundled probe |

Each job prints a table of its checks and adds it to the run summary. A job keeps going after a failed check, so one run shows every failure.

### `cross-build.yml`

It installs the tools with `tools/setup-ubuntu.sh` and runs `build.sh --fast`, the [build command](build.md) for everyone without PGO and LTO. This builds the Mesa driver from the pinned upstream commit, both cores, the frontend, the library, `peel-cia`, `menutrim` and the `+local` package. The launcher tests of `test-device/build.sh` run as part of it. The job then checks the core exports and lists the SHA-256 of each output. The hashes of the cores do not match the release, which uses PGO and LTO. Under qemu-user the job resolves every library and symbol of the driver, the frontend, the library and both cores, and opens them. Nothing is drawn. The font, artwork, input test and notices come from `test-device/assets/assets.lock`, not from an installation ZIP.

The v0.2.10 app ZIP is downloaded only after the build, to compare its driver with the new one. The step fails if the architecture, SONAME, needed libraries, run path or exports differ. Other differences and a mismatch with `mesa/SHA256SUMS` are reported, because package updates on the runner can change the bytes. `package.py` always enforces `mesa/SHA256SUMS` for a release.

After the build, CI extracts `update.py` from the pinned v0.2.10 and v0.2.11 app ZIPs. [validate-package.py](../tools/ci/validate-package.py) runs both shipped updaters and the current updater on the new ZIP. Each must accept the package, run the library self-test under qemu-user and reject independent changes to `menutrim` and the retired dynamic core file.

Both older updaters check `dynamic_core.sha256` against `runtime/azahar_dynamic_libretro.so` before installing the new updater. Packages with `core_layout` set to `per-renderer` keep an eight-byte text file (`retired` followed by LF) at that path and set `dynamic_core.retired` to true. Only the OpenGL and Vulkan libraries are built and loaded. The current updater still checks the full dynamic library in older packages.

### `reproduce.yml`

Two runners build the package with PGO and LTO in different directories. A third job fails if the SHA-256 of any file differs. It runs by hand and when the workflow file itself changes.

### `core-sources.yml`

`tools/ci/compare-core-sources.sh` runs the `build-core.sh` of two commits in clean directories, with stand-ins for `cmake`, `strip` and `readelf`. It records the source tree at the moment a real build would compile each core, and fails on any difference in paths, contents, file modes or links, or in the CMake options without PGO. It proves that a change which only moves patches around changes nothing. A pull request is compared with its base. By hand, give the commit to compare with. A pull request that changes the core on purpose differs, so this does not run for every one. `patches/core/tree.lock` covers those in the source checks.

## Pinned inputs

The core, the BananaOS UI sources and the Mesa headers for the frontend are not in git yet, so CI uses release assets. `tools/ci/inputs.lock` lists each one with its size and SHA-256. `tools/ci/fetch-inputs.sh` refuses a file that differs. The lock currently pins:

- `Peel-3DS-v0.2.10-source.tar.gz` and `Peel-3DS-v0.2.10-BananaOS-aarch64.zip` from this repository's v0.2.10 release
- `Peel-3DS-v0.2.11-BananaOS-aarch64.zip` for the v0.2.11 updater
- the Mesa commit, tree and patches in `drivers/mesa/sources.lock` and Meson in `drivers/mesa/requirements.txt`
- `Inter-Medium.ttf`, `Inter-SemiBold.ttf` and `fusion-pixel-12px-proportional-zh_hans.ttf` from fixed BananaLinux commits (SIL Open Font License 1.1)

The build assembles `standalone/` from this checkout’s `test-device/`, `src/`, `drivers/`, `patches/` and `vendor/`, so the tests and patches under review are the ones that run. The archive's top-level `r22/` (source hash lists, `build.py`, the CMake build command and toolchain file) still comes from the archive, not from `test-device/r22`.

## What CI does not cover

- The AArch64 tests run the cores, installer and probe shipped in v0.2.10. A core change in a pull request is compiled by `cross-build.yml` but not run under qemu-user.
- No GPU, display, input device, sound device or real game. `smoke-vm.sh` needs a private BananaOS VM image and is not run. Device testing stays manual.
- Pull requests get no PGO build unless `reproduce.yml` runs. No release package is made. The test package is marked `+local` and is not kept. Only the Mesa libraries are compared with the release binaries.
- `assets/build-probe.sh` needs devkitPro and is not run. The input test is checked by its SHA-256.
- The source-built Mesa driver is loaded under qemu-user but draws nothing. Its rendering, speed and shader cache need a device.
- `r22/test.sh`, `changes/test.sh` and `changes/test-dynarmic.sh` need an r22-era build tree and are not run.
- `play-card/test.sh` runs without `SANITIZE=1`. Only the two `test-scale.cpp` and `state/test-construct.cpp` run with ASan and UBSan.
- Timing-based tests can fail on a slow or busy machine. A failure is reported as it is; it is not retried or hidden.

## Security

This section covers `ci.yml`, `cross-build.yml`, `reproduce.yml` and `core-sources.yml`. `release-badges.yml` keeps its write token to commit the badges.

- Triggers are `pull_request`, `push` and `workflow_dispatch`. `pull_request_target` is not used.
- The token is read-only (`contents: read`). No secrets are used. `actions/checkout` is pinned to a commit and does not keep credentials.
- Pinned inputs are downloaded over HTTPS only and must match the size and SHA-256 in `inputs.lock`. Mesa is fetched by commit and must match the commit, tree and patched source hash in `sources.lock`. Meson must match the SHA-256 in `requirements.txt`. Ubuntu packages, including those from the arm64 source that `setup-ubuntu.sh` adds, are checked by apt signatures.
- The pinned archives are the project's own release assets. Their sources and build scripts are compiled and run on the runner, and the shipped AArch64 binaries run under qemu-user, which does not isolate them. Trust in them rests on the SHA-256 pin.
- Pushes by `release-badges.yml` use `GITHUB_TOKEN`, which does not start other workflows. The `assets/**` filter only skips other pushes that change nothing else.

## Run locally

On Ubuntu 24.04 with the packages listed in each workflow:

```sh
bash tools/ci/run-host.sh
bash tools/ci/fetch-inputs.sh /tmp/peel-inputs peel-source-v0.2.10
bash tools/ci/run-source-checks.sh /tmp/peel-inputs/peel-source-v0.2.10
```

Set `PEEL_CI_CACHE` to a directory with files named after the first column of `inputs.lock` (for example `peel-source-v0.2.10`, not the release file name) to use local copies instead of downloading. They are checked the same way.

## Updating the pins

When a new release replaces v0.2.10 as the base, add its assets to `inputs.lock` with the sizes and SHA-256 published on the release, change the names in the workflows, and say so in the pull request.
