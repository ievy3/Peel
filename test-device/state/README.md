# Peel 3DS v0.1.3 · r24u save states

## On the handheld

1. Back up regular saves before testing. Install the frontend and both matching cores together. Start the game and wait until any game save has finished.
2. Press **F → Save state → A → A**. The second press replaces the existing slot. Wait for the result, then press B to resume. On the touchscreen, tap the row twice.
3. Use **F → Load state → A → A** to restore. Current unsaved progress will be lost. Press B at the confirmation prompt to cancel. Changing rows or tabs also cancels it.
4. A successful load resumes the game and excludes that session from settings comparisons. Pinning a picture with Y remains independent of states.

The fixed and automatic scale cores both support the new format. Keep the same scale mode and game settings when loading. The r20 test directory and header are separate. There is no automatic conversion or deletion of r20 slots.

One manual slot per ROM under `/data/peel/states/r24u/<key>.ps1`. The key uses the path, length and three 16 KiB samples. Moving or renaming the ROM changes the key. Keep game updates, settings and build identical. Use only states created locally by this build. The checksums detect accidental corruption and do not authenticate files.

A state restores emulator memory. It does not roll back files on the emulated SD or NAND. Keep using in-game saves and avoid state operations while a game is writing. During I/O the display may pause. Keep enough free storage for both the old slot and the temporary file. No automatic saves, rewind buffer or OS swap changes.

## Implementation and limitations

- The pause menu releases its buffers before calling `peel_state_v1` between frames. The core checks loader support and waits for outstanding asynchronous operations using r24u's existing helper. The supported audio path is the packaged HLE default.
- Boost archive bytes flow through independent 128 KiB Zstandard frames. An unfinished write never replaces the prior slot. A load checks format, game key, length, block sizes, decompression, digest and EOF before rebuilding the emulated machine. A failure during that rebuild terminates the game process. The size limit is 512 MiB uncompressed.
- Linux shared RAM uses a sparse memfd. Reads of empty FCRAM regions use pread. Restoring a zeroed 64 KiB region uses the core's page release helper. If sparse backing or the page release call is unavailable, memory use can increase. Archive restoration reuses the serialized process page tables.

## v0.1.3 verification

On an RG DS Plus with the packaged Mesa 26.3.1 driver and OpenGL ES 3.1, the bundled input probe passed three consecutive restores and one new-process restore with each core. The A-button press changed the frame hash from `70a819910e42c278` to `376930847a20ad7`. Each restore returned the original hash. This exercise used a render node and a disposable profile. It did not exercise a commercial game or the physical controls. Separate simulated menu tests cover the D-pad, confirmation, touch and cancellation.

## Rebuild and test

The [full build](../README.md#build-from-pinned-inputs) applies the state changes to a copy of the verified r24u sources, builds the fixed core, then applies Auto scale and relinks the second core. Set SRC to the extracted source directory, CORE to its core directory and WORK to a scratch directory. Run the following from this directory. Set PROBE to the absolute path of the bundled probe.3dsx. Use only a disposable profile. The probe checks for a changed frame after an A press and the original pixels after each load.

```bash
bash build-core.sh "$SRC" "$WORK/cores"
g++ -O2 -std=c++20 -I"$CORE/externals/xxHash" test-stream.cpp -lzstd -o "$WORK/test-stream"
"$WORK/test-stream"
aarch64-linux-gnu-gcc -O2 -I"$CORE/externals/libretro-common/libretro-common/include" test-core.c -ldl -o "$WORK/test-core"
mkdir "$WORK/probe-home"
cd "$WORK/probe-home"
HOME="$PWD" REPEAT=1 qemu-aarch64-static -L /usr/aarch64-linux-gnu "$WORK/test-core" "$WORK/cores/azahar_libretro.so" "$PROBE"
```

For a hardware test, compile test-core.c with the same include path and add `-DPROBE_GLES -lgbm -lEGL -lGLESv2`. Run it natively with the packaged Mesa libraries on LD_LIBRARY_PATH, their gbm directory on GBM_BACKENDS_PATH, and HOME, XDG_CONFIG_HOME and MESA_SHADER_CACHE_DIR under a private scratch directory. It opens the render node only and does not take over either LCD. Use REPEAT=1 for three restores and LOAD_ONLY=1 in a second process to check persistence. For the dynamic core set PEEL_DYNAMIC_SCALE=2. A probe cannot establish compatibility with every game.
