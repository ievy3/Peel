# Continuous integration

GitHub Actions runs the existing tests in `test-device/` on GitHub's Ubuntu 24.04 runners. CI changes no program behavior and edits no test. The scripts in `tools/ci/` call each test the way its README documents it.

## Workflows

| Workflow | When | What |
|---|---|---|
| `ci.yml` | every pull request, every push to `main` that changes more than `assets/`, by hand | the four jobs below |
| `cross-build.yml` | pull requests that change `test-device/`, `tools/ci/` or the workflow itself, by hand | AArch64 cross build, including Mesa |
| `cheats-check.yml` | cheat data changes (unchanged) | cheat database tests and checks |
| `release-badges.yml` | releases, hourly (unchanged) | README badges |

### `ci.yml` jobs

| Job | Inputs | Checks |
|---|---|---|
| Host tests | repository only | `test-manage.py`, `test-update.py`, `mesa/test-driver.py`, `assets/test-bundle.py`, `play-card/test-launch.sh`, `play-card/test-recovery.sh`, `r22/test-launcher.sh`, `sh -n` on the launcher scripts, `test-renderer.c`, `test-rec-avi.c`, `test-rec.c`, `r22/menu-test.cpp`, and that the tests leave `test-device/` unchanged |
| Source checks | v0.2.10 source archive | source hashes (`r22/build.py --check-only`, `front-after.sha256`); all core patches at `--fuzz=0` with every `peel_api.h` comparison (`PEEL_CHECK_ONLY=1 state/build-core.sh`); the dynamic core patch; `test-scale.cpp` with ASan and UBSan; `test-loader.sh`; `state/test-stream.cpp`; `state/test-slots.cpp` |
| Menu and library host test | v0.2.10 source archive, three BananaOS UI fonts | `play-card/test.sh` |
| AArch64 tests (qemu-user) | v0.2.10 source archive and app ZIP | `test-session-arm.sh`, `r25.2/test-flags.sh`, `r25.2/test-install.py` (`QEMU=1`), `r30/test-shadow.cpp`, `state/test-core.c` with the bundled probe |

Each job prints a table of its checks and adds it to the run summary. A job keeps going after a failed check, so one run shows every failure.

### `cross-build.yml`

It builds the Mesa driver from the pinned upstream commit with `test-device/mesa/build.sh`, both cores with `state/build-core.sh` without PGO or LTO, the frontend and library with `play-card/build.sh`, `peel-cia` and `menutrim`. It checks the core exports and lists the SHA-256 of each output. The hashes of the cores do not match the release. `PEEL_PGO=1` is left unset to keep the job short, and the release binaries also depend on the original build path and compiler (see `r25.2/README.md`). The v0.2.10 release was not made with the public `build.sh` alone. The frontend links against the new Mesa libraries. Under qemu-user the job resolves every library and symbol of the driver, the frontend, the library and both cores, and opens them. Nothing is drawn. The last step packages the results with `package.py --rebuilt`. The font, artwork, input test and notices come from `test-device/assets/assets.lock`, not from an installation ZIP.

The v0.2.10 app ZIP is downloaded only after the build, to compare its driver with the new one. The step fails if the architecture, SONAME, needed libraries, run path or exports differ. Other differences and a mismatch with `mesa/SHA256SUMS` are reported, because package updates on the runner can change the bytes. `package.py` always enforces `mesa/SHA256SUMS` for a release.

The same ZIP supplies the v0.2.10 `update.py`. `tools/ci/validate-package.py` runs its `validate()` and the current one on the new package, with the library's self-test under qemu-user and two of the BananaOS fonts below in their usual place. The old ZIP is only a reference and is never a build input.

## Pinned inputs

The core, the frontend base, the BananaOS UI sources and the Mesa headers for the frontend are not in git yet, so CI uses release assets. `tools/ci/inputs.lock` lists each one with its size and SHA-256. `tools/ci/fetch-inputs.sh` refuses a file that differs. The lock currently pins:

- `Peel-3DS-v0.2.10-source.tar.gz` and `Peel-3DS-v0.2.10-BananaOS-aarch64.zip` from this repository's v0.2.10 release
- the Mesa commit, tree and patches in `test-device/mesa/sources.lock` and Meson in `test-device/mesa/requirements.txt`
- `Inter-Medium.ttf`, `Inter-SemiBold.ttf` and `fusion-pixel-12px-proportional-zh_hans.ttf` from fixed BananaLinux commits (SIL Open Font License 1.1)

The archive's own `standalone/` directory is replaced by this checkout's `test-device/`, so the tests and patches under review are the ones that run. The archive's top-level `r22/` (source hash lists, `build.py`, the CMake build command and toolchain file) still comes from the archive, not from `test-device/r22`.

## What CI does not cover

- The AArch64 tests run the cores, installer and probe shipped in v0.2.10. A core change in a pull request is compiled by `cross-build.yml` but not run under qemu-user.
- No GPU, display, input device, sound device or real game. `smoke-vm.sh` needs a private BananaOS VM image and is not run. Device testing stays manual.
- No PGO build and no release package. The test package is marked `+local` and is not kept. Only the Mesa libraries are compared with the release binaries.
- `assets/build-probe.sh` needs devkitPro and is not run. The input test is checked by its SHA-256.
- The source-built Mesa driver is loaded under qemu-user but draws nothing. Its rendering, speed and shader cache need a device.
- `r22/test.sh`, `changes/test.sh` and `changes/test-dynarmic.sh` need an r22-era build tree and are not run.
- `play-card/test.sh` runs without `SANITIZE=1`. Only `test-scale.cpp` runs with ASan and UBSan.
- Timing-based tests can fail on a slow or busy machine. A failure is reported as it is; it is not retried or hidden.

## Security

This section covers `ci.yml` and `cross-build.yml`. `release-badges.yml` keeps its write token to commit the badges.

- Triggers are `pull_request`, `push` and `workflow_dispatch`. `pull_request_target` is not used.
- The token is read-only (`contents: read`). No secrets are used. `actions/checkout` is pinned to a commit and does not keep credentials.
- Pinned inputs are downloaded over HTTPS only and must match the size and SHA-256 in `inputs.lock`. Mesa is fetched by commit and must match the commit, tree and patched source hash in `sources.lock`. Meson must match the SHA-256 in `requirements.txt`. Ubuntu packages, including the arm64 ports source in `cross-build.yml`, are checked by apt signatures.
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
