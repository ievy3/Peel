# Peel 3DS 0.2.4 pre-release · r31

The patches named on this page are the separate ones used through v0.2.11. Their code is now in the [core patches sorted by feature](../patches/core/README.md).

Both [pinned cores](SHA256SUMS) include per-game shared fonts, 3GX support, the disabled shadow texture fix and GPU geometry shaders. v0.2.4 used them with the r29 Mesa driver listed in the same file. Current packages use the [source-built driver](../mesa/README.md). The r30 API, shader cache pin, save data and save state formats are unchanged. The built-in key blob remains disabled.

## Geometry shaders

Peel runs supported geometry shader draws on the GPU by default. Some scenes with many sprites or particles benefit most. Unsupported draws fall back to the CPU. If available memory drops below 150 MiB during a check, the core releases the GPU buffers and uses the CPU for the rest of the session.

In Graphics & Mods, set **GPU geometry shaders** globally or for one game. To try the CPU path, switch the setting off and restart the game. Reset the game setting to inherit the global choice. The in-game graphics menu saves changes for the next launch. A one-time compatibility retry disables GPU geometry shaders for that launch only.

The launcher resolves `peel_gpu_gs` in system, global and game order. An explicit `off` exports `PEEL_GL_GPU_GS=0`. An explicit `on` clears the variable. With no preference, developers can set it to 2 to compare the GPU and CPU paths. This mode is slow.

## Build and verification

Use the [build instructions](../README.md#build-from-pinned-inputs). The [core script](../state/build-core.sh) applies [core-r31.patch](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch) after the [r30 shadow fix](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r30/shadow-image.patch). Only the dynamic build also takes the r25.2 dynamic patch. The r31 patch uses the same generic comment wording as the public source. Both variants retain the core's GPL-2.0-or-later license and upstream notices.

The final core handoff measured 51.3 FPS with GPU geometry shaders off and 59.6 FPS with them on in the reported slowdown scene. The dynamic build also reached 59.6 FPS with the option on. These measurements used the 0.2.3 frontend on RG DS Plus. Other scenes may see little change.

Host verification covered the 0.2.4 menus, settings inheritance, launcher and one-time retry. Both ARM64 cores passed the [shadow regression probe](../r30/README.md#shadow-regression-check) in QEMU. The updater test upgraded from 0.2.3, rolled back and upgraded again with the test saves and preferences intact. The bundled input demo ran for 480 frames in each of two sessions on an RG DS Plus running BananaOS 0.7.0. Both used the 16:10 top-screen mode and exited cleanly.
