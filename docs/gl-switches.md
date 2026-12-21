# Graphics switch inventory

This page lists every environment variable whose name starts with `PEEL_GL_` or `AZAHAR_GL_`. It covers 100 switches: 76 `PEEL_GL_` and 24 `AZAHAR_GL_`. Nothing was changed or removed for it.

The survey used the v0.2.10 sources: the core after all patches in [build-core.sh](../test-device/state/build-core.sh), the Mesa patches, the app and [run-peel](../test-device/run-peel). Switches added later are not covered. Related variables with other prefixes, such as `PAN_`, `PEEL_PICA_` and `MESA_`, appear only where a listed switch depends on them.

## Main results

- The core reads all 100 switches. No name is left over without code.
- `run-peel` names 34 of them. It can set 30, mentions three only in comments and only clears one.
- 7 switches are removal candidates and 9 need another experiment. Removal needs the owner's choice and a separate pull request.
- Most switches were never measured on their own. This page says so instead of guessing.

| Class | Meaning | Switches |
| --- | --- | ---: |
| A | Must stay. A user setting or a basis for other switches | 9 |
| B | Needed for performance | 36 |
| C | Kept for compatibility, memory safety or recovery | 23 |
| D | Development and diagnosis only | 16 |
| E | Duplicate or unused, removal candidate | 7 |
| F | Needs another experiment | 9 |

### Removal candidates (E)

| Switch | Reason |
| --- | --- |
| [`PEEL_GL_PIPELINE_RELAX`](#peel_gl_pipeline_relax) | Slower on the device |
| [`PEEL_GL_PACE_EVERY_IMAGE`](#peel_gl_pace_every_image) | Pacing test that found no improvement on the device |
| [`PEEL_GL_GENERAL_SHADOW`](#peel_gl_general_shadow) | No better than the default on the device |
| [`AZAHAR_GL_HALF_COMBINERS`](#azahar_gl_half_combiners) | Almost no gain, and colours change |
| [`PEEL_GL_FS_UBO_SKIP`](#peel_gl_fs_ubo_skip) | No gain on the device |
| [`PEEL_GL_FS_UNIFORM_DELTA`](#peel_gl_fs_uniform_delta) | Replaced by `PEEL_GL_FS_UNIFORM_READ` |
| [`PEEL_GL_VERTEX_COPY_FAST`](#peel_gl_vertex_copy_fast) | No gain on the device |

### Needs another experiment (F)

| Switch | Next step |
| --- | --- |
| [`PEEL_GL_SKIP_UNCHANGED_PRESENT`](#peel_gl_skip_unchanged_present) | Find the timing change before any use |
| [`PEEL_GL_NO_PRELOAD_FULL_OVERWRITE`](#peel_gl_no_preload_full_overwrite) | Measure in a GPU-bound scene, or remove |
| [`AZAHAR_GL_INLINE_BRANCHES`](#azahar_gl_inline_branches) | Compare all four on and off combinations with `PEEL_GL_VS_STRAIGHT_JUMPS`, then decide |
| [`PEEL_GL_VERTEX_STREAM_COPY`](#peel_gl_vertex_stream_copy) | Measure game speed on its own on the device, then decide |
| [`PEEL_GL_DRAW_MEMO`](#peel_gl_draw_memo) | Run check mode alone and explain the mismatches, then measure or remove |
| [`PEEL_GL_DRAW_MEMO_SURF`](#peel_gl_draw_memo_surf) | Run check mode alone, then measure or remove |
| [`PEEL_GL_DRAW_MEMO_VTX`](#peel_gl_draw_memo_vtx) | Run check mode alone with fixed index and page tracking settings, then measure or remove |
| [`PEEL_GL_GPU_GS_SLOTS`](#peel_gl_gpu_gs_slots) | Keep 1. Compare with 2 in a scene that often changes render targets |
| [`PEEL_GL_GPU_GS_NANMUL`](#peel_gl_gpu_gs_nanmul) | Keep until a game shows a need, or remove |

## Things to know before changing a switch

- **The process reads each value once.** Most are read at start and some at first use. Set them before launch.
- **Values are parsed differently.** Some switches accept only `1`, some treat anything except `0` as on, and two are on when the variable exists at all, even as `0`: `AZAHAR_GL_RT_NOFAST` and `PEEL_GL_PACE_EVERY_IMAGE`.
- **`run-peel` does not pass every value.** Check modes of `PEEL_GL_VS_DIRECT_UNIFORMS`, `PEEL_GL_KEEP_ATTACHMENTS`, `PEEL_GL_VERTEX_CACHE` and `PEEL_GL_FRAMESKIP` are dropped. It also clears `PEEL_GL_VERTEX_CACHE_LOG`, so the method in the [r28 notes](../test-device/r28/README.md) works only when the app is started without `run-peel`.
- **The general shader has hidden requirements.** `PEEL_GL_GENERAL_FS` needs `AZAHAR_GL_ASYNC_SHADERS=2`, `PEEL_GL_DIRECT_FS_UNIFORMS` and `PEEL_GL_LIGHT_BOUNDS` on, and `AZAHAR_GL_HALF_COMBINERS` off. Otherwise no draw uses the general shader. The switch still affects the shader cache file and a memory limit for compiler threads.
- **Some switches turn others off.** Check the "Depends on" line before comparing a switch with the app defaults, because the comparison may change two things.
- **Some switches select another shader cache file.** Changing one fills a new cache, so first visits pause again. The old file stays on the card. The entries below say which ones do this.
- **The packager looks for some names in the cores.** Removing `PEEL_GL_GPU_GS`, `PEEL_GL_KEEP_VS` or `PEEL_GL_VERTEX_CACHE_LOG` also needs a change in [package.py](../test-device/package.py).

## How to read the entries

- **Read in** gives the file and line below `src/` in the patched v0.2.10 core.
- **First seen in** names the patch as it was in v0.2.11. The [core patches](../test-device/patches/core/README.md) are sorted by feature since then.
- **Core default** applies when the variable is not set. **Set by the app** is what a normal launch through `run-peel` gives.
- **Fixed** means that `run-peel` overwrites a value from outside.
- **Device notes** and **PC notes** are unpublished notes by the maintainers. They cover single scenes and different core versions, so do not add the numbers together. Device means an RG DS Plus. Points are percentage points of full speed.
- **Removal risk** is a judgement from the code and the default, not a test result.

## Render thread, presentation and pacing

| Switch | Class | Core default | Set by the app | In use | Removal risk |
| --- | --- | --- | --- | --- | --- |
| [`AZAHAR_GL_RENDER_THREAD`](#azahar_gl_render_thread) | A | off | 1, fixed | Yes | High |
| [`AZAHAR_GL_RT_LATE_PRESENT`](#azahar_gl_rt_late_present) | B | off | 1, fixed | Yes | Medium |
| [`AZAHAR_GL_RT_NOFAST`](#azahar_gl_rt_nofast) | D | fast path on | Not set | Default path only | Low |
| [`PEEL_GL_PIPELINE_RELAX`](#peel_gl_pipeline_relax) | E | one late image | Not set | No | Low |
| [`PEEL_GL_RENDER_PACE`](#peel_gl_render_pace) | A | off | auto, from `peel_render_pace` | Yes | High |
| [`PEEL_GL_PACE_EVERY_IMAGE`](#peel_gl_pace_every_image) | E | off | Not set | No | Low |
| [`PEEL_GL_SKIP_UNCHANGED_PRESENT`](#peel_gl_skip_unchanged_present) | F | off | Not set | No | Low |
| [`PEEL_GL_NO_PRELOAD_FULL_OVERWRITE`](#peel_gl_no_preload_full_overwrite) | F | off | Not set | No | Low |
| [`PEEL_GL_COMPOSE_NODRAIN`](#peel_gl_compose_nodrain) | B | off | 1, caller may override | Yes | Medium |
| [`PEEL_GL_FENCE_WAIT_LIMIT`](#peel_gl_fence_wait_limit) | C | 10 | Not set | Yes, at its default | Medium |
| [`PEEL_GL_FRAMESKIP`](#peel_gl_frameskip) | A | off | 1, from `peel_frameskip` | Yes | High |
| [`PEEL_GL_FRAMESKIP_PACED`](#peel_gl_frameskip_paced) | D | off | Not set | No | Low |
| [`PEEL_GL_FRAMESKIP_TRACE`](#peel_gl_frameskip_trace) | D | off | Not set | No | Low |

### AZAHAR_GL_RENDER_THREAD

- **Purpose:** Gives the thread that decodes GPU commands its own OpenGL context, so the frontend thread only copies the finished image
- **Values:** 0 off, anything else on
- **Read in:** `video_core/gl_render_thread.cpp:95`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Builds with EGL support for the render thread
- **Affects:** All OpenGL work
- **Performance:** Not measured on its own
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needed by `AZAHAR_GL_ASYNC_SHADERS`, `AZAHAR_GL_HOST_DEPTH` and `PEEL_GL_SKIP_UNCHANGED_PRESENT`. The default of `AZAHAR_GL_PROGRAM_CAP` also depends on it.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_RT_LATE_PRESENT

- **Purpose:** Shows the previous image once more when the GPU has not finished the new one, instead of waiting
- **Values:** 1 on
- **Read in:** `video_core/renderer_opengl/renderer_opengl.cpp:452`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Only with images made on the render thread
- **Affects:** Presentation
- **Performance:** Device notes: no change in one GPU-heavy scene (73 to 77 % of full speed either way)
- **Memory:** Not measured
- **Compatibility:** Can add one VBlank of display delay in heavy scenes
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_RT_NOFAST

- **Purpose:** Turns off the shortcut that answers requests with nothing to do without going through the render thread
- **Values:** Set to anything, even 0: fast path off
- **Read in:** `video_core/renderer_opengl/gl_rasterizer.h:96`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Render thread on
- **Affects:** Flush and invalidate requests from other threads
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** Yes, restores the slower path
- **Tests:** No automated test sets it
- **Suggested action:** Keep for comparison, or remove with approval

### PEEL_GL_PIPELINE_RELAX

- **Purpose:** Allows two late presents in a row instead of one
- **Values:** 1 or more: two late images in a row
- **Read in:** `video_core/gl_timeline.h:87`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Presentation
- **Performance:** Device notes: one game lost about 10 points of speed and another dropped many frames
- **Memory:** Not measured
- **Compatibility:** Can add a frame of input delay
- **Depends on:** Needs `AZAHAR_GL_RT_LATE_PRESENT=1`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Removal candidate

### PEEL_GL_RENDER_PACE

- **Purpose:** Keeps a game that runs ahead of the display from making more images than the console would
- **Values:** 2 to 4 fixed VBlanks, auto, auto3, auto4
- **Read in:** `video_core/gpu.cpp:1439`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Completion of top-screen images
- **Performance:** PC notes: drawing work fell to about half in one game. The gain on the device is not recorded.
- **Memory:** Not measured
- **Compatibility:** Changes how often images are made, not the game speed
- **Depends on:** `run-peel` passes only auto and 2
- **Recovery use:** None recorded
- **Tests:** `test-device/smoke-vm.sh`
- **Suggested action:** Keep, user setting

### PEEL_GL_PACE_EVERY_IMAGE

- **Purpose:** Test for whether holding every top-screen image until the VBlank improves pacing. The early-completion path holds only an image in another buffer than the one before. The transfer path can also hold one in the same buffer.
- **Values:** Set to anything, even 0: on
- **Read in:** `video_core/gpu.cpp:71`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Completion of top-screen images
- **Performance:** Device notes: no improvement on the tested controls screen
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Not needed by `PEEL_GL_RENDER_PACE`. The experiment script describes using it with `PEEL_GL_RENDER_PACE=2`.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Removal candidate

### PEEL_GL_SKIP_UNCHANGED_PRESENT

- **Purpose:** Does not compose or copy an image again when nothing on the screens changed
- **Values:** 1 on
- **Read in:** `video_core/rasterizer_cache/surface_base.cpp:20`, `video_core/renderer_opengl/gl_present_skip.h:32`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Composition and the copy to the frontend
- **Performance:** Device notes: 83.8 to 91.0 % of full speed in one game
- **Memory:** Not measured
- **Compatibility:** Device notes: in-game events came about 90 VBlanks later when combined with other switches
- **Depends on:** Needs the render thread
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Find the timing change before any use

### PEEL_GL_NO_PRELOAD_FULL_OVERWRITE

- **Purpose:** Clears a target before a copy that overwrites all of it, so the GPU need not load the old contents
- **Values:** 1 on
- **Read in:** `video_core/renderer_opengl/gl_present_skip.h:37`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Full-surface copies
- **Performance:** Device notes: no measurable change in two scenes, and no change in GPU time on a third
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Measure in a GPU-bound scene, or remove

### PEEL_GL_COMPOSE_NODRAIN

- **Purpose:** Skips an extra flush when the Peel Mesa driver can create the fence without draining its queue
- **Values:** 1 on, 2 detect and time only
- **Read in:** `video_core/renderer_opengl/gl_peel_switches.h:170`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Fence after composition
- **Performance:** Not measured on its own. Device notes: the per-draw group together with the asynchronous fence of the driver raised one heavy screen from 45.5 and 44.6 to 49.0 and 49.0 fps.
- **Memory:** Not measured
- **Compatibility:** Falls back to the flush with any other driver
- **Depends on:** Needs `PAN_GLTHREAD_ASYNC_FENCE=1` and Mesa patch 06
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_FENCE_WAIT_LIMIT

- **Purpose:** Ends and logs a wait that would otherwise hang forever
- **Values:** Seconds, 0 to 3600. 0 means no limit.
- **Read in:** `video_core/renderer_opengl/gl_fence_wait.h:27`
- **First seen in:** [`test-device/r35net/core-0210-stability.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch)
- **Applies:** Always
- **Affects:** Blocking waits for the GPU
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** Yes. 0 restores the unlimited wait.
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_FRAMESKIP

- **Purpose:** Leaves out every other top-screen image while the device is behind the game
- **Values:** 1 automatic, 2 always (testing)
- **Read in:** `video_core/peel_frameskip.h:72`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Top-screen draws and transfers
- **Performance:** Device notes: one heavy screen went from 49.8 to 60.0 fps of game speed, with fewer distinct images
- **Memory:** Not measured
- **Compatibility:** Two images in a row are never skipped. Games with one buffer or stereo output are not skipped.
- **Depends on:** `run-peel` sets `PEEL_FS_KEEP_FILLS=1` with it and passes only 1
- **Recovery use:** None recorded
- **Tests:** `test-device/smoke-vm.sh`, `test-device/play-card/test-recovery.sh`
- **Suggested action:** Keep, user setting

### PEEL_GL_FRAMESKIP_PACED

- **Purpose:** Skips only as many images as needed to catch up. For testing.
- **Values:** Nonzero on
- **Read in:** `video_core/peel_frameskip.h:81`
- **First seen in:** [`test-device/r26/render-r26.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r26/render-r26.patch)
- **Applies:** Always
- **Affects:** Top-screen draws and transfers
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_FRAMESKIP=1`. Ignored with 2.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for testing, or remove with approval

### PEEL_GL_FRAMESKIP_TRACE

- **Purpose:** Logs 80 fills, transfers and draws from VBlank 18000 on
- **Values:** Nonzero on
- **Read in:** `video_core/peel_frameskip.h:1121`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Log only
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_FRAMESKIP`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

## Shader programs and first visits

| Switch | Class | Core default | Set by the app | In use | Removal risk |
| --- | --- | --- | --- | --- | --- |
| [`AZAHAR_GL_ASYNC_SHADERS`](#azahar_gl_async_shaders) | A | off | 2 or 3, from `peel_shader_freeze` | Yes | High |
| [`AZAHAR_GL_ASYNC_BUDGET_MS`](#azahar_gl_async_budget_ms) | B | 40 | Not set | Only in mode 3 | Low |
| [`AZAHAR_GL_ASYNC_WORKERS`](#azahar_gl_async_workers) | B | 2 | Not set | Only in mode 3 | Low |
| [`AZAHAR_GL_ASYNC_WORKER3_FLOOR_MB`](#azahar_gl_async_worker3_floor_mb) | C | 200, or 160 in modes 1 and 2 with `PEEL_GL_GENERAL_FS` on | Not set | Yes, at its default | Medium |
| [`PEEL_GL_SHADER_AHEAD`](#peel_gl_shader_ahead) | B | off | 1, caller may override | Yes | High |
| [`PEEL_GL_SHADER_AHEAD_WORKERS`](#peel_gl_shader_ahead_workers) | B | 3 | Not set | Yes, at its default | Low |
| [`PEEL_GL_GENERAL_FS`](#peel_gl_general_fs) | B | off | 1, caller may override | Yes | High |
| [`PEEL_GL_GENERAL_FS_DUMP`](#peel_gl_general_fs_dump) | D | off | Not set | No | Low |
| [`PEEL_GL_GENERAL_SHADOW`](#peel_gl_general_shadow) | E | off | Not set | No | Low |
| [`PEEL_GL_KEEP_VS`](#peel_gl_keep_vs) | B | on | Not set | Yes, at its default | Medium |
| [`PEEL_GL_SHADER_WAIT_LOG_MS`](#peel_gl_shader_wait_log_ms) | D | 1000 | Not set | Yes, at its default | Low |
| [`AZAHAR_GL_PROGRAM_CAP`](#azahar_gl_program_cap) | B | 64 with the render thread, else 0 | 160, fixed | Yes | Medium |
| [`AZAHAR_GL_PROGRAM_CAP_MAX`](#azahar_gl_program_cap_max) | C | 1024 | Not set | Yes, at its default | Low |
| [`AZAHAR_GL_PROGRAM_MEM_MB`](#azahar_gl_program_mem_mb) | C | 0 | 170, fixed | Yes | Medium |
| [`AZAHAR_GL_PROGRAM_PRELOAD`](#azahar_gl_program_preload) | B | on | Not set | Yes, at its default | Medium |
| [`AZAHAR_GL_IDLE_WORK_MS`](#azahar_gl_idle_work_ms) | B | 8 | Not set | Yes, at its default | Low |
| [`AZAHAR_GL_PROGRAM_KEY_CHECK`](#azahar_gl_program_key_check) | D | off | Not set | No | Low |
| [`AZAHAR_GL_DUMP_SHADERS`](#azahar_gl_dump_shaders) | D | off | Not set | No | Low |
| [`PEEL_GL_CACHE_PUSH_WAIT_MS`](#peel_gl_cache_push_wait_ms) | C | 250 | Not set | Yes, at its default | Medium |
| [`PEEL_GL_CACHE_EXIT_WAIT_MS`](#peel_gl_cache_exit_wait_ms) | C | 2000 | Not set | Yes, at its default | Medium |

### AZAHAR_GL_ASYNC_SHADERS

- **Purpose:** Compiles programs on separate threads
- **Values:** 1 leave draws out, 2 wait, 3 wait up to a budget
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:563`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Shader compilation
- **Performance:** Device notes: mode 3 cut the longest first-visit pause from 7.8 to 7.9 s down to 0.64 to 1.1 s in one scene
- **Memory:** Not measured
- **Compatibility:** Mode 3 shows objects late while their programs compile. `run-peel` does not pass 1.
- **Depends on:** Needs the render thread, non-separable programs and a driver without geometry shaders. `PEEL_GL_GENERAL_FS` draws with general shaders only in mode 2.
- **Recovery use:** None recorded
- **Tests:** `test-device/play-card/test-lab.h`
- **Suggested action:** Keep, user setting

### AZAHAR_GL_ASYNC_BUDGET_MS

- **Purpose:** Longest time a frame waits for programs in mode 3
- **Values:** 0 to 1000 ms
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:1166`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Shader compilation
- **Performance:** Not measured on its own
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `AZAHAR_GL_ASYNC_SHADERS=3`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_ASYNC_WORKERS

- **Purpose:** Number of compiler threads in mode 3
- **Values:** 1 to 3 threads
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:1167`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Shader compilation
- **Performance:** Not measured on its own
- **Memory:** Each thread has its own OpenGL context. Cost not measured.
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `AZAHAR_GL_ASYNC_SHADERS=3`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_ASYNC_WORKER3_FLOOR_MB

- **Purpose:** Free memory needed before a third compiler thread starts
- **Values:** 0 to 100000 MiB
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:1169`, `video_core/renderer_opengl/gl_shader_manager.cpp:1181`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Shader compilation
- **Performance:** Not measured
- **Memory:** Protects free memory
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `AZAHAR_GL_ASYNC_SHADERS`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_SHADER_AHEAD

- **Purpose:** Looks ahead in queued command lists and compiles the programs of later draws early
- **Values:** 1 on, anything else off
- **Read in:** `video_core/peel_gles.h:59`
- **First seen in:** `test-device/r24u/core-r22.1-to-r24u.patch`
- **Applies:** Always
- **Affects:** Shader compilation
- **Performance:** Not measured on its own
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** More workers are used only with `AZAHAR_GL_ASYNC_SHADERS=2`
- **Recovery use:** None recorded
- **Tests:** `test-device/play-card/test-launch.sh`, `test-device/smoke-vm.sh`
- **Suggested action:** Keep

### PEEL_GL_SHADER_AHEAD_WORKERS

- **Purpose:** Number of compiler threads when looking ahead
- **Values:** 1 to 4 threads
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:1178`
- **First seen in:** `test-device/r24u/core-r22.1-to-r24u.patch`
- **Applies:** Always
- **Affects:** Shader compilation
- **Performance:** Not measured on its own
- **Memory:** Limited by `AZAHAR_GL_ASYNC_WORKER3_FLOOR_MB`
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_SHADER_AHEAD=1` and `AZAHAR_GL_ASYNC_SHADERS=2`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GENERAL_FS

- **Purpose:** Draws with a general shader while the exact one compiles
- **Values:** 1 on, 2 always, 3 compare with the general shader, 4 compare with a shared shader
- **Read in:** `video_core/peel_gles.h:31`, `video_core/peel_gles.h:38`, `video_core/peel_gles.h:46`, `video_core/peel_gles.h:53`
- **First seen in:** `test-device/r24u/core-r22.1-to-r24u.patch`
- **Applies:** Always
- **Affects:** Fragment shaders of new draws
- **Performance:** Device notes: the general shader is slow. One game ran at 25 to 32 fps for about 80 s after entering a new place.
- **Memory:** Not measured
- **Compatibility:** Selects another shader cache file
- **Depends on:** Drawing with a general shader needs `AZAHAR_GL_ASYNC_SHADERS=2`, `PEEL_GL_DIRECT_FS_UNIFORMS=1`, `PEEL_GL_LIGHT_BOUNDS` on and `AZAHAR_GL_HALF_COMBINERS` off. The switch still selects the shader cache file without them. It also lowers the default of `AZAHAR_GL_ASYNC_WORKER3_FLOOR_MB`.
- **Recovery use:** None recorded
- **Tests:** `test-device/play-card/test-launch.sh`, `test-device/smoke-vm.sh`
- **Suggested action:** Keep

### PEEL_GL_GENERAL_FS_DUMP

- **Purpose:** Writes both shaders when the comparison finds a difference
- **Values:** Folder path
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:3466`
- **First seen in:** `test-device/r24u/core-r22.1-to-r24u.patch`
- **Applies:** Always
- **Affects:** Files only
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `AZAHAR_GL_ASYNC_SHADERS=2` and `PEEL_GL_GENERAL_FS=3` or 4. Mode 3 also needs a general shader for the draw. Mode 4 needs a shared shader instead, which can exist for draws that cannot use a general one.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

### PEEL_GL_GENERAL_SHADOW

- **Purpose:** Also uses the general shader for shadow passes
- **Values:** 1 on
- **Read in:** `video_core/shader/generator/glsl_fs_shader_gen.cpp:2442`
- **First seen in:** [`test-device/r29/core-r29.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r29/core-r29.patch)
- **Applies:** Always
- **Affects:** Shadow map passes
- **Performance:** Device notes, three pairs: no better than the default, and the longest pause grew to 1.03 to 1.05 s
- **Memory:** Not measured
- **Compatibility:** The r29 notes say to keep it off
- **Depends on:** Needs `PEEL_GL_GENERAL_FS` and everything that switch needs, including `AZAHAR_GL_ASYNC_SHADERS=2`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Removal candidate

### PEEL_GL_KEEP_VS

- **Purpose:** Reuses compiled vertex shaders for later programs
- **Values:** 0 off, anything else on
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:1019`
- **First seen in:** [`test-device/r29/core-r29.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r29/core-r29.patch)
- **Applies:** Always
- **Affects:** Shader compilation
- **Performance:** Device notes: total pause time fell from 5.30 to 5.07 s together with the r29 driver changes. Not measured on its own.
- **Memory:** At most four shaders per thread, dropped below 200 MiB of free memory
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** Yes, for comparison
- **Tests:** `test-device/package.py` checks that the name is in both cores
- **Suggested action:** Keep

### PEEL_GL_SHADER_WAIT_LOG_MS

- **Purpose:** Logs a draw that waits this long for its program
- **Values:** 0 to 3600000 ms. 0 means never.
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:599`
- **First seen in:** [`test-device/r35net/core-0210-stability.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch)
- **Applies:** Always
- **Affects:** Log only
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

### AZAHAR_GL_PROGRAM_CAP

- **Purpose:** Number of programs kept before the oldest are deleted
- **Values:** Count. 0 means no limit.
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:1471`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Program cache
- **Performance:** Source comment: making a program again takes about 13 ms
- **Memory:** Source comment: 0.2 to 0.4 MiB per program
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Works with `AZAHAR_GL_PROGRAM_MEM_MB`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_PROGRAM_CAP_MAX

- **Purpose:** Upper limit when memory allows more than `AZAHAR_GL_PROGRAM_CAP`
- **Values:** Count
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:1491`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Program cache
- **Performance:** Not measured
- **Memory:** Bounds the program cache
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `AZAHAR_GL_PROGRAM_MEM_MB`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_PROGRAM_MEM_MB

- **Purpose:** Keeps more programs while free memory stays above this value
- **Values:** MiB. 0 means never above the cap.
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:1487`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Program cache
- **Performance:** Not measured on its own
- **Memory:** Device notes: up to 223 programs were alive in one long run
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Works with `AZAHAR_GL_PROGRAM_CAP`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_PROGRAM_PRELOAD

- **Purpose:** Makes the programs used in earlier runs ahead of their first draw
- **Values:** 0 off, anything else on
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:1550`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Program cache
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Runs in the idle time set by `AZAHAR_GL_IDLE_WORK_MS`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_IDLE_WORK_MS

- **Purpose:** Limits work that can wait, such as preloading, to VBlanks with time to spare
- **Values:** Milliseconds. 0 means never.
- **Read in:** `video_core/gpu.cpp:379`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Program cache
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Serves `AZAHAR_GL_PROGRAM_PRELOAD`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_PROGRAM_KEY_CHECK

- **Purpose:** Logs shader pairs that would have shared a key in the old scheme
- **Values:** 1 on
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:1980`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Log only
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

### AZAHAR_GL_DUMP_SHADERS

- **Purpose:** Writes every shader source sent to the driver
- **Values:** Folder path
- **Read in:** `video_core/renderer_opengl/gl_shader_util.cpp:76`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Files only
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

### PEEL_GL_CACHE_PUSH_WAIT_MS

- **Purpose:** Longest wait for room in the write queue. The entry is written in a later run instead.
- **Values:** Milliseconds. Negative means no limit.
- **Read in:** `video_core/renderer_opengl/gl_shader_disk_cache.cpp:165`
- **First seen in:** [`test-device/r35net/core-0210-stability.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch)
- **Applies:** Always
- **Affects:** Shader cache writes
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** Yes. A negative value restores the unlimited wait.
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_CACHE_EXIT_WAIT_MS

- **Purpose:** Longest wait for queued cache writes on exit
- **Values:** Milliseconds. Negative means no limit.
- **Read in:** `video_core/renderer_opengl/gl_shader_disk_cache.cpp:171`
- **First seen in:** [`test-device/r35net/core-0210-stability.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch)
- **Applies:** Always
- **Affects:** Shader cache writes
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** Yes. A negative value restores the unlimited wait.
- **Tests:** No automated test sets it
- **Suggested action:** Keep

## Shader code generation

| Switch | Class | Core default | Set by the app | In use | Removal risk |
| --- | --- | --- | --- | --- | --- |
| [`PEEL_GL_REACHABLE_VS`](#peel_gl_reachable_vs) | A | on | From `peel-gles.cfg`, on | Yes | High |
| [`PEEL_GL_VERTEX_W`](#peel_gl_vertex_w) | A | on | From `peel-gles.cfg`, on | Yes | High |
| [`AZAHAR_GL_HOST_DEPTH`](#azahar_gl_host_depth) | B | off | 1, caller may override | Yes | Medium |
| [`AZAHAR_GL_HALF_COMBINERS`](#azahar_gl_half_combiners) | E | off | Not set | No | Low |
| [`AZAHAR_GL_INLINE_BRANCHES`](#azahar_gl_inline_branches) | F | off | Not set | No | Low |
| [`PEEL_GL_LIGHT_BOUNDS`](#peel_gl_light_bounds) | B | on | Not set | Yes, at its default | Medium |
| [`PEEL_GL_SPOT_BOUNDS`](#peel_gl_spot_bounds) | B | on | Not set | Yes, at its default | Medium |
| [`PEEL_GL_FOLD_BLACK_TEV`](#peel_gl_fold_black_tev) | B | on | Not set | Yes, at its default | Medium |
| [`PEEL_GL_FS_CONFIG_HOIST`](#peel_gl_fs_config_hoist) | B | off | 1, from `peel_fs_hoist` | Yes | Medium |
| [`PEEL_GL_VS_STRAIGHT_JUMPS`](#peel_gl_vs_straight_jumps) | B | off | 1, from `peel_straight_jumps` | Yes | Medium |
| [`PEEL_GL_DIRECT_FS_UNIFORMS`](#peel_gl_direct_fs_uniforms) | B | off | 1, caller may override | Yes | High |
| [`PEEL_GL_VS_DIRECT_UNIFORMS`](#peel_gl_vs_direct_uniforms) | B | off | 1, from `peel_vs_uniforms` | Yes | High |
| [`PEEL_GL_VS_DIRECT_CHECK_EVERY`](#peel_gl_vs_direct_check_every) | D | 127 | Not set | No | Low |

### PEEL_GL_REACHABLE_VS

- **Purpose:** Builds shader keys only from instructions that can run, so equal shaders are shared
- **Values:** 1 on, anything else off
- **Read in:** `video_core/peel_gles.h:13`
- **First seen in:** `test-device/r22/05-gles-mods.patch`
- **Applies:** Always
- **Affects:** Vertex shader keys
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** Selects another shader cache file
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** `test-device/r22/test.sh`
- **Suggested action:** Keep, user setting

### PEEL_GL_VERTEX_W

- **Purpose:** Works out W-buffer depth in the vertex shader
- **Values:** 1 on, anything else off
- **Read in:** `video_core/peel_gles.h:17`
- **First seen in:** `test-device/r22/05-gles-mods.patch`
- **Applies:** Always
- **Affects:** W-buffer depth
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** The r22 notes suggest turning it off to compare when depth edges look wrong. Selects another shader cache file.
- **Depends on:** None found
- **Recovery use:** Yes, for depth problems
- **Tests:** `test-device/r22/test.sh`
- **Suggested action:** Keep, user setting

### AZAHAR_GL_HOST_DEPTH

- **Purpose:** Uses the GPU's own depth range and scissor so hidden pixels can be rejected early
- **Values:** 1 on
- **Read in:** `video_core/renderer_opengl/gl_rasterizer.cpp:502`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Depth range and scissor
- **Performance:** Device notes: no change at 1x in one scene together with `AZAHAR_GL_HALF_COMBINERS` (12.58 against 12.68 ms)
- **Memory:** Not measured
- **Compatibility:** Selects another shader cache file
- **Depends on:** Needs the render thread, OpenGL ES and GL_EXT_clip_control
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_HALF_COMBINERS

- **Purpose:** Uses 16-bit floats in the colour combiner
- **Values:** 1 on
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:65`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Colour combiner stages
- **Performance:** Device notes: 31.06 to 31.39 % of full speed in one scene and no change in another
- **Memory:** Not measured
- **Compatibility:** Colours differ by up to 4 levels. Selects another shader cache file.
- **Depends on:** Turns off `PEEL_GL_FS_CONFIG_HOIST` on OpenGL ES, and the general shader of `PEEL_GL_GENERAL_FS`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Removal candidate

### AZAHAR_GL_INLINE_BRANCHES

- **Purpose:** Writes some branches and loops directly into the shader
- **Values:** 1 on
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:133`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Vertex shader code
- **Performance:** Device notes: linking four shaders was 4.4 to 9.0 % faster. Game speed not recorded.
- **Memory:** Not measured
- **Compatibility:** Selects another shader cache file
- **Depends on:** Works on the same shader code as `PEEL_GL_VS_STRAIGHT_JUMPS`. Both can be on.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Compare all four on and off combinations with `PEEL_GL_VS_STRAIGHT_JUMPS`, then decide

### PEEL_GL_LIGHT_BOUNDS

- **Purpose:** Skips lights that cannot reach a pixel
- **Values:** 0 off, anything else on
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:141`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** OpenGL ES only
- **Affects:** Fragment lighting
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** Selects another shader cache file
- **Depends on:** Needed by `PEEL_GL_SPOT_BOUNDS` and `PEEL_GL_GENERAL_FS`
- **Recovery use:** Yes, for comparison
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_SPOT_BOUNDS

- **Purpose:** Skips a light outside its spot cone
- **Values:** 0 off, anything else on
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:151`
- **First seen in:** [`test-device/r25.2/peel-core-r25.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r25.2/peel-core-r25.patch)
- **Applies:** Always
- **Affects:** Fragment lighting
- **Performance:** Device notes: GPU drawing time fell from 99 to 78 % in one scene
- **Memory:** Not measured
- **Compatibility:** The source says the picture is the same. Selects another shader cache file.
- **Depends on:** Needs `PEEL_GL_LIGHT_BOUNDS`
- **Recovery use:** Yes, for comparison
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_FOLD_BLACK_TEV

- **Purpose:** Replaces the colour part of a combiner stage that multiplies by black with the constant
- **Values:** 0 off, anything else on
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:159`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** OpenGL ES only
- **Affects:** Colour combiner stages
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** Selects another shader cache file
- **Depends on:** None found
- **Recovery use:** Yes, for comparison
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_FS_CONFIG_HOIST

- **Purpose:** Leaves out a second rounding of colours that are already rounded
- **Values:** 1 on
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:182`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Colour combiner stages
- **Performance:** Device notes describe the gain as almost none
- **Memory:** Not measured
- **Compatibility:** PC notes: every compared frame was identical. Selects another shader cache file.
- **Depends on:** Off with `AZAHAR_GL_HALF_COMBINERS` on OpenGL ES
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_VS_STRAIGHT_JUMPS

- **Purpose:** Writes subroutines with known jumps as straight code
- **Values:** 1 on
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:212`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Vertex shader code
- **Performance:** Device notes, three runs each in four scenes: no change, +3.5, +2.0 and +16.9 points of full speed
- **Memory:** Not measured
- **Compatibility:** Device notes: picture differences stayed within run-to-run noise. Selects another shader cache file.
- **Depends on:** Works on the same shader code as `AZAHAR_GL_INLINE_BRANCHES`. Both can be on.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_DIRECT_FS_UNIFORMS

- **Purpose:** Passes fragment data as ordinary uniforms, which the driver can keep in fast registers
- **Values:** 1 on
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:170`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** OpenGL ES only
- **Affects:** Fragment shader uniforms
- **Performance:** Device notes: fragment work fell by 9 %. On one CPU-bound screen, turning this and `PEEL_GL_VS_DIRECT_UNIFORMS` off was faster (36.2 and 36.8 against 45.0 and 44.6 fps), but another game then dropped to 55 to 57 fps.
- **Memory:** Not measured
- **Compatibility:** Selects another shader cache file
- **Depends on:** Needed by `PEEL_GL_GENERAL_FS`, `PEEL_GL_FS_UBO_SKIP`, `PEEL_GL_FS_UNIFORM_DELTA` and `PEEL_GL_FS_UNIFORM_READ`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep. Measure again per scene.

### PEEL_GL_VS_DIRECT_UNIFORMS

- **Purpose:** Passes vertex constants read at a fixed index as ordinary uniforms
- **Values:** 1 on, 2 on with checks
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:197`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** OpenGL ES only
- **Affects:** Vertex shader uniforms
- **Performance:** Device notes: turning only this off raised one CPU-bound screen from 36.2 and 36.8 to 38.7 and 38.5 fps. See `PEEL_GL_DIRECT_FS_UNIFORMS` for the opposite case.
- **Memory:** Not measured
- **Compatibility:** Selects another shader cache file
- **Depends on:** `run-peel` passes only 1
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep. Measure again per scene.

### PEEL_GL_VS_DIRECT_CHECK_EVERY

- **Purpose:** How often the check mode reads the uniforms back
- **Values:** Count above 0
- **Read in:** `video_core/renderer_opengl/gl_shader_manager.cpp:1144`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Check only
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_VS_DIRECT_UNIFORMS=2`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

## Uniform uploads

| Switch | Class | Core default | Set by the app | In use | Removal risk |
| --- | --- | --- | --- | --- | --- |
| [`PEEL_GL_FS_UBO_SKIP`](#peel_gl_fs_ubo_skip) | E | off | Not set | No | Low |
| [`PEEL_GL_FS_UNIFORM_DELTA`](#peel_gl_fs_uniform_delta) | E | off | Not set | No | Low |
| [`PEEL_GL_FS_UNIFORM_READ`](#peel_gl_fs_uniform_read) | B | 1 | Not set | Yes, at its default | Medium |

### PEEL_GL_FS_UBO_SKIP

- **Purpose:** Leaves out the copy of a uniform block that no shader reads
- **Values:** 1 on, 2 check
- **Read in:** `video_core/renderer_opengl/gl_peel_switches.h:26`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Fragment uniform block
- **Performance:** Device notes: -0.4 points in one scene, within noise
- **Memory:** Not measured
- **Compatibility:** PC notes: check mode found no program that still read the block
- **Depends on:** Needs `PEEL_GL_DIRECT_FS_UNIFORMS=1`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Removal candidate

### PEEL_GL_FS_UNIFORM_DELTA

- **Purpose:** Uploads only the values that changed since the last upload
- **Values:** 1 on, 2 check
- **Read in:** `video_core/renderer_opengl/gl_peel_switches.h:51`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Fragment uniforms
- **Performance:** Device notes, three runs each: 74.5 to 75.0 and 83.2 to 83.8 % of full speed, both within noise. Upload time did not drop on another screen.
- **Memory:** Source comment: 1376 bytes per program
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_DIRECT_FS_UNIFORMS=1` and `PEEL_GL_FS_UNIFORM_READ=0`. With the default settings it has no effect. A removal must keep the element count, the per-program records and the DirtyRun type, which `PEEL_GL_FS_UNIFORM_READ` also uses, and the DirtyRuns() helper, which `PEEL_GL_VS_DIRECT_UNIFORMS` also calls.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Removal candidate, replaced by `PEEL_GL_FS_UNIFORM_READ`

### PEEL_GL_FS_UNIFORM_READ

- **Purpose:** Uploads only changed values that the shader can read
- **Values:** 0 off, 1 on, 2 check
- **Read in:** `video_core/renderer_opengl/gl_peel_switches.h:63`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Fragment uniforms
- **Performance:** Source comment: 2 % less CPU time
- **Memory:** Not measured
- **Compatibility:** Device notes: check mode found no mismatch
- **Depends on:** Needs `PEEL_GL_DIRECT_FS_UNIFORMS=1`. Takes precedence over `PEEL_GL_FS_UNIFORM_DELTA`. Both use the same element count and per-program records, but this switch finds changes in its own way.
- **Recovery use:** Yes, for comparison
- **Tests:** No automated test sets it
- **Suggested action:** Keep

## Vertex, index and draw setup

| Switch | Class | Core default | Set by the app | In use | Removal risk |
| --- | --- | --- | --- | --- | --- |
| [`PEEL_GL_STREAM_RING`](#peel_gl_stream_ring) | B | off | 1, caller may override | Yes | Medium |
| [`PEEL_GL_RING_FENCE_SKIP`](#peel_gl_ring_fence_skip) | B | off | 1, caller may override | Yes | Medium |
| [`PEEL_GL_VERTEX_CACHE`](#peel_gl_vertex_cache) | B | off | 1, from `peel_vertex_cache` | Yes | High |
| [`PEEL_GL_VERTEX_CACHE_MB`](#peel_gl_vertex_cache_mb) | B | 8 | 4 with the cache on | Yes | Medium |
| [`PEEL_GL_VERTEX_CACHE_LOG`](#peel_gl_vertex_cache_log) | D | off | Removed by `run-peel` | No | Low |
| [`PEEL_GL_VERTEX_COPY_FAST`](#peel_gl_vertex_copy_fast) | E | off | Not set | No | Low |
| [`PEEL_GL_VERTEX_STREAM_COPY`](#peel_gl_vertex_stream_copy) | F | off | Not set | No | Low |
| [`PEEL_GL_VERTEX_BINDING`](#peel_gl_vertex_binding) | B | off | 1, caller may override | Yes | Medium |
| [`PEEL_GL_INDEX_SINGLE_READ`](#peel_gl_index_single_read) | C | on | Not set | Yes, at its default | Medium |
| [`PEEL_GL_INDEX_ONE_PASS`](#peel_gl_index_one_pass) | B | off | 1, caller may override | Yes | Medium |
| [`PEEL_GL_CHECK_INDEX`](#peel_gl_check_index) | D | off | Not set | No | Low |
| [`PEEL_GL_SMALL_DRAWS`](#peel_gl_small_draws) | B | 0 | 6, caller may override | Yes | Medium |
| [`PEEL_GL_APPLY_LEAN`](#peel_gl_apply_lean) | B | off | 1, caller may override | Yes | Medium |
| [`PEEL_GL_DRAW_MEMO`](#peel_gl_draw_memo) | F | off | Not set | No | Low |
| [`PEEL_GL_DRAW_MEMO_SURF`](#peel_gl_draw_memo_surf) | F | off | Not set | No | Low |
| [`PEEL_GL_DRAW_MEMO_VTX`](#peel_gl_draw_memo_vtx) | F | off | Not set | No | Low |

### PEEL_GL_STREAM_RING

- **Purpose:** Uses a permanently mapped buffer as a ring instead of mapping it for every upload
- **Values:** Exactly 1 on
- **Read in:** `video_core/renderer_opengl/gl_stream_buffer.cpp:175`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Needs buffer storage and fence support
- **Affects:** Stream buffers
- **Performance:** Not measured on its own
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needed by `PEEL_GL_RING_FENCE_SKIP`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_RING_FENCE_SKIP

- **Purpose:** Does not ask OpenGL again about a fence already known to be done
- **Values:** Exactly 1 on
- **Read in:** `video_core/renderer_opengl/gl_stream_buffer.cpp:84`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Stream buffers
- **Performance:** Device notes, three runs each: one scene went from 70.0 to 72.9 % of full speed and another did not change
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_STREAM_RING=1`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_VERTEX_CACHE

- **Purpose:** Keeps unchanged vertex data in its own GPU buffer between draws
- **Values:** 1 on, 2 check, m measure only
- **Read in:** `core/memory.cpp:1628`, `video_core/renderer_opengl/gl_rasterizer.cpp:150`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Needs buffer storage
- **Affects:** Vertex data uploads
- **Performance:** Device notes: +6.0, +0.7 and +3.0 points of full speed in three scenes and no change in two
- **Memory:** Uses the buffer set by `PEEL_GL_VERTEX_CACHE_MB`. Also adds page tracking in core memory.
- **Compatibility:** Device notes: check mode found no mismatch
- **Depends on:** Reuse is off while `PEEL_GL_VERTEX_COPY_FAST` is 1 or 2. Its page tracking is needed by `PEEL_GL_DRAW_MEMO_VTX`. The measuring mode m turns off `PEEL_GL_INDEX_ONE_PASS`. `run-peel` passes only 1.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_VERTEX_CACHE_MB

- **Purpose:** Size of the vertex cache buffer
- **Values:** 1 to 64 MiB
- **Read in:** `video_core/renderer_opengl/gl_rasterizer.cpp:683`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Vertex data uploads
- **Performance:** Not measured on its own
- **Memory:** A full buffer is kept until the frame ends, so two can exist for a short time
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_VERTEX_CACHE`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_VERTEX_CACHE_LOG

- **Purpose:** Writes vertex cache statistics for every VBlank
- **Values:** File path
- **Read in:** `video_core/renderer_opengl/gl_rasterizer.cpp:270`, `video_core/renderer_opengl/gl_rasterizer.cpp:732`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Files only
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_VERTEX_CACHE`
- **Recovery use:** None recorded
- **Tests:** `test-device/package.py` checks that the name is in both cores
- **Suggested action:** Keep. Decide whether `run-peel` should pass it.

### PEEL_GL_VERTEX_COPY_FAST

- **Purpose:** Points a draw at an earlier copy of the same vertex data
- **Values:** 1 on, 2 on without pausing
- **Read in:** `video_core/renderer_opengl/gl_rasterizer.cpp:122`, `video_core/renderer_opengl/gl_rasterizer.cpp:130`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Vertex data uploads
- **Performance:** Device notes: 75.8 against 75.3 % of full speed, no gain
- **Memory:** Keeps up to 1 MiB of copies
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Values 1 and 2 both turn off the reuse of `PEEL_GL_VERTEX_CACHE=1` or 2. A comparison with the app defaults therefore also measures the loss of that cache.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Removal candidate, similar to `PEEL_GL_VERTEX_CACHE`

### PEEL_GL_VERTEX_STREAM_COPY

- **Purpose:** Uses a special copy routine for uploads
- **Values:** 1 on, 2 compare speeds
- **Read in:** `video_core/renderer_opengl/gl_peel_switches.h:71`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Vertex and index copies
- **Performance:** Device notes: copies of 4 KiB and more were 2.9 and 2.1 % faster in two scenes, timed in mode 2. That is copy speed, not game speed. The separate game-speed comparison was skipped because the gain was below the 10 % target.
- **Memory:** Not measured
- **Compatibility:** Device notes: mode 2 found no copy mismatch
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Measure game speed on its own on the device, then decide

### PEEL_GL_VERTEX_BINDING

- **Purpose:** Sets vertex formats and buffers separately, so formats change only when needed
- **Values:** 1 on, 2 check
- **Read in:** `video_core/renderer_opengl/gl_peel_switches.h:155`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Needs OpenGL ES 3.1 or OpenGL 4.3
- **Affects:** Vertex array setup
- **Performance:** Not measured on its own. Device notes: the per-draw group together with the asynchronous fence of the driver raised one heavy screen from 45.5 and 44.6 to 49.0 and 49.0 fps.
- **Memory:** Not measured
- **Compatibility:** Device notes: with the per-draw group on, 250 to 506 pixels of a frame differed by at most 2 levels
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_INDEX_SINGLE_READ

- **Purpose:** Reads the indices of a draw once, so the checked copy is the one that is drawn
- **Values:** 0 off, anything else on
- **Read in:** `video_core/renderer_opengl/gl_rasterizer.cpp:113`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Index uploads
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needed by `PEEL_GL_INDEX_ONE_PASS` and for a hit in `PEEL_GL_DRAW_MEMO_VTX`
- **Recovery use:** Yes. 0 restores two reads.
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_INDEX_ONE_PASS

- **Purpose:** Copies indices and finds their range in the same loop
- **Values:** 1 on, 2 check
- **Read in:** `video_core/renderer_opengl/gl_peel_switches.h:164`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Index uploads
- **Performance:** Not measured on its own. Device notes: the per-draw group together with the asynchronous fence of the driver raised one heavy screen from 45.5 and 44.6 to 49.0 and 49.0 fps.
- **Memory:** Not measured
- **Compatibility:** Device notes: with the per-draw group on, 250 to 506 pixels of a frame differed by at most 2 levels
- **Depends on:** Needs `PEEL_GL_INDEX_SINGLE_READ`. Off while `PEEL_GL_DRAW_MEMO_VTX`, `PEEL_GL_CHECK_INDEX=1` or `PEEL_GL_VERTEX_CACHE=m` is set.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_CHECK_INDEX

- **Purpose:** Reads the indices of a draw again and compares them
- **Values:** 1 on
- **Read in:** `video_core/renderer_opengl/gl_rasterizer.cpp:333`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Check only
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Turns off `PEEL_GL_INDEX_ONE_PASS`, so it does not check that path
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

### PEEL_GL_SMALL_DRAWS

- **Purpose:** Shades very small draws on the CPU so neighbouring ones become one OpenGL draw
- **Values:** Largest vertex count. 0 off.
- **Read in:** `video_core/pica/pica_core.cpp:54`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Small draws such as text
- **Performance:** Device notes: 51.0 against 49.8 fps on one screen, with GPU load down from 77.4 to 72.8 %. An earlier run on the same screen showed no gain.
- **Memory:** Not measured
- **Compatibility:** Only draws without lighting, depth, fog or geometry shaders
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_APPLY_LEAN

- **Purpose:** Returns early when the OpenGL state has not changed
- **Values:** 1 on, 2 check
- **Read in:** `video_core/renderer_opengl/gl_peel_switches.h:146`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** OpenGL state changes
- **Performance:** Not measured on its own. Device notes: the per-draw group together with the asynchronous fence of the driver raised one heavy screen from 45.5 and 44.6 to 49.0 and 49.0 fps.
- **Memory:** Not measured
- **Compatibility:** Device notes: with the per-draw group on, 250 to 506 pixels of a frame differed by at most 2 levels
- **Depends on:** With 1 it returns first when the state is the same. `PEEL_GL_DRAW_MEMO` then gets no state hits and cannot check them. When the state differs, that switch still compares and counts the call.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_DRAW_MEMO

- **Purpose:** Reuses the shader configuration and program found for an earlier draw with the same inputs. Also skips state changes when nothing differs.
- **Values:** 1 on, 2 check
- **Read in:** `video_core/renderer_opengl/gl_draw_memo.h:45`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Shader selection and OpenGL state per draw
- **Performance:** Device notes for the three memo switches: 37.6 against 36.7 fps on one screen
- **Memory:** Not measured
- **Compatibility:** Device notes: one run with all three memo switches at 2 logged 2197 mismatches in total and none in its last window. The count joins all steps and the state comparison, so it cannot be assigned to one switch. The cause is not recorded.
- **Depends on:** State hits and their check need `PEEL_GL_APPLY_LEAN` at 0 or 2. With 1, the app default, the comparison runs only for states that differ.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Run check mode alone and explain the mismatches, then measure or remove

### PEEL_GL_DRAW_MEMO_SURF

- **Purpose:** Reuses the texture units found for an earlier draw with the same inputs
- **Values:** 1 on, 2 check
- **Read in:** `video_core/renderer_opengl/gl_draw_memo.h:50`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Texture setup per draw
- **Performance:** Device notes for the three memo switches: 37.6 against 36.7 fps on one screen
- **Memory:** Not measured
- **Compatibility:** Device notes: one run with all three memo switches at 2 logged 2197 mismatches in total and none in its last window. The count joins all steps and the state comparison, so it cannot be assigned to one switch. The cause is not recorded.
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Run check mode alone, then measure or remove

### PEEL_GL_DRAW_MEMO_VTX

- **Purpose:** Reuses the index range found for an earlier draw with the same indices
- **Values:** 1 on, 2 check
- **Read in:** `video_core/renderer_opengl/gl_draw_memo.h:55`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Index setup per draw
- **Performance:** Device notes for the three memo switches: 37.6 against 36.7 fps on one screen
- **Memory:** Not measured
- **Compatibility:** Device notes: one run with all three memo switches at 2 logged 2197 mismatches in total and none in its last window. The count joins all steps and the state comparison, so it cannot be assigned to one switch. The cause is not recorded.
- **Depends on:** A hit needs the index copy of `PEEL_GL_INDEX_SINGLE_READ` and valid page stamps from `PEEL_GL_VERTEX_CACHE`. Without either it analyses the indices as usual. Values 1 and 2 both turn off `PEEL_GL_INDEX_ONE_PASS`, even on a miss.
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Run check mode alone with fixed index and page tracking settings, then measure or remove

## Surfaces and render targets

| Switch | Class | Core default | Set by the app | In use | Removal risk |
| --- | --- | --- | --- | --- | --- |
| [`AZAHAR_GL_HALF_SCALE_TARGETS`](#azahar_gl_half_scale_targets) | A | off | From `peel-gles.cfg` or the game setting, off | When the user turns it on | High |
| [`PEEL_GL_BOTTOM_REUSE`](#peel_gl_bottom_reuse) | A | on | From `peel-gles.cfg`, on | Yes | Medium |
| [`PEEL_GL_KEEP_ATTACHMENTS`](#peel_gl_keep_attachments) | B | off | 1, from `peel_keep_attachments` | Yes | Medium |
| [`AZAHAR_GL_COPY_TILES`](#azahar_gl_copy_tiles) | B | off | 1, caller may override | Yes | Medium |
| [`AZAHAR_GL_RELAYOUT`](#azahar_gl_relayout) | C | on | Not set | Yes, at its default | Medium |
| [`AZAHAR_GL_INVALIDATE_MEMO`](#azahar_gl_invalidate_memo) | B | off | 1, caller may override | Yes | Medium |
| [`AZAHAR_GL_INVALIDATE_MEMO_CHECK`](#azahar_gl_invalidate_memo_check) | D | off | Not set | No | Low |
| [`PEEL_GL_FLUSH_FAST_NEG`](#peel_gl_flush_fast_neg) | B | off | 1, caller may override | Yes | Medium |
| [`PEEL_GL_FBH_INVALIDATE_SKIP`](#peel_gl_fbh_invalidate_skip) | B | off | 1, caller may override | Yes | Medium |
| [`AZAHAR_GL_WRITE_WAIT`](#azahar_gl_write_wait) | C | no wait | 1, fixed | Yes | High |

### AZAHAR_GL_HALF_SCALE_TARGETS

- **Purpose:** Draws targets at half size when the game only shows them shrunk
- **Values:** 1 scenes with depth, 2 all such targets
- **Read in:** `video_core/renderer_opengl/gl_texture_runtime.cpp:135`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Render target size
- **Performance:** Device notes: 49.8 fps on and 41.4 fps off on one heavy screen
- **Memory:** Not measured
- **Compatibility:** Can damage the picture in some games, so it is off by default
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** `test-device/play-card/test-pause.c`, `test-device/r22/menu-test.cpp`
- **Suggested action:** Keep, user setting

### PEEL_GL_BOTTOM_REUSE

- **Purpose:** Skips composing the bottom screen when nothing on it changed
- **Values:** 1 on, anything else off
- **Read in:** `video_core/peel_gles.h:21`
- **First seen in:** `test-device/r22/05-gles-mods.patch`
- **Applies:** Always
- **Affects:** Bottom-screen composition
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** Draws again when the screens overlap or use transparency, stereo or screen swap
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep, user setting

### PEEL_GL_KEEP_ATTACHMENTS

- **Purpose:** Keeps colour and depth attached between draws, so the GPU does not end its pass
- **Values:** 1 on, 2 on with checks
- **Read in:** `video_core/renderer_opengl/gl_rasterizer.cpp:348`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Framebuffer setup
- **Performance:** Tested on the device with other changes. No separate result was found.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** `run-peel` passes only 1
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_COPY_TILES

- **Purpose:** Copies changed tiles between surfaces on the GPU
- **Values:** 1 on
- **Read in:** `video_core/rasterizer_cache/rasterizer_cache.h:1924`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Not with custom textures or texture dumps
- **Affects:** Copies between overlapping surfaces
- **Performance:** Device notes: 16.8 to 19.0 fps in one battle scene
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_RELAYOUT

- **Purpose:** Converts texture layouts on the GPU instead of reading them back
- **Values:** 0 off, anything else on
- **Read in:** `video_core/renderer_opengl/gl_texture_runtime.cpp:348`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Needs OpenGL ES 3.1
- **Affects:** Texture layout conversion
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** Yes. 0 restores the read-back.
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_INVALIDATE_MEMO

- **Purpose:** Skips repeated searches when a draw goes to the same target. Also skips unused debug labels.
- **Values:** Exactly 1 on
- **Read in:** `video_core/rasterizer_cache/rasterizer_cache.h:55`, `video_core/renderer_opengl/gl_texture_runtime.cpp:915`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Surface invalidation
- **Performance:** Device notes: decoder thread load fell from 62.0 to 58.9 %. The speed change was within noise.
- **Memory:** Not measured
- **Compatibility:** Device notes: no picture change
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_INVALIDATE_MEMO_CHECK

- **Purpose:** Does the full work as well and logs differences
- **Values:** Exactly 1 on
- **Read in:** `video_core/rasterizer_cache/rasterizer_cache.h:83`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Check only
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `AZAHAR_GL_INVALIDATE_MEMO=1`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

### PEEL_GL_FLUSH_FAST_NEG

- **Purpose:** Answers quickly when no changed surface covers a memory range
- **Values:** 1 on, 2 check
- **Read in:** `video_core/rasterizer_cache/rasterizer_cache.h:69`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Surface write-back
- **Performance:** Not measured on its own. Device notes: the per-draw group together with the asynchronous fence of the driver raised one heavy screen from 45.5 and 44.6 to 49.0 and 49.0 fps.
- **Memory:** Not measured
- **Compatibility:** Device notes: check mode found no wrong answer
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_FBH_INVALIDATE_SKIP

- **Purpose:** Skips invalidating the same surface and area again
- **Values:** 1 on, 2 check
- **Read in:** `video_core/rasterizer_cache/rasterizer_cache.h:75`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Surface invalidation
- **Performance:** Not measured on its own. Device notes: the per-draw group together with the asynchronous fence of the driver raised one heavy screen from 45.5 and 44.6 to 49.0 and 49.0 fps.
- **Memory:** Not measured
- **Compatibility:** Device notes: with the per-draw group on, 250 to 506 pixels of a frame differed by at most 2 levels
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### AZAHAR_GL_WRITE_WAIT

- **Purpose:** Makes a CPU write wait for queued GPU work on the same page, as before the shortcut was added
- **Values:** 1 wait
- **Read in:** `core/memory.cpp:144`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Render thread on
- **Affects:** CPU writes next to GPU output
- **Performance:** Device notes: the shortcut was not faster (12.62 against 12.68 to 12.87 ms)
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** Yes. The app always uses the older, safer behaviour.
- **Tests:** No automated test sets it
- **Suggested action:** Keep. Review before removing the shortcut.

## GPU geometry shaders

| Switch | Class | Core default | Set by the app | In use | Removal risk |
| --- | --- | --- | --- | --- | --- |
| [`PEEL_GL_GPU_GS`](#peel_gl_gpu_gs) | A | on | Unset (on), or 0 from `peel_gpu_gs` | Yes | High |
| [`PEEL_GL_GPU_GS_BACKGROUND`](#peel_gl_gpu_gs_background) | C | 1 | Not set | Yes, at its default | High |
| [`PEEL_GL_GPU_GS_SLOW_S`](#peel_gl_gpu_gs_slow_s) | C | 20 | Not set | Yes, at its default | Medium |
| [`PEEL_GL_GPU_GS_CLEAN_QUIT`](#peel_gl_gpu_gs_clean_quit) | C | 1 | Not set | Yes, at its default | High |
| [`PEEL_GL_GPU_GS_QUIT_MS`](#peel_gl_gpu_gs_quit_ms) | C | 500 | Not set | Yes, at its default | Medium |
| [`PEEL_GL_GPU_GS_MIN_MB`](#peel_gl_gpu_gs_min_mb) | C | 150 | Not set | Yes, at its default | High |
| [`PEEL_GL_GPU_GS_MEM_RESUME_MB`](#peel_gl_gpu_gs_mem_resume_mb) | C | 32 | Not set | Yes, at its default | Medium |
| [`PEEL_GL_GPU_GS_MEM_RESUME_S`](#peel_gl_gpu_gs_mem_resume_s) | C | 10 | Not set | Yes, at its default | Low |
| [`PEEL_GL_GPU_GS_COMPILE_MIN_MB`](#peel_gl_gpu_gs_compile_min_mb) | C | Value of `PEEL_GL_GPU_GS_MIN_MB` | Not set | Yes, at its default | Medium |
| [`PEEL_GL_GPU_GS_GROW_CHECK`](#peel_gl_gpu_gs_grow_check) | C | 1 | Not set | Yes, at its default | Medium |
| [`PEEL_GL_GPU_GS_STORAGE_KB`](#peel_gl_gpu_gs_storage_kb) | C | 4096 | Not set | Yes, at its default | Medium |
| [`PEEL_GL_GPU_GS_MAX_SOURCE_KB`](#peel_gl_gpu_gs_max_source_kb) | C | 96 | Not set | Yes, at its default | Medium |
| [`PEEL_GL_GPU_GS_BOOL_VARIANTS`](#peel_gl_gpu_gs_bool_variants) | B | 8 | Not set | Yes, at its default | Medium |
| [`PEEL_GL_GPU_GS_SLOTS`](#peel_gl_gpu_gs_slots) | F | 1 | Not set | Yes, at its default | Low |
| [`PEEL_GL_GPU_GS_EXACT`](#peel_gl_gpu_gs_exact) | C | 1 | Not set | Yes, at its default | High |
| [`PEEL_GL_GPU_GS_HOIST`](#peel_gl_gpu_gs_hoist) | B | 1 | Not set | Yes, at its default | Medium |
| [`PEEL_GL_GPU_GS_NANMUL`](#peel_gl_gpu_gs_nanmul) | F | 0 | Not set | No | Low |
| [`PEEL_GL_GPU_GS_PARALLEL`](#peel_gl_gpu_gs_parallel) | B | 1 | Not set | Yes, at its default | High |
| [`PEEL_GL_GPU_GS_TAIL`](#peel_gl_gpu_gs_tail) | C | 1 | Not set | Yes, at its default | High |
| [`PEEL_GL_GPU_GS_SERIAL_ON_GPU`](#peel_gl_gpu_gs_serial_on_gpu) | C | 0 | Not set | No | Low |
| [`PEEL_GL_GPU_GS_SERIAL`](#peel_gl_gpu_gs_serial) | D | off | Not set | No | Low |
| [`PEEL_GL_GPU_GS_DUMP`](#peel_gl_gpu_gs_dump) | D | off | Not set | No | Low |

### PEEL_GL_GPU_GS

- **Purpose:** Runs geometry shaders on the GPU
- **Values:** 0 off, 2 compare, anything else on
- **Read in:** `video_core/pica/pica_core.cpp:301`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Needs compute shaders
- **Affects:** Geometry shader draws
- **Performance:** Published in the r31 notes: 51.3 fps off and 59.6 fps on in the reported scene
- **Memory:** Stops when free memory is low. See `PEEL_GL_GPU_GS_MIN_MB`.
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** Yes. The app's compatibility retry sets it to 0.
- **Tests:** `test-device/play-card/test-launch.sh`, `test-device/play-card/test-recovery.sh`, `test-device/package.py`
- **Suggested action:** Keep, user setting

### PEEL_GL_GPU_GS_BACKGROUND

- **Purpose:** Compiles these programs on a low-priority thread while draws use the CPU
- **Values:** 0 off, other numbers on
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:288`
- **First seen in:** [`test-device/r35net/core-49-gpugs-background.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-49-gpugs-background.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** Yes. 0 restores the blocking compile of 0.2.8.
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_SLOW_S

- **Purpose:** Compile time after which a program counts as slow. After three such sessions it stays on the CPU.
- **Values:** 1 to 3600 s
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:698`
- **First seen in:** [`test-device/r35net/core-49-gpugs-background.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-49-gpugs-background.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS_BACKGROUND`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_CLEAN_QUIT

- **Purpose:** Stops the compiler thread cleanly when a session ends
- **Values:** 0 off, other numbers on
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:176`
- **First seen in:** [`test-device/r35net/core-0210-stability.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS_BACKGROUND`
- **Recovery use:** Yes. 0 restores the detached thread.
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_QUIT_MS

- **Purpose:** Longest wait for the compiler thread on exit
- **Values:** 0 to 5000 ms
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:671`
- **First seen in:** [`test-device/r35net/core-0210-stability.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS_CLEAN_QUIT`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_MIN_MB

- **Purpose:** Free memory below which the GPU path stops and frees its buffers
- **Values:** MiB
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:350`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Protects free memory. Added after a device run hit the memory guard.
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_MEM_RESUME_MB

- **Purpose:** Extra free memory needed before the GPU path comes back
- **Values:** MiB above the floor. 0 means off for the session.
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:366`
- **First seen in:** [`test-device/r35net/core-0210-stability.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Avoids switching back and forth
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Works with `PEEL_GL_GPU_GS_MIN_MB`
- **Recovery use:** Yes. 0 restores the old behaviour.
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_MEM_RESUME_S

- **Purpose:** How long memory must stay high before the GPU path comes back
- **Values:** 1 to 3600 s
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:367`
- **First seen in:** [`test-device/r35net/core-0210-stability.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Avoids switching back and forth
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS_MEM_RESUME_MB`
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_COMPILE_MIN_MB

- **Purpose:** Free memory needed before a compile starts
- **Values:** MiB. 0 means no check.
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1271`
- **First seen in:** [`test-device/r35net/core-0210-stability.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Protects free memory
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS_BACKGROUND`
- **Recovery use:** Yes. 0 restores the old behaviour.
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_GROW_CHECK

- **Purpose:** Checks that a storage buffer could really grow
- **Values:** 0 off, other numbers on
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1559`
- **First seen in:** [`test-device/r35net/core-0210-stability.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Handles an out-of-memory error from the driver
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** Yes. 0 restores the unchecked growth.
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_STORAGE_KB

- **Purpose:** Largest storage for one draw. Bigger draws use the CPU.
- **Values:** 64 to 65536 KiB
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:353`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Limits each storage buffer
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_MAX_SOURCE_KB

- **Purpose:** Largest generated program that is compiled
- **Values:** KiB
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:351`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** The source says compile time and memory grow with program size
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_BOOL_VARIANTS

- **Purpose:** Number of specialised versions kept per program
- **Values:** 0 to 64
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:356`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_SLOTS

- **Purpose:** Number of storage buffers, one for each recent render target
- **Values:** 1 to 4 buffers
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1031`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Each buffer can grow to `PEEL_GL_GPU_GS_STORAGE_KB`
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep 1. Compare with 2 in a scene that often changes render targets.

### PEEL_GL_GPU_GS_EXACT

- **Purpose:** Matches the arithmetic of the CPU path
- **Values:** 0 off, other numbers on
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1064`, `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1173`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** Device notes: about 400 million compared values were identical in exact mode
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_HOIST

- **Purpose:** Works out some math on constants once per draw on the CPU
- **Values:** 0 off, other numbers on
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1066`, `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1174`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_NANMUL

- **Purpose:** Turns every NaN product into 0, also when a factor is already NaN
- **Values:** 1 on
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1067`, `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1175`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** ARM64 builds only
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** The default turns only 0 times infinity into 0, as the interpreter and the JIT do. With 1, results differ from the CPU path when a factor is NaN.
- **Depends on:** Needs `PEEL_GL_GPU_GS_EXACT` and the shader JIT setting on
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep until a game shows a need, or remove

### PEEL_GL_GPU_GS_PARALLEL

- **Purpose:** Runs independent invocations in parallel
- **Values:** 0 off, other numbers on
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1170`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Device notes: 46.3 fps in one early test screen, where the CPU path reached 50.5. No separate result for the released version.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_TAIL

- **Purpose:** Runs the last invocation on the CPU so the emulated state stays correct
- **Values:** 0 off, other numbers on
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:329`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Not measured
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Used by parallel programs only
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep

### PEEL_GL_GPU_GS_SERIAL_ON_GPU

- **Purpose:** Runs programs with dependent invocations on the GPU, as before 0.2.10
- **Values:** 0 off, other numbers on
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1251`
- **First seen in:** [`test-device/r35net/core-0210-stability.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r35net/core-0210-stability.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Source comment: 20.8 fps on the GPU and 52.1 fps on the CPU in one game's map
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** Yes. 1 restores the old path.
- **Tests:** No automated test sets it
- **Suggested action:** Keep for recovery, or remove with approval

### PEEL_GL_GPU_GS_SERIAL

- **Purpose:** Forces every program to run its invocations in order
- **Values:** 1 or 2 on
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:1167`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

### PEEL_GL_GPU_GS_DUMP

- **Purpose:** Writes every generated compute shader
- **Values:** Folder path
- **Read in:** `video_core/renderer_opengl/gl_peel_gpu_gs.cpp:531`
- **First seen in:** [`test-device/r31/core-r31.patch`](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch)
- **Applies:** Always
- **Affects:** Geometry shader draws
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** Needs `PEEL_GL_GPU_GS` on
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

## Statistics

| Switch | Class | Core default | Set by the app | In use | Removal risk |
| --- | --- | --- | --- | --- | --- |
| [`PEEL_GL_METRICS`](#peel_gl_metrics) | D | off | From `peel-gles.cfg`, off | When the user turns it on | Medium |
| [`AZAHAR_GL_PASS_STATS`](#azahar_gl_pass_stats) | D | off | Not set | No | Low |
| [`PEEL_GL_STREAM_STATS`](#peel_gl_stream_stats) | D | off | Not set | No | Low |

### PEEL_GL_METRICS

- **Purpose:** Logs shader waits and bottom-screen reuse
- **Values:** 1 on, anything else off
- **Read in:** `video_core/peel_gles.h:63`
- **First seen in:** `test-device/r22/05-gles-mods.patch`
- **Applies:** Always
- **Affects:** Log only
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** Removing it would change the `peel-gles.cfg` layout
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep, user setting

### AZAHAR_GL_PASS_STATS

- **Purpose:** Measures what the GPU does in each VBlank
- **Values:** 1 count, 2 time by kind of work, 3 time by draw
- **Read in:** `video_core/gpu.cpp:1263`, `video_core/renderer_opengl/gl_pass_stats.cpp:56`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Log only
- **Performance:** Modes 2 and 3 slow the game because they wait for the GPU
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

### PEEL_GL_STREAM_STATS

- **Purpose:** Logs stream buffer use every 300 VBlanks
- **Values:** Exactly 1 on
- **Read in:** `video_core/gpu.cpp:1262`, `video_core/renderer_opengl/gl_stream_buffer.cpp:61`
- **First seen in:** Already in the base source, before the public patches
- **Applies:** Always
- **Affects:** Log only
- **Performance:** Diagnosis only. Cost not measured.
- **Memory:** Not measured
- **Compatibility:** None known from the code. Not tested separately.
- **Depends on:** None found
- **Recovery use:** None recorded
- **Tests:** No automated test sets it
- **Suggested action:** Keep for diagnosis

## Keeping this page correct

Update the entry in the same pull request that adds, changes or removes a switch. List all names in a patched core source tree with:

```sh
grep -rhoE '\b(PEEL|AZAHAR)_GL_[A-Z0-9_]+' src | sort -u
```
