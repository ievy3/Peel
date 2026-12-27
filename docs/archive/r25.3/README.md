# Peel 3DS v0.1.7 · r25.3

The patches named on this page are the separate ones used through v0.2.11. Their code is now in the [core patches sorted by feature](../../../test-device/patches/core/README.md).

The fixed and dynamic builds share the same fast-forward changes. The core keeps emulated audio time in sync with the game during fast-forward. It also bounds repeated memory error reports and fixes a leak in the logging queue. An unhandled CPU exception can stop a game thread. Peel can still respond to the pause button in the tested case.

Run the [build script](../../../test-device/README.md#build-from-pinned-inputs) from the release source archive. It applies the r24u state changes and the two r25.2 patches, then fastforward-r25.3.patch before compiling the fixed core. The dynamic variant adds the r25.2 dynamic scale patch and header to the same tree. The driver, save path, shader cache version and installer API are unchanged.

SHA256SUMS covers both packaged cores and the shared Mesa library. The checksums under r25.2 refer to the earlier input binaries. The supplied profile and CIA test tools remain in r25.2.
