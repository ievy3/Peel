# PGO profiles

`opengl.tar.gz` and `vulkan.tar.gz` hold the GCC 13 execution counters of the two cores. They contain counts for each function and branch of the core, no game data. [build-core.sh](../state/build-core.sh) pins both by SHA-256 and uses the one of the renderer it builds.

The profile used up to v0.3.2 was made for the r25 core of v0.1.8. It had no counters for the Vulkan renderer or for code added or changed since, and GCC then optimizes that code without knowing which parts run.

## Making them again

Do this after larger changes to the code that runs for every draw. A function whose control flow changed is built without its counters until then.

1. Apply the patches as build-core.sh does. Build with `-mcpu=cortex-a55 -fprofile-generate=DIR -fprofile-update=prefer-atomic` in place of the profile flags, with LTO, at the release path (`state/release-path.sh`). Call `__gcov_dump()` from `retro_run` after a fixed number of frames: the counters are otherwise only written when the process ends.
2. Run each core on the device. The present counters come from a 3D scene with many draws, played with a warm shader cache for 1,640 frames, and the opening scenes of two other games for 1,800 frames each.
3. Merge the runs with `aarch64-linux-gnu-gcov-tool-13 merge -w 1,1`, pack the `.gcda` files without folders, and update the hashes in build-core.sh.
4. Compare both renderers before and after on the device. CPU cycles of the `GpuDecoder` thread for each frame vary less between runs than frame rates do.
