# Peel 0.2.10 cores (r35net.1 with #43, #49 and the 0.2.10 fixes)

Use the fixed and dynamic cores from the same build (c0210e) with the r29
Mesa driver. SHA256SUMS pins all three runtime files of v0.2.10. Packages now
take the driver from mesa/build.sh, pinned in mesa/SHA256SUMS. It is the same
code with another build ID, so shader caches are filled again once.

Run state/build-core.sh against the verified base. After the r34 patches,
it applies the following patches in core/src with -p1 before the dynamic
build diverges.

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

   peel_api.h in this folder is the public API header after this patch. It
   adds peel_stall_report_v1.

The state format, shader cache pin and public API remain unchanged from
r35net. The experimental extra input poll is excluded.
