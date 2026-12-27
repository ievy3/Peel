# r27 cores for Peel 3DS v0.1.8

The patches named on this page are the separate ones used through v0.2.11. Their code is now in the [core patches sorted by feature](../../../test-device/patches/core/README.md).

Both cores apply `mods-language-r27.patch` after the [r26 changes](../../../test-device/r26/README.md). The dynamic build then applies the scaling patch. The driver remains the r26 Mesa build. Keep the original driver and both r27 libraries together as listed in [SHA256SUMS](SHA256SUMS).

The core sets the 3DS language before the first system language query. A game can still use its own preference. A named profile reads its own `exheader.bin` and checks it at launch. A rejected header prevents startup. Disable the profile to start without it. Legacy reads files from the title folder as before.

The optional `peel_mod_status_v1` API reports the last header and code patch results. File indicators in the library show which files are present. Validation happens when the game starts.
