# Peel 3DS 0.2.4 development build

The patches named on this page are the separate ones used through v0.2.11. Their code is now in the [core patches sorted by feature](../patches/core/README.md).

The initial r30 handoff used the earlier r29 base, which lacked the 0.2.3 font changes. The two core binaries were linked again after rebuilding the APT font module with the [shared font patch](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r29/shared-font.patch). This gives them new SHA-256 hashes. The packager verifies both the font and 3GX interfaces.

Use both r30 cores and the existing r29 Mesa driver together. The [checksums](SHA256SUMS) cover all three files. Keep the shader cache version pin and the save formats unchanged. The build disables the built-in key blob.

[core-r30.patch](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r30/core-r30.patch) adds per-title 3GX selection, status reporting and load diagnostics. Apply it after the r29 shared font patch, before building either core. The result had this [API header](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r30/peel_api.h). Keep the r25.2 dynamic scaling patch for the dynamic build. The core changes use the core's GPL-2.0-or-later license and retain upstream notices.

Apply [shadow-image.patch](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r30/shadow-image.patch) after the r30 core patch for both builds. When texture unit 0 is disabled, the type register can still hold a 2D or cube shadow mode. Treat that mode as disabled so the fragment shader cannot read an unbound image. Enabled shadows use the original shader path.

The launcher passes a single absolute path in PEEL_3GX only when a plugin has been selected for that title. It reads the status after the first core call and checks for delayed checksum rejection every 15 frames. A saved state may restore a different plugin, so restart the game to use the current selection. No plugins are bundled.

For a pinned build of v0.2.4, use these three runtime files and build-updater.sh from the v0.2.4 checkout. Current packages follow the [r29 packaging layout](../r29/README.md#package-the-pinned-binaries) with the driver from [mesa/build.sh](../mesa/README.md), which has [another build ID](../mesa/README.md#build-id-and-shader-cache). For a source build, follow the [build guide](../README.md#build-from-pinned-inputs). Test the package on a separate save root before switching the installed app.

## Device checks on 2026-12-17

- An RG DS Plus on BananaOS 0.7.0 ran the fixed and dynamic cores with a private save root. Each trial began at or below 50 °C. This threshold controls the test harness only.
- The same file on SD1 and SD2 passed SHA-256 comparison and ran for 780 frames on each card. Both runs cycled through all five top-screen fits. A deliberately invalid header returned the format error.
- Both cores ran a test plugin, continued without an unsupported plugin, returned to the launcher on checksum failure and started again with plugins off. A third-party plugin reported a successful load on both cores for 1,050 frames each. Its in-game behavior remains unverified.
- The installed app was updated from 0.2.0-dev. All 591 checked user files retained their hashes. A separate emulator test upgraded 0.2.3, restored it and upgraded it again.
- The F + L3 notice was checked on the host with simulated button events in all four UI languages. On the RG DS Plus, the same fit-cycle command was sent to the frontend through its test input. Fourteen captures covered all five modes, rapid changes and timeout on both the fixed core (English, FPS off) and the dynamic core (Korean, detailed FPS). Both sessions exited cleanly.
- The notice update replaced the frontend and its checksum manifest in the installed development build. All 51 package files matched, all 595 tracked user files retained their hashes, and the existing rollback version was preserved.
- The original RG DS still needs hardware verification. No third-party game or plugin is included.

## Shadow regression check

From the patched core source root, set `TD` to the absolute standalone directory and `PAIR` to the directory containing both ARM64 cores. The probe calls the texture configuration constructor in each library. It checks 2D and cube shadows, ordinary textures, projection and the disabled type across on/off/on transitions. The original r30 fails on a disabled 2D shadow.

```sh
set -eu
tmp=$(mktemp -d)
aarch64-linux-gnu-g++ -std=c++20 -O2 -Isrc -Iexternals/xxHash -Iexternals/fmt/include \
    -Iexternals/boost -Iexternals/boost/boost -Iexternals/nihstro/include \
    "$TD/r30/test-shadow.cpp" "$PAIR/azahar_libretro.so" -Wl,--allow-shlib-undefined -o "$tmp/test-shadow"
for core in azahar_libretro.so azahar_dynamic_libretro.so; do
    ln -sf "$PAIR/$core" "$tmp/azahar_libretro.so"
    qemu-aarch64 -L /usr/aarch64-linux-gnu -E LD_LIBRARY_PATH="$tmp:/usr/lib/aarch64-linux-gnu" "$tmp/test-shadow"
done
```

On hardware, use a separate save directory and boot from the start without a state. Check the transition into a shadowed interior, then move the character and check that lighting changes with movement. Repeat with dynamic scaling and a warm cache.
