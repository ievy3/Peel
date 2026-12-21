# peel_api.h

The public C header of the cores. `peel-cia`, the frontend and the tests include this copy. The core patches create the same file as `src/citra_libretro/peel_api.h`, and `state/build-core.sh` stops when the two differ. It also stops when a second `peel_api.h` appears in `test-device`.

When a core patch changes the header, change this file with it. The functions are described in [r25.2/API.md](../r25.2/API.md).
