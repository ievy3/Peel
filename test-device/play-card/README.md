# Peel 3DS v0.2.7 · Play Card

OpenGL ES and Vulkan each use one core for fixed scale, bottom-only auto scale and dual auto scale. The frontend sets `PEEL_DYNAMIC_SCALE` before loading the selected renderer. OpenGL ES uses the [r29 Mesa driver](../r29/README.md).

Both variants support [manual save states](../state/README.md) from the Pause tab. Pinning a scene with Y saves a picture only.

## On the handheld

The first launch opens a three-page guide to the library, controls and save states. Use L/R, Left/Right or tap a tab. A or B closes it. To replay it, press X in the library, open System, press SELECT for Credits, then X for Quick guide. Existing installations keep their welcome flag.

Press F on a game, then Down for Game tools and choose Rename game. The library uses your display name in the Play Card, save previews and in-game Info. Long titles can wrap across two lines. Use X → Controls → Button mapping to edit the controls. Press Y before entering the editor to choose the scope. START applies the layout and B cancels.

- In the library select a title and press **F**, or tap its title or the **Play card** button on the lower panel. Switch cards with L/R or Left/Right. B or F returns to the grid. Press F then Down to open Game tools. Quick resume defaults to Off. Ask first keeps the preview on launch, and Automatic resumes immediately unless an emergency checkpoint needs attention. During play, choose Restart game in the pause menu and confirm to boot again without loading a state.
- The card has three shortcuts. **X** opens History and comparison, **Y** goes straight to Advice, and **Select** opens Auto scale. Tap the matching keycap or label to perform the same action. Orange shows focus. A green Saved badge marks the selected mode for the next launch.
- In a running game, tap **F** and release it. The upper panel keeps the paused scene. Press **Y** on the Pause tab to pin a picture of both displays. A new picture replaces the previous one for that title. Save progress inside the game before quitting.
- Use **L/R** or tap the tabs. **F → R** opens this game's quick settings. A or Left/Right changes the value. **X** on this tab removes the selected game override, as in the library. Fit and FPS apply immediately. Resolution, upscaling, automatic frame skip and auto scale take effect at launch. The sixth row uses the same per-game auto scale preference as the library. X on that row returns to Fixed. Fit and FPS changes made from the Pause tab are saved to this game's profile too. F + Y and F + L3 during gameplay are temporary overrides.
- Continue with **R** for Graphics, Controls and System. These settings use the same per-game values as the library. The tilt button and the fast-forward limit apply on resume. Other settings apply at the next launch. Press **X** to restore a row to its inherited value. A round arrow marks rows that wait for a launch and turns orange after a change. **Y** then opens the restart question on the Pause tab. The interface language stays in library settings.
- **F → X** opens Graphics & mods. The first five settings are global. Half-size 3D scenes follow the global default until a game override is saved. Press X on this row to inherit again, then relaunch. Mod selection uses the title ID. **Select** switches the upper panel between the scene, the selected item's help and the shortcut list. All seven settings use the same descriptions as the library. B returns to Pause, then resumes the game. Start resumes directly.
- The normal panel-resolution menu uses the app's Korean font when available. The classic fallback retains the older menu if the device cannot prepare the full-size display.

## Renderer menus in 0.2.8

The library and pause menu both read `display_renderer()` in `renderer-ui.h`. Only OpenGL ES is available. Keep shared rows and actions in `display-pages.h`. The Graphics tab has a shared localized label. Each renderer supplies its backend name, a main page, optional advanced pages and localized help. Use each setting ID once. Leave space for the Advanced action on the main page. The original graphics menu for launches without a profile reads GLES settings, so enable it only for compatible backends.

When adding a renderer, resolve the same supported backend at launch and in the library. Give backend-specific settings distinct storage and separate performance samples before enabling recommendations. Preserve existing profile IDs and the GLES v1 file. The layout fixture in `test-renderer.c` checks navigation independently of the graphics driver.

## Visual and audio feedback

In 0.1.9 the library assigns a distinct icon to each of its 30 settings. The full-size pause menu uses the same symbols for matching settings across all six tabs. For example, a microphone marks microphone input, two arrows mark fast-forward, and a tilted rectangle with arrows marks the tilt button. The renderer draws the outlines at panel resolution from 24-unit paths in `marks.h`. Tab indicators slide for 140 ms. Row markers follow the selection immediately. Only narrow strips update while the indicators move. No animation timer runs during play. The original movement, selection and back tones are joined by two distinct short tones for successful saves and unavailable actions. Both menus follow the system sounds preference. The pause menu borrows the game audio device until you resume. It sends short blocks, retries unwritten samples and blends adjacent tones for 3 ms. Returning to the game stops the menu worker before game audio restarts.

After F + R1 (save) or F + L1 (load), Peel discards queued pad events and reads the current button and stick positions. This also recovers from a dropped input packet. Releasing F after a shortcut should leave the menu closed. A fresh tap opens it as usual.

**Y** toggles the summary and detailed figures in History and Advice. The A/B chart compares the medians of total held time on one scale. Speed differences are in percentage points. The resolution line compares the configured internal scales. Image quality still needs human review. Auto scale illustrates the saved range for the next launch, with the latest session shown separately below it.

## Game keyboard in 0.1.9

After retro_init the frontend registers a SWKBD handler with the two bundled r34 cores. Execute queues a request and the main loop presents an interactive keyboard on the lower plane between core frames. Confirm passes through the core's validation and Finalize. A game can request a retry. The keyboard uses touch or D-pad and A, with B to undo a keystroke, X for Shift, Y for the language list, START to submit and SELECT to cancel when offered.

On English and accented layouts, Shift or X capitalizes the next letter. Two presses within 350 ms lock uppercase until the next press. A temporary switch to symbols preserves the lock. Changing languages or opening a new input prompt clears it.

The globe opens the same list as Y. Touch a row or use Up/Down and A. B dismisses the list. The launcher saves only a language code in `/data/peel/keyboard-language.cfg` across games. Temporary symbols and numeric prompts leave it unchanged. A missing or invalid code falls back to English.

The adapter depends on the bundled C++ applet ABI. Recheck the header and run test-session-arm.sh against both cores when replacing them. The current interface does not supply password masking or initial text. Test fixtures use synthetic input and never need a game dump.

The optional pinyin input uses a read-only mapping of runtime/pinyin.bin from the app root. Switching to a non-Chinese layout, confirming or canceling releases the mapping. This is a single-character dictionary with no personalization. Kana input uses local romaji rules. No text is sent online.

The checked-in dictionary is built from [Unicode 17.0 Unihan](https://www.unicode.org/Public/17.0.0/ucd/Unihan.zip) and filtered by the BananaOS Fusion Pixel font's supported characters. Preserve vendor/Unicode-License.txt when redistributing. For regeneration see build-pinyin.py, which requires Python and fontTools. The normal build uses the supplied binary. The Linux test suite samples the dictionary mapping in /proc/self/smaps separately from the fonts and panel buffers.

## Button mapping and display names in 0.2.0

On the original RG DS, 0.2.4 adds **Button mapping → D-pad → Swap with right stick**. Press START to apply. The right stick sends eight-way D-pad input. The D-pad takes over the selected right-stick role. Choose **D-pad** again to disable the swap. The RG DS Plus has one stick and keeps the left-stick swap only.

Select a game, open **X → Controls**, highlight **Button mapping** and press **Y** to choose **This game** or **All games**. Press **A** to edit. The pause menu opens the same editor for the current game.

- Choose **Swap stick / pad** to use the D-pad for full-speed movement in eight directions and the left stick for D-pad actions. Choose it again to restore the normal directions.
- Select a button to change its action. Shared or unassigned actions appear in the preview. The trigger chosen for tilt keeps tilting until **Tilt button** is changed or turned off.
- In **This game**, **Copy from game** copies the other game's overrides. Unchanged buttons continue to follow global settings. **X** resets the highlighted button. **Reset all** clears the selected layout after confirmation.
- Press **START** to apply or **B** to back out. Release held buttons and center the stick after saving. Menu navigation and F shortcuts always use the physical controls.

To distinguish games with the same filename, open **F → Game tools → Rename game**. Enter up to 56 characters and save. Restoring the original display name leaves the file, settings and saves in place. Custom names are stored in `/data/peel/names.conf` by card and relative path. Moving or renaming a file changes its identity.

## Tilt button

0.1.10 added tilt on R2. From 0.2.11 the choice is Off, R2 or L2. The saved key is still `peel_r2_tilt`: `on` means R2 and `l2` means L2, and 0.2.10 reads `l2` as off.

Open **X → Controls → Tilt button**. Use Y for the current game. The default is off, which leaves L2 and R2 mapped to ZL and ZR. Changes in the pause menu apply on resume. Release the trigger first if it was down in the menu. On 0.1.9, relaunch after changing this option. Hold the trigger and move the left stick to tilt. The calibrated stick uses the selected dead zone and up to 90 degrees of tilt. Release it to level the virtual console. Hold F first to use F + R2 for fast-forward.

The frontend sends synthetic gravity and angular velocity to the bundled cores through the libretro sensor interface. No physical motion sensor is required. ZR is unavailable with R2 chosen and ZL with L2. The left stick stops sending movement while the trigger is down. The other trigger keeps its assignment, including the face-button C-Stick.

## Session advice

Press **F → Y** after at least a minute at fixed resolution. **X** in Advice switches between session advice and the manual A/B results. Pending 180-second samples still require review. The single-launch test uses a temporary profile, disables Quick Resume, and leaves in-game saves available. Quit normally and compare the same scene. Save only after checking image quality. Undo covers the last saved option and preserves unrelated changes and inherited settings.

The following are conservative trial thresholds, not hardware ratings.

- Require normal speed controls, matching launch settings and game context, CPU thread time, shader and GPU counters, and both displays. Do not promote interrupted or incomplete runs. The game thread CPU clock excludes time asleep. GPU wait is accumulated render wait time. Neither is a device-wide utilization reading.
- At less than 97% emulation speed and GPU waits of at least 10% of the session, try the next lower resolution or disable SGSR at the minimum. For a busy main thread (at least 90%) and less than 5% GPU wait, test automatic frame skip if disabled. Shader waits at or above 1% call for repeating the scene with a warm cache.
- With at least 99.5% speed, low wait and CPU time, and no holds, try one higher resolution. This is a quality experiment. It requires at least 99% speed after the change.
- Both runs must last at least 60 seconds and their lengths must match within 20% of the original. For a speed change require at least two percentage points of improvement or 30% less held time from at least 100 ms/minute. Reject added held time on either display, a drop over 0.2 FPS on either display, speed loss over 0.5 percentage points or a peak gap increase over 2 ms. These are screening rules for a single trial. Scene equivalence and image quality depend on the player.

## Performance data in 0.1.9

Open **F → Y → START** or **X → Graphics → START** from the library. Browse with Left and Right. The two screens show averages, confidence, storage and actions. Confirm a recommendation twice with A. Only resolution, SGSR and auto frame skip can change. Undo restores the previous overrides or inherited defaults for fields still at the applied values.

Clean fixed-scale sessions and one-off guided trials can update the local summary once on exit. Keep a normal speed for at least 60 seconds. State loads, fast-forward, incomplete display samples, manual trials and shader waits of at least 1% of the session exclude a run. Measurements from different scenes can differ. For a controlled check use the A/B test.

The first four runs carry equal weight. Later runs carry 25% each when added. A candidate needs at least three consistent runs. Six runs with tighter speed and stall tolerances qualify for high confidence. With no current baseline, a candidate must average at least 97% speed. Otherwise it must improve speed, holds or resolution within the display and speed tolerances. Changes to the game, runtime file timestamps or active mod profile can hide older results.

The local file `/data/peel/learning-v1.bin` uses 128-byte checksummed summaries and hashed profile and context identifiers. The limits are 32 combinations per game and 78,112 slots overall (9,998,336 bytes). Repeated settings update the same slot. When full, replacement considers age, performance and confidence. **A → X** clears one game's records or all records. Cleared internal slots can be reused without shrinking the file. A full reset truncates it. Saves, settings, session summaries and manual comparisons remain intact.

## History, comparison and advice

Open a game's card and press **X**. Switch pages with **L/R** or tap a tab.

1. **History** shows the last two normal exits, including untested play. The presenter counts intervals between new top-panel frames using the DRM flip timestamp. A hold is a gap of at least 100 ms. Its full duration counts toward total held time. Display FPS counts these intervals. Emulation speed estimates guest frames relative to the core's declared rate. Pausing breaks the interval. Initial loading ends at the first top flip. In-game loading can still contribute to holds. Shader blocking comes from this launch's final core report when Shader log is enabled and may overlap holds. A dash means no measurement.
2. **Compare** saves the current six display settings including half-scale targets as A. Use Left/Right on a row to change the copy B. Touch the B column to step a value. Touching the name or A column only moves focus. Highlighted rows with a side marker differ from A. **Y** compares the top-screen fit on one pinned image. Check rendering quality in the game. Select Restore A or Use B and confirm to apply on the next launch. B is a per-game override. A restores inheritance wherever the inherited value still matches the baseline. Creating a new A clears the comparison. Re-editing B clears B's samples.
3. With distinct A and B, launch one of them. Keep the power mode, route, save and cache conditions the same. Warm up first. At the start of that route open **F** and press **L2** on Pause or touch the test button. Play for 180 uninterrupted seconds. Opening Pause early interrupts the sample and permits a retry. Quit normally. Review the sample in History before testing again. Count only matching runs with clean visuals. Discard a cold run or a different route. Report any rendering errors. Scene, power and warm-cache checks are manual. Skip-draw shader mode requires a shader log with zero skipped draws.
4. **Advice** uses the medians of the latest three accepted tests per side. B qualifies with at least 30% less total held time, no slower emulation or display FPS and no increase in the longest gap. The card shows the measured difference. It never applies a suggestion automatically. A visual issue or skipped draw blocks recommendations until a new comparison. Use Undo to restore the previous six game overrides after applying a setting. Later changes to those controls disable stale undo.

The comparison checks the game, frontend, core and bundled Mesa file metadata, relevant preferences and mod selection. This is a local comparison guard based on metadata. Record SHA-256 separately for release benchmarks. Keep the bundled launch scripts and runtime directory layout together.

### Dual-screen details in 0.1.9

In History or Advice, press Y and switch pages with Left/Right or the arrows beside the footer hint. The second page compares the two most recent sessions or three-run medians. Each display counts intervals between distinct game buffers confirmed by KMS. A reused image can still be presented. Poll → top flip estimates the average time from reading a new button or touch press to the next eligible top display event. It excludes physical switch and LCD response time. Temperatures are sampled CPU and GPU peaks. A dash means there was no valid reading.

GPU wait is the sum of time core threads spent waiting for graphics work. Threads can wait simultaneously. This value is cumulative and cannot be read as GPU utilization. Only the first 32 bytes of the optional r26 render counter structure are needed. When A and B differ in half-scale targets, each enabled trial needs at least one measured half-scale target and each disabled trial needs a measured zero. Missing counters, inconsistent results or a detected rendering defect block advice. Other comparisons can still use older cores.

A lower bottom-screen FPS or more bottom holds also blocks advice. A/B tests use fixed scale and need valid measurements from both panels. Verify the scene and image quality when reviewing a test. No image is uploaded. Save a new A after updating from 0.1.7. The previous five-setting undo remains available while those overrides still match.

## 4:3 Vert+ (experimental)

Under OpenGL ES → Advanced, Shader lookahead prepares upcoming programs during unavoidable waits in Skip draws mode. The default is off except for a built-in title profile. Game settings take precedence over explicit global settings, then the built-in default. Reset clears the selected layer. Relaunch to apply. Wait mode and Vulkan keep their existing behavior.

Under Graphics → Advanced, use the game override or set a default. Launch again after changing it. The profile key is `peel_vert_plus` with values `off` (default), `auto` and `on`. Disable widescreen cheats first. Off uses the saved screen fit. Auto looks for six 3D votes in twelve ticks. It returns to 5:3 after 18 flat-only top passes or 90 ticks without a qualifying 3D pass. A short fade or a held frame alone does not trigger an immediate switch. A dense, screen-spanning software overlay can count as a menu even when a 3D scene continues behind it. On keeps 4:3 output even in menus. The panel fit temporarily takes precedence over the saved choice.

The vertex stage of either renderer scales the vertical clip coordinate by 0.8 on recognized upper views. This preserves horizontal coverage and exposes up to 25% more height at a fixed distance. The game can still cull objects before submitting them. Small separate HUD elements can be corrected, while baked overlays, post-processing and unrecognized projections may stretch or leave gaps. Disable the option if those artifacts interfere. The bottom panel, touch mapping and resolution controller retain their own settings.

## Dynamic dual-screen resolution (experimental)

Select a game, press **F → Select** or tap **Auto scale** on the card. You can also use **F → R** during gameplay to change the mode in General. Set internal resolution to the desired maximum between 1× and 2×. Use Left/Right on **Top minimum** or tap its arrows to save 0.75×, 1× (default), 1.25× or 1.5× for this game. Both screens uses the lower of this setting and internal resolution as the top floor. On OpenGL, **Bottom minimum** sets a floor for both automatic modes. Set it to 0.75× (default), 1×, 1.25× or 1.5×. The game override can raise the shared bottom limit, up to the internal resolution. The profile key is `peel_bottom_min` and the frontend supplies `PEEL_BOTTOM_MIN` at startup. The frontend reads `peel_top_min` from the game profile and supplies `PEEL_TOP_MIN` before loading either core. Selecting 0.75× as the internal resolution keeps scaling fixed. Confirm the mode with A and relaunch. The choice is local to this game. Use **Fixed** to restore the existing resolution choices. Switching back to Fixed also makes the A/B test available again.

| Mode | What the renderer does |
| --- | --- |
| Fixed (default) | Leaves both scales under the previous controls. |
| Bottom only | Keeps the top at the selected maximum. Can reduce independent bottom targets down to the bottom minimum (default 0.75×). |
| Both | Prefers the bottom on ties. Eligible upper 3D targets can scale independently even when the bottom is already at 0.75× or is not observed. |

On OpenGL, the renderer tracks recent LCD addresses across buffer rotations. It keeps distinct layouts at one address separate and ignores ambiguous LCD destinations. If a game crops the bottom screen from a larger image, only the LCD copy gets the bottom scale. A shared source may still render at its original resolution. Upper 3D targets require depth evidence. Shadows and multisampled targets are excluded. The outer display layout, user interface and touch coordinates stay unchanged. Bottom resolution can set a lower ceiling for the bottom screen. Selecting 0.75× keeps that target at the floor and does not count as an automatic drop. Pause shows the current target levels in top / bottom order. Auto scale shows which screens were reduced in the previous session and how many changes occurred.

A nonblocking GL fence probes queued GPU work roughly every 80 ms. The renderer starts voting after 4 seconds. A reduction normally requires 16 pending fences out of 24 polls. Both can also react to 12 upper 3D samples still pending after at least 32 ms in one window. Late CPU frames with completed fences do not count as pressure. Bottom steps require at least 12 distinct observations and a recent lower target. Recovery requires no pressure and at least 22 early completions or two clean 30 Hz windows on GL. Transitions have an 8 second cooldown. Large time gaps and measured shader waits of at least 1 ms reset the vote. This is a queue-delay heuristic. It does not measure GPU utilization directly. OpenGL reuses dirty surfaces on demand across transitions. A scale change can still cause a visible hitch. Test on the handheld before enabling for a title. No game performance claim is implied.

## Data

The library supplies a profile path based on SD slot and relative game path. Beside `/data/peel/games/<key>.conf` the frontend can create three files.

| File | Contents |
| --- | --- |
| `<key>.pin.png` | One 400 × 480 composite in portrait order, top and bottom. Only written at the user's request. The library displays the center 320 × 240 area of the bottom half. |
| `<key>.play` | `play1 total_seconds last_seconds sessions`. Time starts at the first displayed frame and stops in the pause menu. A normal exit records sessions of at least one second. A crash can lose the latest session. |
| `<key>.lab` | Two session summaries, one pending test, the A/B settings, up to three reviewed tests per side, review status and the last undo record. |

These files are local. They contain no emulator memory state. Moving a game or switching card slots changes the profile key. Back up and restore these files with the profile. Removing only the PNG clears the picture. If a picture is absent or unreadable, the card displays the title artwork.

## Build both cores and test the OpenGL controller

Build the pair using [the release build](../README.md#build-from-pinned-inputs). For the controller test, prepare the patched sources in a new directory. Run from the extracted source root.

```sh
out=$(mktemp -d)
PEEL_CHECK_ONLY=1 bash standalone/state/build-core.sh "$PWD" "$out/test"
g++ -std=c++20 -O1 -g -no-pie -fsanitize=undefined,address -fno-omit-frame-pointer -I"$out/test/core-src/src" -I"$out/test/core-src/externals/fmt/include" standalone/play-card/test-scale.cpp -o "$out/test-scale"
UBSAN_OPTIONS=halt_on_error=1 "$out/test-scale"
```

## Build and check

Edit the Play Card, pause menu, on-screen keyboard and room browser in
[src/menu](../../src/menu/). Edit the session, display, input and recording headers
in [src/runtime](../../src/runtime/). The [BananaOS UI patches](../../patches/ui/) are shared. The build scripts, tests and
`peel_dynamic.h` core interface stay here. [sources.sh](../sources.sh) assembles
`standalone/play-card/` for RG DS and Duo Lite builds. Run the tests below from
the checkout to use the same sources.

Use Ubuntu 24.04 with the cross dependencies in [the build guide](../README.md#build-from-pinned-inputs), GNU patch and AArch64 ALSA development files. From the repository root run

```sh
bash test-device/play-card/build.sh /path/to/extracted-0.2.10 /path/to/mesa-src /path/to/target-mesa /path/to/new-output
```

Use the [v0.2.10 source asset](https://github.com/ievy3/Peel-3DS/releases/download/v0.2.10/Peel-3DS-v0.2.10-source.tar.gz) and the target Mesa library directory containing `libGLESv2.so.2`. The script copies the frontend from [src/frontend](../../src/frontend/README.md) and builds `library` and `runtime/peel`; a whole package comes from the [build command](../../docs/build.md). To rebuild v0.2.7 itself, check out the `v0.2.7` tag and use its [source asset](https://github.com/ievy3/Peel-3DS/releases/download/v0.2.7/Peel-3DS-v0.2.7-source.tar.gz). That version checked the base frontend hashes and patched a temporary copy. Use its outputs `library` and `runtime/peel` together with both r34 cores. The full source archive also supports a fresh build without the original Ninja checkout.

For a native Linux test use GCC, G++, libdrm, ALSA, libpng, FreeType and zstd headers and libraries, plus the BananaOS asset directory containing `banana/fonts` and `rnds/fonts`. The tests redirect data to a temporary directory, generate a synthetic two-panel color pattern and render the actual UI without opening the device.

```sh
bash test-device/play-card/test.sh /path/to/extracted-0.2.7 /path/to/ui/assets /path/to/rendered-panels
bash test-device/play-card/test-launch.sh
bash test-device/play-card/test-loader.sh /path/to/extracted-0.2.7
```

The output contains 640 × 480 BGRX panels. Set `SANITIZE=1` to enable AddressSanitizer and UndefinedBehaviorSanitizer. The card tests cover both panel sizes, four menu languages, synthetic flip events, review, recommendation gates and rollback. The launch test runs the original supervisor with redirected data and a stub game to check the five game overrides and return to the library. Check visual quality, touch input and sound separately on hardware.

`test-android.cpp` builds the library with `platforms/android/platform.h`: the check for new versions, and the pages that are left out without `manage.py`. It also checks when the checkpoint of a hidden app is offered, and what is read from added game folders. `test-pause.c` is built a second time with `PEEL_BACKGROUND_SAVE` for writing and retiring it. That build also covers the phone's motion beside the tilt button and the imported camera picture; `platforms/android/test/test-motion.cpp` and `test-motion.sh` cover old samples and the axes. Which APK the app picks is tested by `platforms/android/test/test-update.sh`.

## ARM64 session check

With QEMU user mode and the AArch64 cross toolchain installed, run
`bash test-device/play-card/test-session-arm.sh /path/to/extracted-0.2.7-source /path/to/extracted-app/runtime`.
This tests the r26 render metrics ABI on both builds, their native Gateway readers and fast-forward queries
against the actual frontend callback. Each timing loop runs for 22 seconds without a game.
The test loads inert example data in a temporary directory. It never executes those codes.

## Top display verification

640 × 480 panels keep the top plane upright and at panel size for both play and pause. An OpenGL ES blit applies the fit and any counter margin before the buffer is queued. Four 640 × 480 XRGB buffers use about 4.7 MiB. Larger panels retain the direct scanout path. For comparison only, set PEEL_FIXED_TOP=1 to force the blit or PEEL_FIXED_TOP=0 to select direct scanout before launching. Look for "Panel copies" in the game log. With OpenGL, a border color or PNG uses the same blit on every model while it is on, about 12 MiB for four 1024 × 768 buffers. A swapped 640 × 480 model also copies the lower image for its upper panel.

Vulkan keeps both game images on the primary planes and uses [KMS overlays](../../drivers/vulkan/BUILD.md#borders) for the bars.

Cycle Stretch, Crop sides, Half-way, 16:10, Keep aspect and Stretch with both Pause and Quick. In 16:10, check that the top image is centered at 640 × 400 or 1024 × 640, with no crop and no change to the bottom display. Check the game after resuming, with and without the FPS overlay, then reopen the library. Reconnect both displays in Manage explicitly cycles both display controllers. Check for a visible picture on each physical panel. A successful commit or a framebuffer dump alone cannot verify panel output.
