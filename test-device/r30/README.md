# Peel 3DS 0.2.4 development build

The initial r30 handoff used the earlier r29 base, which lacked the 0.2.3 font changes. The two core binaries were linked again after rebuilding the APT font module with the [shared font patch](../r29/shared-font.patch). This gives them new SHA-256 hashes. The packager verifies both the font and 3GX interfaces.

Use both r30 cores and the existing r29 Mesa driver together. The [checksums](SHA256SUMS) cover all three files. Keep the shader cache version pin and the save formats unchanged. The build disables the built-in key blob.

[core-r30.patch](core-r30.patch) adds per-title 3GX selection, status reporting and load diagnostics. Apply it after the r29 shared font patch, before building either core. [build-core.sh](../state/build-core.sh) verifies the resulting [API header](peel_api.h). Keep the r25.2 dynamic scaling patch for the dynamic build. The core changes use the core's GPL-2.0-or-later license and retain upstream notices.

The launcher passes a single absolute path in PEEL_3GX only when a plugin has been selected for that title. It reads the status after the first core call and checks for delayed checksum rejection every 15 frames. A saved state may restore a different plugin, so restart the game to use the current selection. No plugins are bundled.

For a pinned build, use the [r29 packaging layout](../r29/README.md#package-the-pinned-binaries) with these three runtime files and the current build-updater.sh. For a source build, use the existing base source with standalone replaced by this revision and the v0.2.3 driver. Test the package on a separate save root before switching the installed app.

## Device checks on 2026-12-17

- An RG DS Plus on BananaOS 0.7.0 ran the fixed and dynamic cores with a private save root. Each trial began at or below 50 °C. This threshold controls the test harness only.
- The same file on SD1 and SD2 passed SHA-256 comparison and ran for 780 frames on each card. Both runs cycled through all five top-screen fits. A deliberately invalid header returned the format error.
- Both cores ran a test plugin, continued without an unsupported plugin, returned to the launcher on checksum failure and started again with plugins off. A third-party plugin reported a successful load on both cores for 1,050 frames each. Its in-game behavior remains unverified.
- The installed app was updated from 0.2.0-dev. All 591 checked user files retained their hashes. A separate emulator test upgraded 0.2.3, restored it and upgraded it again.
- The F + L3 notice was checked on the host with simulated button events in all four UI languages. On the RG DS Plus, the same fit-cycle command was sent to the frontend through its test input. Fourteen captures covered all five modes, rapid changes and timeout on both the fixed core (English, FPS off) and the dynamic core (Korean, detailed FPS). Both sessions exited cleanly.
- The notice update replaced the frontend and its checksum manifest in the installed development build. All 51 package files matched, all 595 tracked user files retained their hashes, and the existing rollback version was preserved.
- The original RG DS still needs hardware verification. No third-party game or plugin is included.
