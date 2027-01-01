# Core patches

These patches turn the core of the v0.2.10 source archive into the Peel core. They are sorted by feature. Through v0.2.11 there was one patch for each development round, kept in the folders `r25.2` to `r35net`. The sorted patches give byte for byte the same sources.

[build-core.sh](../../test-device/state/build-core.sh) copies four whole files ([peel_state_core.inc, peel_state_stream.h](../../test-device/state), [shared-font.h](../../test-device/r29/shared-font.h) and [peel_lcd.h](../../test-device/lcd/peel_lcd.h)), then applies every line of [series](series) from the core root with `--fuzz=0`. A patch that only applies at other lines than it says is refused. The OpenGL build adds [dynamic-scaling.patch](dynamic/dynamic-scaling.patch) and then [opengl/series](opengl/series) to the finished tree. Both series reject offsets and fuzz. The Vulkan core is built from a copy of the finished tree with [core-0300-vulkan.patch](../../drivers/vulkan/BUILD.md), the dynamic patch, `auto-scale.patch`, `scanout-submit.patch`, `stream-watches.patch`, `kept-vertices.patch`, `null-texture.patch`, `pipeline-wait.patch`, `clip-distance.patch`, `command-memory.patch`, `left-over-bindings.patch`, `loop-first.patch`, `shader-inputs.patch`, `vert-plus.patch`, `light-bounds.patch`, `present-overlap.patch`, `image-blocks.patch`, `image-handoff.patch`, [opengl/16-romfs-reads.patch](opengl/16-romfs-reads.patch) and [opengl/32-plain-vertex-shaders.patch](opengl/32-plain-vertex-shaders.patch) in that order.

## Patches

| Patch | What it does |
| --- | --- |
| [01-runtime-support](01-runtime-support.patch) | The public header `peel_api.h`, metrics, the exit record, load diagnostics and the scope markers of the stall log |
| [02-save-states](02-save-states.patch) | Entry point and include path of the save states. The code is in [state](../../test-device/state). Loading creates a service and the callback of an arbiter before it reads what they refer to, keeps the console model of the state and prepares a waiting applet again. It does not need the thread that took the GPU, waits for a running title scan and replaces the timer of the cheats |
| [03-memory](03-memory.patch) | Gives empty pages back, trims released cache nodes, lets go of a replaced session and reclaims recompiled code |
| [04-speed-audio](04-speed-audio.patch) | Fast-forward, video clock control during it, normal-speed audio |
| [05-rendering](05-rendering.patch) | Frame skipping, half-scale targets, narrow texture copies, bounded fence waits, stale texture bindings, present timing |
| [06-shaders](06-shaders.patch) | Background writes of the disk caches, vertex shader reuse, spot light bounds, the disabled shadow texture, the shader wait log |
| [07-gpu-geometry-shaders](07-gpu-geometry-shaders.patch) | Geometry shaders on the GPU with background compilation |
| [08-titles-dlc](08-titles-dlc.patch) | Installation of CIA titles, updates and DLC |
| [09-mods-cheats-plugins](09-mods-cheats-plugins.patch) | Mod profiles, cheats, 3GX plugins and the checks of their files |
| [10-local-play](10-local-play.patch) | Local wireless rooms, Download Play, the optional wireless log |
| [11-system-services](11-system-services.patch) | Image camera, amiibo, language, shared fonts, sockets, HTTP |
| [12-stability](12-stability.patch) | Stall watch, synced save writes, checks of game files, a limit on repeated error reports |
| [13-lcd-filters](13-lcd-filters.patch) | LCD filters and color correction in the OpenGL and Vulkan presentation shaders |
| [14-mii](14-mii.patch) | The optional Mii selector callback for both renderers |
| [15-auto-region](15-auto-region.patch) | Use Korean retail metadata to resolve ambiguous region masks in Auto mode |
| [16-ahead-index](16-ahead-index.patch) | Bound the ARM64 translation lookup table independently of generated code size |
| [17-shader-jit-cache](17-shader-jit-cache.patch) | Limit compiled PICA shaders and keep prepared batches valid across eviction |
| [18-video-audio](18-video-audio.patch) | Keep audio on the emulated clock during governed video playback at normal speed |
| [19-video-entry](19-video-entry.patch) | Vectorize planar Y2R conversion on ARM64 and expose governed video playback to the audio frontend |
| [20-command-scan](20-command-scan.patch) | Skip unrelated registers and avoid repeated render target checks when scanning GPU command lists |
| [21-gpu-pages](21-gpu-pages.patch) | Track GPU-written cells and collect pages for protection in one pass |
| [22-startup-sync](22-startup-sync.patch) | Start syncing pending system files when the core finishes loading |
| [23-download-play](23-download-play.patch) | Bounded root directory lookup, compact game card layouts and child title checks |
| [24-video-transfer](24-video-transfer.patch) | Planar input copies, linear tiles and NEON output packing for Y2R |
| [25-save-wakes](25-save-wakes.patch) | Coalesce save worker wakeups and include failed directory syncs |
| [26-draw-commands](26-draw-commands.patch) | Reuse shader analysis within a draw, compare active uniform rows and consume consecutive PICA register writes directly |
| [27-vertex-stream](27-vertex-stream.patch) | Fetch adjacent four-component attributes together when all reads share a memory page |
| [28-video-formats](28-video-formats.patch) | NEON conversion of interleaved YUYV input and packing of RGB565 and RGB5A1 output for Y2R |
| [29-second-pass](29-second-pass.patch) | Compare a second scene pass by the registers and float uniforms that changed since the draw before, instead of a hash and a copy of all of them for each draw |
| [30-state-tables](30-state-tables.patch) | Write the page tables of a save state in blocks. The bytes in the state stay the same |
| [31-own-clock](31-own-clock.patch) | Leave a game that times its own frames out of the VBlank pacing, so that the threads it sleeps for can run (#111) |
| [32-system-files](32-system-files.patch) | Leave the system files that every start writes to normal writeback. Saves are still synced (#107) |
| [33-gpu-timing](33-gpu-timing.patch) | Let the frontend turn on the model of the 3DS GPU's own timing |
| [34-cache-syncs](34-cache-syncs.patch) | Sync the OpenGL shader cache at most once a minute (#107) |
| [35-vertex-log2](35-vertex-log2.patch) | Correct log2 of values below one in the arm64 vertex shader compiler |
| [27-bottom-selection](opengl/27-bottom-selection.patch) | Prefer a matching lower-screen copy without resizing shared images |
| [28-vert-targets](opengl/28-vert-targets.patch) | Recognize doubled-width upper viewports and padded LCD transfers for Vert+ |
| [29-vert-crop](opengl/29-vert-crop.patch) | Track the cropped upper image independently of the cached texture height |
| [30-scene-pressure](opengl/30-scene-pressure.patch) | Stabilize doubled Vert+ transitions and retire cold GL programs under memory pressure in skip mode |
| [31-vert-effects](opengl/31-vert-effects.patch) | Leave effect passes inside the upper image and the short batches of dense menus unscaled with Vert+ (#119) |
| [32-plain-vertex-shaders](opengl/32-plain-vertex-shaders.patch) | Write forward jumps of vertex shaders as conditions instead of a loop around a switch, and subroutines called once in place, so that drivers compile them sooner (also in the Vulkan core, not on Duo Lite) |
| [33-plain-cache-name](opengl/33-plain-cache-name.patch) | Keep the OpenGL shader cache of those in files of its own |
| [dynamic/dynamic-scaling](dynamic/dynamic-scaling.patch) | Automatic scale, for the OpenGL and Vulkan cores |
| [opengl/series](opengl/series) 13–16 | Same-size saves, ARM64 indexed reads, viewport seams and concurrent RomFS and compressed reads (16 is also in the Vulkan core) |
| [opengl/series](opengl/series) 17–25 | Shader jobs, bounded waits, scene preview, presentation, copy and vertex work, shader import and stand-in budget |
| [26-gl-blocking-lookahead](opengl/26-gl-blocking-lookahead.patch) | Prepare upcoming programs during mandatory waits in skip mode when memory allows |
| [opengl/scale-probes](opengl/scale-probes.patch) | Skip probes during holds and require fresh lower-screen evidence before reducing resolution |
| [opengl/stable-targets](opengl/stable-targets.patch) | Track rotating lower displays at fixed scale, prefer valid matching LCD copies and honor per-game bottom floors |
| [opengl/depth-sampling](opengl/depth-sampling.patch) | Avoid unused depth conversions when the final combiner replaces color and alpha with vertex color |
| [opengl/vert-scenes](opengl/vert-scenes.patch) | Recognize small flat overlay batches and separate short fades from sustained 2D menus |
| [opengl/vert-plus](opengl/vert-plus.patch) | Independent top LCD tracking, perspective detection and vertical clip scaling for 4:3 OpenGL output |
| [opengl/target-scale](opengl/target-scale.patch) | Rotating LCD buffers, cropped bottom output, slow upper 3D probes and surface reuse across scale changes |

## Order and dependencies

Only the complete series is meant to build. A tree with some of the patches may not compile, because `citra_libretro.cpp` and `peel_state_core.inc` call into several features.

- Patches 03 to 13 can use the headers of 01: `peel_runtime.h` (metrics, exit record), `peel_stall.h` and `peel_api.h`.
- The save state code in `state` uses 03 (node lists), 10 (no loads in a room) and 01 (stall log).
- Both renderers use the dynamic patch. The OpenGL series then modifies the copied scale controller and OpenGL sources, including the fixed-scale path. Keep its patches out of the common series.

Within the common series, eleven files are changed by more than one patch, which fixes the order there.

| File below `src` | Patches |
| --- | --- |
| `citra_libretro/citra_libretro.cpp` | 01, 02, 04, 08, 09, 10, 12 |
| `citra_libretro/CMakeLists.txt` | 02, 08, 11 |
| `citra_libretro/environment.cpp` | 04, 12 |
| `core/core.cpp` | 04, 09, 12 |
| `core/memory.cpp` | 03, 05, 12 |
| `core/memory.h` | 03, 05 |
| `video_core/pica/pica_core.cpp`, `pica_core.h` | 05, 07 |
| `video_core/renderer_opengl/gl_rasterizer.cpp` | 06, 07 |
| `video_core/renderer_opengl/renderer_opengl.cpp`, `renderer_opengl.h` | 05, 13 |

## Change or add a patch

Use Linux and a directory on a Linux file system. `SOURCE` is the extracted v0.2.10 source archive.

```sh
python3 patches/core/edit.py open SOURCE /tmp/core
cd /tmp/core
# Edit, then put the change into the patch it belongs to:
git add -A
git commit --fixup ':/05-rendering'
git rebase -i --autosquash base
cd -
python3 patches/core/edit.py save /tmp/core
```

The edit script manages the common series. Regenerate an OpenGL patch against the tree immediately before its entry in `opengl/series`, after the dynamic patch and the controller copy.

For a new common feature, commit it on top with a subject such as `14-name.patch` and one or two sentences below it. Put a fix into the patch of its feature instead of adding a patch for the fix, and name the issue in the commit of this repository. Change `peel_state_core.inc`, `peel_state_stream.h`, `shared-font.h` and `peel_lcd.h` in their own folders, not in a patch.

Then update [tree.lock](tree.lock). The common hash covers the completed series before the renderer patches. The OpenGL and Vulkan hashes include the scale controller and renderer-specific changes. Run `PEEL_CHECK_ONLY=1 bash test-device/state/build-core.sh SOURCE NEW_DIR` to validate all three trees. Inspect any difference before updating the corresponding hash.

## Checks

- [core-probe.py](core-probe.py) builds checks from the finished OpenGL sources. Pass `--vulkan-tree` with the Vulkan source directory to exercise both depth sampling guards on the same inputs. The [source checks](../../tools/ci/run-source-checks.sh) run them on the host. Use the same script with an AArch64 compiler for the device.

- **Every pull request:** `tree.lock` pins the SHA-256 of all paths, contents and links of both finished trees. `build-core.sh` checks the common tree and both renderer trees before compilation and in CI. This includes `peel_api.h`, which is also compared with [include/peel_api.h](../../test-device/include/peel_api.h). File modes are not in the lock, because they depend on the checkout.
- **Changes that must not change the sources:** [compare-core-sources.sh](../../tools/ci/compare-core-sources.sh) runs the build scripts of two commits and compares what the compiler gets: paths, contents, modes, links and CMake options. For the sorting of the patches it was run against `76736b3`, which has the patches of v0.2.11. That commit stays the reference, so the old patches are not kept here a second time.

The old build compared `peel_api.h` five times on the way. Four of these were versions between two rounds, which the new order no longer produces. `peel-cia`, the frontend and the tests compile against the one copy in [include](../../test-device/include/peel_api.h). The newer header only adds to the older ones and names one reserved field, so they build unchanged. `build-core.sh` refuses a second copy anywhere in `test-device`.

## Where the old patches went

The links show the files of v0.2.11.

| Old patch | Now in |
| --- | --- |
| [state/sparse](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/state/sparse.patch) | 03 |
| `state/peel_state_core.inc` and the lines `build-core.sh` added | 02; the changes later patches made to the file are now in the file itself |
| [r25.2/peel-core-r25](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r25.2/peel-core-r25.patch) | 01, 03, 04, 05, 06, 08, 09, `state` |
| [r25.2/distribution](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r25.2/distribution.patch) | 01, 08, 11 |
| [r25.3/fastforward-r25.3](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r25.3/fastforward-r25.3.patch) | 03, 04, 12 |
| [r26/render-r26](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r26/render-r26.patch) | 01, 05 |
| [r27/mods-language-r27](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r27/mods-language-r27.patch) | 01, 09, 11 |
| [r28/core-r28](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r28/core-r28.patch) | 05, 06 |
| [r29/core-r29](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r29/core-r29.patch) | 06 |
| [r29/shared-font](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r29/shared-font.patch), contributed by [XJChan](https://github.com/ievy3/Peel-3DS/pull/20) and adapted | 11 |
| [r30/core-r30](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r30/core-r30.patch) | 01, 09 |
| [r30/shadow-image](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r30/shadow-image.patch) | 06 |
| [r31/core-r31](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch) | 07 |
| [r34/core-27-ff-govern](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r34/core-27-ff-govern.patch) | 04 |
| [r34/core-29-ff-audio](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r34/core-29-ff-audio.patch) | 04 |
| [r35net/core-r35net](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-r35net.patch) | 10, 11 |
| [r35net/core-r35net.1-state-guard](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-r35net.1-state-guard.patch) | 10, `state` |
| [r35net/core-43-texture-narrow](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-43-texture-narrow.patch) | 05 |
| [r35net/core-43-format-guard](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-43-format-guard.patch) | 05 |
| [r35net/core-49-gpugs-background](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-49-gpugs-background.patch) | 07 |
| [r35net/core-0210-stability](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch) | 01, 05, 06, 07, 09, 10, 11, 12, `state` |
| [r35net/core-0211-memgrowth](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0211-memgrowth.patch) | 03, 05 |
| [r35net/core-0211-dlp](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0211-dlp.patch) | 10 |
| [r25.2/dynamic-core-r25](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r25.2/dynamic-core-r25.patch) | dynamic/dynamic-scaling with the shared scale controller |

The folders `changes`, `r22` and `r24u` hold patches that the source archive already contains. They are not applied again.

## Known problems, left as they are

- The dynamic patch applies with line offsets of up to 157 and leaves two `.orig` files in the source tree. They are not compiled. Making the patch again would remove them, which is a change of the tree.
- `state/sparse.patch` was missing from the patch list in `peel-runtime.json`. The list now comes from `series`.
- `play-card/dynamic-core.patch` and `play-card/build-dynamic.py` belong to r24u. The build does not use them.
