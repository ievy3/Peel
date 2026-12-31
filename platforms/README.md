# Peel platform targets

Run the repository build script from the checkout. Both commands need a new output directory.
See [Build](../docs/build.md) for dependencies, caches and optional core reuse.

| Target | Command | Graphics | Profile | Updates |
| --- | --- | --- | --- | --- |
| RG DS and RG DS Plus | `bash build.sh --target rgds out/rgds` | Bundled Mesa | `/data/peel` | Enabled |
| Duo Lite | `bash build.sh --target duolite out/duolite` | System Mesa | `/data/peel-duolite` | Disabled |

The Android app has its own build scripts. See [Android](../docs/android.ko.md) (Korean).

Omitting `--target` selects RG DS. The two RG DS models share a build. Their input
hook detects the built-in stick layout at runtime. The RG DS build still honors
`/data/3ds-dev` for existing installations.

## Adding a target

1. Add the target name to the allowlist and usage in [build.sh](../build.sh). Its
   `platforms/<target>/target.sh` runs in the sanitized shell after option validation.
   Validate driver and cache options there. Use a separate package ID and data directory.
2. Define the target in `platform.h`. Compare [RG DS](rgds/platform.h) and
   [Duo Lite](duolite/platform.h). Supply the DRM, panel, presentation, touch,
   menu and stick headers. Set the same include directory and
   `-DPEEL_PLATFORM_CONFIG='"platform.h"'` for all target translation units.
   The default header is selected in [peel_paths.h](../test-device/include/peel_paths.h).
   `PEEL_IDLE_HEADER` (dimming the bottom panel) and `PEEL_SWAP_HEADER` (trading the panels
   with a button) are optional. A target without them builds neither feature. Set
   `PEEL_TOP_LIGHT` and `PEEL_BOTTOM_LIGHT` when the backlights have other names than on RG DS.
3. Use [runtime.py](common/runtime.py) on a private staged copy of the app, as in
   [stage.py](duolite/stage.py). Shared settings in the header must be single
   JSON string or integer literals. After changing RG DS defaults, run
   `python3 platforms/common/runtime.py` to refresh the scripts in [src/runtime](../src/runtime/).
   Use `--check` to detect drift. Keep the tile launcher in the target directory.
4. Keep shared application code in `src/` and core patches in `patches/core/`.
   If the target needs extra core patches, implement `core-overlay.sh` and pass `--<target>` as the third argument
   to `state/build-core.sh`. It runs once after verification of the shared core and both
   renderer trees. Its argument contains `core-src/` and `vulkan/core-src/`.
5. Test the launchers, isolated save paths, controls and both renderers. Include the new
   target and `platforms/common/**` in the appropriate CI path filters. Keep platform
   tests with the target. The default host suite runs with `bash tools/ci/run-host.sh`.
