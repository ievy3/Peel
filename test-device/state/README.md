# Peel 3DS v0.2.7 · r34 save states

## On the handheld

1. Back up regular saves before testing. Install the frontend and both matching cores together. Start the game and wait until any game save has finished.
2. Press **F**, highlight **Save state**, choose slot 1–5 with **Left/Right** and press **A** twice. The second press replaces the existing slot. Wait for the result, then press B to resume. On the touchscreen, tap the row twice.
3. On **Load state**, select the slot and press **A** twice to restore. Peel backs up the current state first. Press B at the confirmation prompt to cancel. Changing rows or tabs also cancels it.
4. A successful load resumes the game and excludes that session from settings comparisons. Pinning a picture with Y remains independent of states.

### In-game shortcuts

Hold **F** first, then tap **R1** to save or **L1** to load. The active slot is 1 after a normal launch or the selected slot after Continue. To switch slots without saving, press F, choose Save state, change the slot with Left/Right and resume with B. The shortcuts always target a manual slot, even if you highlighted Undo.

**Quick save overwrites the active slot without a second prompt.** Quick load creates the same recovery point as a manual load. The upper screen shows the slot and the current action. A successful shortcut shows a completion message for about 1.6 seconds. An empty slot or a failed backup leaves you in the current game.

Both renderer cores support the new format in fixed and automatic scale modes. Keep game versions and other game settings consistent when loading. The r20 test directory and header are separate. There is no automatic conversion or deletion of r20 slots.

In the library, **A** launches normally. **Start** opens Continue when states exist. It selects the most recently written slot and shows its date and preview. Use Left/Right to choose a slot, A to load it or B to cancel. The picker applies the saved Auto scale mode before the core starts. Manual slots without a valid preview use the current mode. Use Start in the library to switch modes when a running game cannot load a manual slot.

The picker separately finds the newest emergency and Quick Resume file for the ROM across all three modes. Each directory identifies its own mode. With equal timestamps it prefers the current mode. The selected mode applies to this session only. Automatic modes need a ceiling of at least 1×, so a 0.75× internal resolution is temporarily raised to 1×. The game profile and the per-screen minimum preferences stay intact.

The per-game `peel_quick_resume` setting accepts `off` (default), `on` (ask first) and `auto`. Automatic restore uses the normal format, title and integrity checks. Only a rejected automatic restore requests a one-time normal boot (exit 88). Quick saving is suspended for that fallback session. An explicit restart (exit 87) closes the core, skips the exit save and starts the same title without a state. Neither action removes emergency files.

There are five manual slots per ROM. Slot 1 keeps the original path `/data/peel/states/r24u/<key>.ps1`. Slots 2–5 use the subdirectories `slot2/` through `slot5/`. An optional `.ps1.thumb` file stores the preview and scale mode. The key uses the path, length and three 16 KiB samples. Moving or renaming the ROM changes the key. Keep game updates, settings and build identical. Use only states created locally by this build. The checksums detect accidental corruption and do not authenticate files.

A state restores emulator memory. It does not roll back files on the emulated SD or NAND. Keep using in-game saves and avoid state operations while a game is writing. During I/O the display may pause. Keep enough free storage for both the old slot and the temporary file. Peel does not change OS swap or keep a rewind buffer.

## Undo a manual load

Before loading an occupied manual slot from the pause menu or with F + L1, Peel writes the current emulator state to a separate recovery file. If it cannot create that backup, it cancels the load. Allow extra time and disk space for one state write. Loading a corrupt slot may also replace the recovery point before the core rejects the file.

To restore it, choose **F → Load state → slot 1 → Left → Undo**, then press **A** twice. Current unsaved progress will be lost. The recovery point survives restarts and is replaced by the next manual load attempt for that ROM and scale mode. It lives in `/data/peel/states/r24u/undo-<mode>/<key>.ps1`. The library's Continue action and Undo itself skip the backup. The five manual slots, their thumbnails and the Continue selection stay separate. This does not restore in-game save files or undo writes to SD or NAND.

On sleep shutdown, Quick Resume waits for presentation to stop and checks available memory again after trimming unused allocations under pressure. It needs at least 70 MiB to start saving. The eight-second watchdog still covers the save and core shutdown. Check the local log for skips, errors and interrupted writes. An ordinary wake leaves the game running.

## Emergency recovery

Peel keeps one emergency state per game and scale mode in `/data/peel/states/r24u/rescue-<mode>/<key>.ps1`. Choose **Restore checkpoint** on the next launch. Starting normally leaves it available. A deliberate quit after creating or restoring the checkpoint retires it unless a Quick Resume write failed. A signal or crash leaves the last completed state in place.

Peel skips the first minute of play. It checks memory about every half second between frames. A checkpoint requires three seconds of consecutive readings with MemAvailable at 88 MiB or more and MemAvailable minus CmaFree at 112 MiB or less. Free pages of the contiguous graphics reserve are left out because kernel allocations cannot use them. The system can stall while MemAvailable alone still looks sufficient. A missing reading or a long gap resets that wait. Pending restores, keyboard input and multiplayer can prevent a save. The launcher's independent shutdown rules still apply.

Within a session, Peel waits at least 15 minutes between checkpoints and allows up to three in any rolling hour. Sustained pressure can trigger another checkpoint without a high-memory recovery period. A busy core gets up to two retries, each requiring another three seconds of pressure. Failed writes and exhausted retries count toward both limits.

The checkpoint uses the existing temporary file and atomic replacement path without a thumbnail. The game resumes once the whole state is in the temporary file. Flushing it to storage and replacing the previous checkpoint continue on another thread. If that step fails or is cut off, the previous checkpoint stays in place. Quitting waits for it to finish. Any other save or load also waits. It requires free storage of at least the larger of 64 MiB and the previous checkpoint size, plus 16 MiB. Neither memory nor storage checks guarantee completion.

The Android app writes the same file when the player leaves the game, since the system can end a hidden app at any time. It does not count toward the limits above, is not offered once the game itself has saved later, and uses neutral wording. See [the Android guide](../../docs/android.ko.md).

## Implementation and limitations

- The pause menu releases its buffers before calling `peel_state_v1` between frames. The core checks loader support and waits for outstanding asynchronous operations using r24u's existing helper. The supported audio path is the packaged HLE default.
- Boost archive bytes flow through independent 128 KiB Zstandard frames. An unfinished write never replaces the prior slot. A load checks format, game key, length, block sizes, decompression, digest and EOF before rebuilding the emulated machine. A failure during that rebuild terminates the game process. The size limit is 512 MiB uncompressed.
- Two threads compress the blocks while the emulation thread serializes. Their buffers take about 2 MiB during a save. Earlier releases can read the result and the format is unchanged.
- `peel_state_begin_v1` and `peel_state_finish_v1` are the optional pair for emergency checkpoints. A frontend without them, or a core without them, uses `peel_state_v1`.
- `<state root>/status/<key>.ps1.txt` records an automatic save that began, failed or was skipped. A successful save removes it. The next launch shows the reason and the time of the newest automatic state.
- Linux shared RAM uses a sparse memfd. Reads of empty FCRAM regions use pread. Restoring a zeroed 64 KiB region uses the core's page release helper. If sparse backing or the page release call is unavailable, memory use can increase. Archive restoration reuses the serialized process page tables.

## v0.1.3 verification

On an RG DS Plus with the packaged Mesa 26.3.1 driver and OpenGL ES 3.1, the bundled input probe passed three consecutive restores and one new-process restore with each core. The A-button press changed the frame hash from `70a819910e42c278` to `376930847a20ad7`. Each restore returned the original hash. This exercise used a render node and a disposable profile. It did not exercise a commercial game or the physical controls. Separate simulated menu tests cover the D-pad, confirmation, touch and cancellation.

## Rebuild and test

The [full build](../README.md#build-from-pinned-inputs) applies the [core patch series](../../patches/core/README.md) to a copy of the verified r24u sources. OpenGL ES and Vulkan each get the automatic scale controller before compilation. Set SRC to the extracted source directory, CORE to its core directory and WORK to a scratch directory. Run the following from this directory. Set PROBE to the absolute path of the bundled probe.3dsx. Use only a disposable profile. The probe checks for a changed frame after an A press and the original pixels after each load.

```bash
bash build-core.sh "$SRC" "$WORK/cores"
g++ -O2 -std=c++20 -I"$CORE/externals/xxHash" test-stream.cpp -lzstd -o "$WORK/test-stream"
"$WORK/test-stream"
aarch64-linux-gnu-gcc -O2 -I"$CORE/externals/libretro-common/libretro-common/include" test-core.c -ldl -o "$WORK/test-core"
mkdir "$WORK/probe-home"
cd "$WORK/probe-home"
HOME="$PWD" REPEAT=1 qemu-aarch64-static -L /usr/aarch64-linux-gnu "$WORK/test-core" "$WORK/cores/azahar_libretro.so" "$PROBE"
```

For a hardware test, compile test-core.c with the same include path and add `-DPROBE_GLES -lgbm -lEGL -lGLESv2`. Run it natively with the packaged Mesa libraries on LD_LIBRARY_PATH, their gbm directory on GBM_BACKENDS_PATH, and HOME, XDG_CONFIG_HOME and MESA_SHADER_CACHE_DIR under a private scratch directory. It opens the render node only and does not take over either LCD. Use REPEAT=1 for three restores and LOAD_ONLY=1 in a second process to check persistence. For dual auto scale set `PEEL_DYNAMIC_SCALE=2`. A probe cannot establish compatibility with every game.
