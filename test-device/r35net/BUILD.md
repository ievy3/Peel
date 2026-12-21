# Peel 0.2.11 cores (r35net.1)

Run [build.sh](../../build.sh) from the repository root to build the fixed
and dynamic cores together. The [build guide](../../docs/build.md) describes
the toolchain and inputs. Use the default PGO and LTO mode for the pair in
[SHA256SUMS](SHA256SUMS). [mesa/SHA256SUMS](../mesa/SHA256SUMS) covers the
complete driver. Its build ID differs from the driver shipped through
v0.2.10, so shader caches are filled again once.
The Vulkan core in SHA256SUMS has its own notes in
[vulkan/BUILD.md](../vulkan/BUILD.md).

Through v0.2.11 these changes were eight patches in this folder. The same
code is now in the [core patches sorted by feature](../patches/core/README.md),
which also lists where each old patch went. The list below keeps the old
names and describes what each one changed. All cores share these
changes. Only the dynamic core applies the dynamic scaling patch.

1. core-r35net.patch adds local wireless rooms, image camera and amiibo APIs.
2. core-r35net.1-state-guard.patch rejects state loads while joining or in a
   room. It also disables discovery when networking is off. The app checks
   the room before preparing a restore or its backup.
3. core-43-texture-narrow.patch limits copies of frequently written textures
   to pages read by draws in the submitted list. Both cores enable it by
   default. Set PEEL_TEXTURE_COPY_NARROW=0 before launch for comparison.
4. core-43-format-guard.patch keeps the original 32-bit size estimate for
   compressed and unknown texture formats without calling the uncompressed
   size helper. This avoids repeated log writes during gameplay.
5. core-49-gpugs-background.patch compiles GPU geometry shader compute
   programs on a low priority thread with its own OpenGL context. Draws
   that need a program use the CPU path until it is ready, as with
   PEEL_GL_GPU_GS=0. A program still compiling after 20 seconds is counted
   in peel-gpugs-slow.txt in the shader folder. After three sessions without
   finishing it stays on the CPU path. Set PEEL_GL_GPU_GS_BACKGROUND=0
   before launch to compile where the core draws, as before 0.2.9.

6. core-0210-stability.patch collects the 0.2.10 core fixes. Each has an
   environment switch that restores the old behaviour.
   - Waits that could hang are bounded and logged: OpenGL fences
     (PEEL_GL_FENCE_WAIT_LIMIT), shader cache writes on exit
     (PEEL_GL_CACHE_EXIT_WAIT_MS) and slow shader links
     (PEEL_GL_SHADER_WAIT_LOG_MS). A watchdog writes a log line when no
     frame arrives for 5 seconds (PEEL_STALL_LOG_S).
   - Serial GPU geometry shader programs, whose invocations depend on each
     other, stay on the CPU path. Set PEEL_GL_GPU_GS_SERIAL_ON_GPU=1 to run
     them on the GPU as before (#45).
   - GPU geometry shader compilation stops cleanly on exit and pauses when
     free memory is low.
   - Save data is synced in the background and once more on exit
     (PEEL_SAVE_SYNC).
   - Room, local wireless, 3GX, patch, cheat, amiibo, camera and loader
     inputs are checked before use.
   - Rooms use the console MAC like desktop Azahar, and fall back to a room
     assigned MAC on a collision (#53). PEEL_NET_ROOM_MAC=1 restores the old
     random MAC. PEEL_NET_DIAG=1 adds short local wireless lines to the log.

   test-device/include/peel_api.h is the public API header of both cores.
   It adds peel_stall_report_v1.

7. core-0211-memgrowth.patch reclaims memory after modules are unloaded.
   - When at most half the compiled code is live, the JIT can clear its
     cache and return unused pages. `PEEL_JIT_RECLAIM_MB` sets the minimum
     size in MiB. The default is 12 and 0 disables this reclamation.
   - OpenGL ES skips stale bindings for deleted textures.
   - The Dynarmic changes cause the CPU code cache to rebuild once.
8. core-0211-dlp.patch improves Download Play group discovery (#53).
   - If no virtual cartridge is inserted, the host looks for the child
     program in the registered game card file.
   - The service reuses the read buffer for distribution and releases it
     on shutdown.

The save state format, shader cache pin and public API are unchanged
from 0.2.10. The experimental extra input poll is excluded.
