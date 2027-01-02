# Peel · User guide

[Installation](../README.md#install-on-bananaos) · **English** · [한국어](guide.ko.md) · [简体中文](guide.zh-CN.md)

## Start here

On the Duo Lite or Android beta, read [Differences between devices](#differences-between-devices) first.

Starting with 0.3.1, the default name in Apps changes to **Peel** after the first successful launch. If you still see **Peel 3DS**, open it and restart the launcher to refresh the list. Custom names, saves, settings and update paths stay the same.

Open **Apps → Peel**. Browse on the upper screen and use the lower screen to launch a game, change its resolution or adjust the picture. Vulkan can switch GPU drivers for the game. Peel restores the regular driver on exit.

If you see `store/store/`, extract the ZIP one level higher. The launcher should be at `store/tiles/Peel 3DS.sh`.

**Try it without a game.** Leave the library empty and choose **Homebrew → Display & input test**. Press A to increase the count on the top screen. Touch the lower screen to see the coordinates. Press **F + Start** to return.

### Getting started with 0.3.6

Start with OpenGL. For a taller 3D view, turn off widescreen cheats and try **X → Graphics → Advanced → 4:3 Vert+ → Auto**. For a sharp top screen and a lighter load on the bottom, start at 1× internal resolution, set Bottom resolution to 0.75× and leave Bottom minimum at 0.75×. Relaunch the game after changes.

**Prepare shaders early** (Shader lookahead up to 0.3.6) is available in **OpenGL ES → Advanced** with **Skip draws**. Peel enables it by default for one title. Override it for a game and restart to apply. It can reduce waits during compilation. Turn it off if frame pacing gets worse.

[Full 0.3.6 notes and credits](releases/v0.3.6.md) · [Read notes on the device](#whats-new)

### More options

- **Particles on GPU** (GPU geometry shaders up to 0.3.6) is on by default. If sprites or particles look wrong, highlight this row under **Graphics → Advanced**, press Y to edit this game, turn the option off and restart. Press X on the row to use the global value again.
- **3GX plugins** are optional. Select a game, open **X → Manage → Y → X**, and use the folder shown on the top screen. The usual location is `peel/save/Azahar/sdmc/luma/plugins/<TITLE_ID>/`. Choose one trusted `.3gx` file and restart the game without a state. A successful load does not guarantee the plugin works with your version. Select Off to disable it without deleting the file.
- **Backup history** opens with X in the save manager. Press X again to switch cards. Import a backup from SD2 to SD1 before restoring it. For in-game SD saves, **Auto backup on quit** keeps the last three changed copies after normal exits. It starts off and leaves manual backups alone.
- **Launch recovery** can try the last working settings once after a failed launch. Save them only if they help. Extra diagnostics stay local unless you share them. You can also start once with the other graphics API. This changes no settings and loads no state.
- **Original RG DS** users can open Button mapping, choose D-pad, select Swap with right stick and press START to apply. RG DS Plus has no right stick.

## Differences between devices

This guide is written for the RG DS series. The Duo Lite and Android betas differ in the points below. For the highest resolution and the Vulkan drivers see [Differences by device](../README.md#differences-by-device).

| In this guide | Duo Lite (beta) | Android (beta) |
| --- | --- | --- |
| The `peel/` folder | `peel-duolite/` | `Peel/` on the internal storage |
| Where games go | `roms/3ds/` on the card | `roms/3ds/` on the internal storage or the SD card, and folders that you add |
| In-app update and restoring the previous version | No. Install the new ZIP by hand | No. Peel tells you about a new version. Download the APK in the browser and install it over the old one |
| CIA files, cheats, backup and restore, importing Mii system files, exporting diagnostics | The same | Not yet |

Duo Lite does not support PNG border images or recording. Android does not have the game trash, **Performance advice**, recording, **Install OpenDSP** or the start without mods in Launch recovery yet. It also cannot use the camera or the microphone of the device.

### Using Peel on Android

- **Library.** Tap a game to select it and tap it again to start it. Hold it to open its play card. Swipe to change the page. With a controller, use the buttons in this guide. Turn on **SCREEN → Buttons in the library too** to see the 3DS buttons while you use your fingers.
- **F button.** A short press opens the menu. Hold it and press another button for a shortcut. With two displays or a controller the buttons are hidden. Touch the upper screen outside the picture to show them. Android's back gesture is B in the library and opens the menu in a game.
- **Screen layout.** Press **SCREEN** in a game to choose the layout, the main screen, the place and size of the small screen and the rotation. Set **Layout applies to** to **This game** to keep a layout for that game only. Under **Move and resize buttons** you can drag the buttons. While Peel uses two displays you can only choose the main screen. Turn off **Use both displays** to see the other choices.
- **Game folders.** In the library, press **SCREEN → Game folders → Add a folder**. You cannot choose the whole internal storage. A game that you move to another folder counts as a new game for its settings and save states. The saves made in the game stay.
- **Automatic save when you leave.** When you go to another app or turn off the display, the game pauses and Peel saves its state separately. If Android closes Peel meanwhile, you can choose **Load auto-save** the next time you start the game. Your own slots and the saves in the game do not change. Peel removes this save when you quit or restart the game, so keep saving in the game as well.
- **Device motion.** Turn on **SCREEN → Device motion** to tilt and shake the device in games that read the motion sensors of the 3DS. It is off at first.
- **A picture for the 3DS camera.** In a game, choose a picture, such as a QR code, under **SCREEN → Picture for the 3DS camera…** and close the menu. The camera of the game then shows it. **F + ZL** turns it off and on. If you choose the picture in the library, press **F + ZL** in the game to show it.
- **GPU driver.** On Qualcomm devices, **SCREEN → GPU driver** in the library installs a Vulkan driver ZIP that you downloaded. It is used for Vulkan only.

[More about Android (Korean)](android.ko.md) · [More about Duo Lite (Korean)](../platforms/duolite/README.ko.md)

## In-app updates

**v0.1.4 is the first public build with an updater.** If you have an earlier public version, [install a current ZIP manually](../README.md#install-on-bananaos) first. Use these steps for later releases.

1. Save in your game and press **F + START** to return to the library. Connect to Wi-Fi.
2. Press **X** for settings, then press the **L** shoulder button twice to reach [System (4/5)](../assets/screenshots/system-en.png). Press **START** or tap **Updates** at the bottom.
3. Highlight **Check for updates** and press **A**. Compare **Installed** and **Latest release** on the top screen. **No newer version** means there is no eligible upgrade with your current filters.
4. When **Update available** appears, check the size beside **Download and install**. Select it with **A**, review the version and press **A** again to confirm. **B** cancels the prompt.
5. Keep the device powered on and the SD card inserted while Peel downloads, verifies and installs the files. When the library reopens, check **Installed** in the same menu.

**Check on startup** is on by default and leaves installation up to you. **Update channel** chooses what a check offers: **Stable** offers full releases only, and **Beta** also offers pre-releases, which may contain experimental features. New installations start on Stable. An installation that was already in use keeps its earlier choice: pre-releases on becomes Beta, and pre-releases off becomes Stable. Every check offers only a version newer than the one installed, so switching from Beta to Stable never installs an older version. If Stable has no full release yet, the screen says so and suggests Beta.

**Signed updates** · From the first version that supports it, Peel checks a release signature before it downloads an update, on both channels. If the signature is missing or does not match, nothing is installed and the current version stays. Restoring a backup from before this change still works. The screen notes that the older version does not check signatures. [Details](release-signing.md)

**BananaOS icon (0.2.9)** · After the in-app update reopens Peel, return to Apps to see the pixel art icon. Peel keeps its original logo inside the app. The updater leaves custom icons alone. Restoring 0.2.8 brings back the previous stock icon.

### What's new

After an in-app or manual install, the notes open once per version. Select an item below to read its details above. In 0.3.6, use Left and Right to browse six items across two pages. Press **A** or **B** to close.

- **System → Updates → X** shows the installed version's notes offline.
- When an update is available, press **Y** on the Updates screen to preview its notes over Wi-Fi. This does not install anything. The 0.1.6 updater can only show the changes after you install 0.1.7.

### Restore a previous version

1. Press **X → L twice → START** from the library. Highlight **Restore previous version**. The top screen now shows **Backup** in place of **Latest release**.
2. Check the backup version and press **A**. At **Restore and restart?**, press **A** again to proceed or **B** to cancel. The backup is local, so you can restore offline.
3. When the library reopens, check **Installed**. The build you just left becomes the backup. If both builds support the updater, you can use the same menu to switch back.

From 0.1.9, Peel removes the older backup after the new library displays its first frame. Restore swaps the active app and its one backup. Restoring twice returns to the version you started with.

**Seeing a dash (`—`)?** A manual ZIP install creates no backup. A successful in-app update keeps one selectable copy in `/data/peel/updates/previous`. If no backup is available or you cannot open Peel, manually install the BananaOS ZIP for the version you want from [Releases](https://github.com/ievy3/Peel/releases). On v0.1.3 and earlier, the next upgrade also requires a ZIP.

**Saves and settings stay on the card.** Restoring the app leaves game progress unchanged. Save in the game before changing versions and load save states only with the version that created them.

**If an update fails**, check Wi-Fi and free space on the first SD card. If the release changed or verification failed, start again with **Check for updates**. If the library never opens after installation, relaunch **Apps → Peel**. The launcher restores the backup if the new version failed to finish showing its first screen and a backup is available.

<details>
<summary>RG DS Plus test results and confirmation screens</summary>

On BananaOS 0.7.0 we restored a private test build, then reinstalled v0.1.4 from GitHub. The library reopened automatically both times. All 81 files checked, including saves, save states and settings, retained their original SHA-256 hashes. All 40 installed app files matched the public ZIP. The v0.1.4-dev build shown below was used only for testing. You can start with the public v0.1.4 ZIP.

<p align="center">
  <a href="../assets/screenshots/update-install-test-en.png"><img src="../assets/screenshots/update-install-test-en.png" width="46%" alt="Install confirmation during the device test"></a>
  <a href="../assets/screenshots/update-restore-test-en.png"><img src="../assets/screenshots/update-restore-test-en.png" width="46%" alt="Restore confirmation during the device test"></a>
</p>

</details>

## Find and play games

If BananaOS asks for `.sh` launchers, open **Apps → Peel** directly. Peel scans `roms/3ds/` on both cards and up to seven levels of subfolders for `.3ds`, `.cci`, `.cxi`, `.3dsx`, `.zcci` and `.cia` files. Hidden files, symbolic links and Pocket Native `.sh` launchers are skipped. The grid shows up to eight games per page. Wait briefly on a long title to see the full name scroll on both screens.

| In the library | Action |
| --- | --- |
| D-pad or swipe left/right | Move between games |
| L / R | Switch between All, Recent, Favorites, Homebrew and Install |
| Y or the star | Add or remove a favorite |
| Select | [Search the current tab](../assets/screenshots/search-en.png) |
| X | Open settings for all games. Press Y there for the selected game |
| A | Launch the game or choose between recovery, Quick Resume and a normal start when offered |
| START | When manual saves exist, use **Save slots** in the middle to compare five slots and timestamps. Otherwise launch the selection |
| B | Clear an active filter, then exit to BananaOS |

**Homebrew.** Your homebrew appears in both **All** and **Homebrew**. The built-in **Display & input test** appears only in **Homebrew**. Press **A** on an empty **All** tab to open **Homebrew**.

**Menu animations.** Open **X → System → Menu animations** in the library and select **Off** for instant menu and tab changes, including in the pause menu. Long titles stop scrolling. This setting applies to all games and defaults to **On**.

**Menu volume and sorting.** In **X → System**, change menu sounds from 0% to 100% in 5% steps. The default is 75%. Set 0% to mute both menus. Game audio is independent. BananaOS can also disable menu sounds. During play, open **F → System** to change the same volume for all games. Library order affects the All and Favorites tabs.

**Game overrides.** Open **F → Down → Game overrides** in the library. Compare settings with the global values, press A to review one change, then X to reset it or B to cancel. Button mapping highlights held buttons and shows conflicts before you assign an action.

**Performance data.** Press **X → R → START**. When both settings have at least three consistent samples in the same environment, Peel shows the measured change in speed and top-screen hold time per minute.

**Search.** Type by touch or with the D-pad and A. `le` matches `Legend`. Search ignores ASCII case, spaces and hyphens. L/R cycles through extra characters from titles, including Chinese characters and Korean initials. X deletes one character, Y clears the field, Start applies and B cancels.

**Artwork.** Peel first reads the embedded SMDH icon. If it is missing, place a matching PNG beside the game, such as `Demo.png` beside `Demo.3dsx`, up to 2048×2048. Otherwise Peel shows a landscape. It caches up to 24 icons.

**During play.** Press **F** to pause, **F + L3** to cycle the top-screen fit or **F + Y** to toggle the FPS counter. Save in the game before choosing **Quit game** or pressing **F + Start**. A normal exit restores your tab, filter and selection. A failed launch or forced exit can return you to BananaOS.

**Volume indicator.** Press the side volume buttons during play to see the system volume on the upper screen. To hide it, switch off **X → System → Volume indicator** in the library before launching the game. Menu volume controls only the sound effects in Peel’s menus.

**Fast-forward.** Press **F + R2** to switch between normal speed and fast-forward. Version 0.1.7 updates audio timing during fast-forward to prevent freezes during video playback. If a scene still stalls, try normal speed and include the selected speed limit when reporting it.

**Fast-forward audio in 0.2.7.** Open **X → Controls → Fast-forward audio**. Press **Y** to change just the selected game. **Game speed** is the default. **Normal speed** keeps sound at its usual speed during fast-forward. Dialogue may lag or skip. Restart the game after changing this setting.

**Export & GitHub QR** adds a compact JSON summary to the issue draft. Check the draft before submitting it. The full report stays in `peel/diagnostics/`.

Press **F + Y** to toggle the counter. In 0.3.3, yellow **FPS** counts the game's top-screen buffer swaps per second. Mint **EMU** shows emulation speed. A game can run at full speed (100%) while updating its picture less often than the display refreshes. A dash means the counter is waiting for data or the core cannot provide it.

Choose **General → FPS counter → FPS + °C** to add CPU temperature in blue and GPU temperature in green. Readings refresh once a second. Unavailable sensors are omitted.

In 0.3.1, the Vulkan FPS counter uses the space above the picture when the display can show it there. The counter stays over the picture when there is no top margin or the display cannot provide a layer.

## Play Card and performance

Select a game and press **F**. Use **X** for history, **Y** for advice or **Select** for Auto scale. During play, pause with **F** and press **Y** to pin a screenshot. This image contains no save state. **F → R** opens General for this game.

**Session advice in 0.1.9** uses at least 60 seconds of play at fixed resolution and normal speed. Avoid fast-forward and state loads. Quit from the pause menu, then press **F → Y** in the library. If the A/B results appear, press **X** to switch views.

**Auto diagnosis in 0.2.7.** Select a game and press **F → Y** to see its baseline session. From a trial or A/B summary, press **Y**, then **Left** to reach page 3. Play for at least 60 seconds at normal speed and fixed resolution, then quit from the F menu. Check speed, frame gaps of at least 100 ms, audio recoveries, audio dropped or stretched, and peak CPU and GPU temperatures. A dash means no reading was available.

Two audio recoveries or 100 ms of dropped audio prompt a recheck at normal speed. These counters cannot measure subtitle sync. You choose whether to test and save a suggested setting. Turn off **X → System → Run diagnostics** to hide automatic diagnoses. **Export diagnostics** shows the last game run on the device regardless of your current selection.

From the library, open **Performance data** with **F → Y → START** or **X → Graphics → START**. Browse settings with Left and Right to compare speed, FPS and holds on both displays, and temperature. Recommendations require at least three consistent runs with the same settings. Different scenes can produce different results. Press **A** to review and confirm changes to this game's resolution, SGSR or auto frame skip. Use **Undo learned settings** to revert them.

On a clean exit, Peel updates a 128-byte summary and weights recent results more heavily. The file holds up to 32 combinations per game and stays under 10 MB in total. Older, weaker results are replaced first. Select the reset option for one game or all games and press **A → X** to confirm. Saves, settings and A/B results are kept.

**Try once** tests one option using a temporary settings file. Repeat the same route for about the same time. Quick Resume is disabled during the trial, so save in game. When you quit, Peel returns to the original settings and shows speed, both screen rates and time spent in holds per minute. Choose **Save tested setting** only if the results improved and the picture looks right. **Undo last application** restores the previous value.

For [a controlled A/B comparison](../test-device/play-card/README.md), use Fixed scale. Create A and B in Compare. Warm up, pause, press **L2**, then play the same route for 180 seconds. Review each sample after a normal exit. This comparison needs three accepted samples per side. You decide whether to apply the suggestion and can undo it.

In History or Advice, press **Y** and use Left and Right for panel rates, estimated input timing and peak temperatures. A dash means no measurement. Save a new A after updating. For half-size 3D scenes, check the image after each trial. Peel needs measurements from both screens and confirmation of which runs actually used smaller targets.

On OpenGL and Vulkan, select a game in the library and open **F → Select**. Choose **Bottom only** to keep the top at its maximum or **Both screens** to let eligible top 3D scenes adjust too. Set internal resolution to the maximum you want (1× to 2×) and relaunch. Auto scale changes in 0.25× steps.

On OpenGL, use **F → Select → Bottom minimum** to select 0.75× (default), 1×, 1.25× or 1.5× for this game. Both automatic modes use the setting. For example, you can keep a shared 0.75× bottom setting and raise the minimum to 1× for one title. Internal resolution remains the upper limit. Relaunch to apply.

Under **F → Select → Top minimum**, use Left/Right to choose 0.75×, 1× (default), 1.25× or 1.5× for this game. Only Both screens uses this setting. When the minimum equals or exceeds internal resolution, the top stays at internal resolution. With the default bottom minimum, Bottom resolution can cap the bottom at 0.75× while Both screens still adjusts eligible top 3D scenes. Setting internal resolution to 0.75× fixes both scales. On OpenGL and Vulkan, press **F + Y** to see the current top (↑) and bottom (↓) scales next to the speed. **↑1.00× ↓0.75×** means only the bottom is reduced. Arrows are orange below the maximum and white at the maximum. Fixed mode hides both readings.

## Save states

Choose one of five slots with **Left/Right** in the pause menu and press **A** twice to save or load. **F + R1** overwrites the selected slot immediately. **F + L1** loads it. To return to the point before a manual load, go left from slot 1 on the Load row and choose **Undo**.

In the library, press **F** then **Down**. In **Game tools → Quick resume**, press **A** to cycle through **Off** (default), **Ask first** (previously On) and **Automatic**. Both enabled modes save when you quit with **F + START** or **Quit game**. Automatic loads the latest quick state on launch. An emergency checkpoint still prompts you to choose. If restoration fails, Peel starts normally and skips quick saving for this session to protect the original file. Save in game.

On BananaOS 0.8.1, opening the lid after sleep resumes your session. If the system powers off after sleep, Peel tries to write a quick state for games with **Ask first** or **Automatic** enabled. The shutdown window is short. Low memory or a slow card can prevent a new save. Keep saving in-game. When memory is low, Peel may save without a preview. You can still resume from that state. If a slow card cuts the save short, Peel tells you at the next start and recommends a faster SD card.

To start fresh, press **F → Restart game** and confirm with **A**. Press **B** to cancel. Restarting discards unsaved progress without writing a quick state.

**Restore checkpoint**, **Quick Resume** and **START → Load state** in the library use the saved Auto scale mode for this session only. Use the library to load a manual slot from a different mode. Older manual slots without mode information use the current settings. Restoring an automatic mode at 0.75× internal resolution temporarily raises the ceiling to 1×. Only the mode changes. Your saved resolution limits stay in place for the next normal launch.

**Emergency recovery** can pause the game for a few seconds to save before the low-memory cutoff. It works even with Quick Resume off. Each game has a separate checkpoint per Auto scale mode. The five manual slots and Undo stay intact. Peel skips the first minute of play and waits for at least three seconds of sustained memory pressure. In one session, writes are at least 15 minutes apart, with up to three in any 60 minutes. Failed writes count toward both limits. The game continues while Peel finishes writing to storage. If an automatic save failed, stopped halfway or was skipped for lack of memory, the next launch shows the reason and the time of the newest automatic save.

1. Select the same game in the library and press **A**.
2. Check the time of the newest checkpoint. Choose **Restore checkpoint** to resume or **Start normally** to skip it. If Quick Resume is also available, compare the times before choosing.
3. Save in-game as soon as you can. A sudden memory drop, an interrupted write or a full card can prevent a new checkpoint. This feature does not save on sleep or automatically load a state.

The second confirmation replaces the slot or discards unsaved progress. Keep making in-game saves. A state does not roll back files on SD or NAND. It also keeps the **Console model** it was saved with. To use another model, start the game without loading a state. Wait for in-game writes to finish. Load only trusted states made with the same version, game path, updates and settings. The old r20 slots remain separate.

`/data/peel/states/r24u/<key>.ps1`

## Local wireless

Open **F → Display & tools → Local wireless**. Use **Host room** or press **X** to find Peel rooms on the same Wi-Fi. Select a room, then choose **Join room**. For a PC host, enter its IPv4 address and optional port. The default port is 24872.

You can save while connected. To load, undo a load or use **F + L1**, leave the room and wait about six seconds. Keep pauses short during an exchange. To disable wireless across games, press **Y** on the wireless tab while offline and restart the game. Press **A** on the disabled row and relaunch to enable it again.

## Display and media

Open **F → Display & tools**. Adjust the two brightness levels independently for this session. Exiting the game restores the original levels. When there are bars, **Top image position** places the image at the top, center or bottom. **Border** sets the color of the bars: black, gray, navy, cream or orange. Any color other than black makes backlight glow less visible. Put a PNG up to 2 megapixels and 8 MiB at `/data/peel/background.png` to choose **PNG** as well. **Swap screens** shows the touch screen of the game on the upper panel. The RG DS has a touchscreen there, so touch it directly. On the RG DS Plus, touch the same spot on the lower panel. Menus stay in place. These three settings apply to all games as soon as you resume.

In **Media**, enable **Allow recording** for this session and choose **Start recording**. Stop from the same menu. AVI files go to `/data/recordings/`. Press **F + L2** to cycle through PNGs in `/data/peel/camera/`. The next press after the last image turns the camera off. When a game requests a tag, **F + B** cycles through your own BIN files in `/data/peel/amiibo/`.

## CIA

Only your own dumps are supported. Encrypted files cannot be installed. Put the `.cia` in `roms/3ds`, open **Install** and press **A** to review the file. Confirm to install a game, update or DLC. Use only content you have permission to use. Installation stops on a content hash mismatch. DLC requires a matching ticket. Installing updates or DLC can invalidate older save states.

**Remove installed content (0.1.7)** · In the library press **X → L** to reach Manage, then **X** for Installed content. Select the game, update or DLC and check its title ID, version, size and folder on the upper screen. Press **A** to review, then **X** to remove that item. **B** cancels. Removing a game leaves updates and DLC available here, even with an empty library. They can also affect cartridge dumps. Save files, save states and the original CIA stay on the card. Save in-game before changing installed content because old states may fail to load.

**Delete a game file (0.2.11)** · Select a game and open **X → Manage → Game details → Move to Trash**. Check the card, size, folder and file name on the upper screen, then press **X**. Only that file moves, to a hidden `.peel-trash` folder inside `roms/3ds` on the same card. Saves, save states, game settings, cheats, installed updates and DLC stay. Press **Select** in Manage to open Trash, even with an empty library. **A** restores the file to its original folder and never replaces a file that is already there. **X**, then **Y**, deletes it for good. Free space grows only after that. CIA files and installed titles are not handled here.

## Tune one game or the whole library

Press **X** in the library for defaults. Press **Y** inside settings to switch to the selected game. L/R changes pages. Up/Down selects a row and Left/Right or A changes its value. Changes save immediately and game options apply at the next launch. An asterisk marks a game override. **X** on that row restores the global value. **B** returns to the library.

| Page | What to adjust |
| --- | --- |
| General | Internal resolution, top-screen fit, FPS counter, Game Mods, Auto scale and Performance advice |
| Graphics | Graphics API, screen filter, filter strength, screen selection, color correction and Advanced |
| Graphics → Advanced | upscaling, SGSR sharpness, texture sampling, accurate multiplication, bottom resolution |, auto frame skip, 30 FPS pacing, shader compilation and cache limit, shader reuse, faster depth, bottom image reuse, shader log, half-size 3D scenes and particles on GPU |
| Controls | Right stick mode, stick dead zone, microphone, fast-forward limit and tilt button |
| [System](../assets/screenshots/system-en.png) | Interface language, 3DS language, region, console model, emulated CPU clock and menu memory reclamation · **START** opens Software update |
| Manage | Top row for CIA installation, diagnostics and console info. Bottom row for the selected game’s details, cheats and saves |

**Menu navigation** · Open **General** in either menu for Auto scale and Performance advice. During play, you can review the previous session and any suggested change. To run a trial, apply or undo a change, choose **X → General → Performance advice** in the library. In Advanced, tap the page number or scroll past either end of the list. **L2/R2** also change pages in both menus, and **SELECT** goes to the next page in the library. **B** returns to the Advanced row. **X** resets the selected row in both menus.

**Restart marks** · In the pause menu a round arrow marks the rows that need a restart. It turns orange once you change the row, and **Y Restart (number of changes)** appears below. It asks first, because progress not saved in the game is lost, then starts the game again. A dimmed row has no effect with your other settings. Select it to see why. You can still change its value.

**Shortcut list** · During play press **F**, then **SELECT** twice. The upper screen lists every shortcut.

**Right stick (0.2.5)**

RG DS Plus automatically ignores the built-in pad’s unused right-stick axes. To use a supported external controller, connect it before starting the game. Peel keeps your saved stick mode.

To disable the right stick for one game, open **X → Controls → Right stick**, press **Y** to select **This game**, and choose **Off**. Relaunch the game. Direct touch still works. On the original RG DS, an existing right-stick swap pauses while this setting is off. The D-pad works normally until you turn the right stick back on.

**In-game keyboard (0.1.9)** · When a game requests the 3DS system keyboard, it opens on the lower screen. Tap a key or move with the D-pad and press **A**. **B** undoes one keystroke and **START** confirms. On the English and accented layouts, tap **Shift** or press **X** once for the next capital. Press twice within 350 ms for Caps Lock. A padlock appears on Shift. Press again to unlock. **SELECT** cancels when the game offers Cancel. Tap the globe or press **Y** to open the language list. Tap an entry or use Up/Down and **A**. Press **B** to close the list without editing. Peel remembers your language across games. Use **!?#** for symbols and **ABC** to return to the previous layout. Numeric prompts open a keypad. Games with their own keyboards keep using them. Text is visible while typing, so avoid entering real passwords.

- **简 / 繁** — Type pinyin without tones, using **v** for ü. Tap a character or select it with the D-pad and A. **L/R** changes pages. **X** or Space accepts the first candidate on the current page. For 你好 enter ni, pick 你, then enter hao and pick 好. The offline dictionary offers one character at a time. Choose each syllable separately if a longer reading splits differently than expected.
- **かな / カナ** — Type romaji. **X** toggles hiragana and katakana for the current reading. For example, pi-ru becomes ピール in katakana. Use **Set** to keep the current text before changing scripts. Enter n' to separate ん from a following vowel. Kanji conversion and predictive suggestions are unavailable.

**Button mapping and names (0.2.0)**

Highlight a game and open **X → Controls**. Highlight **Button mapping** and press **Y** to choose the scope before opening it with **A**. **Swap stick / pad** gives the D-pad eight-way movement at full strength. The left stick takes over D-pad actions. Menu buttons and F shortcuts keep their physical assignments.

**D-pad camera control (0.2.11)** · In **This game**, choose **Button mapping → D-pad → C-Stick** and press **START**. Leave **Left stick** on **Circle Pad** to move while using the D-pad for eight-way camera control. This also works on RG DS Plus with no right stick. The D-pad takes over the C-Stick axes and stops sending normal D-pad presses. Direct touch still works. Choose **D-pad** again to restore normal input.

**Trigger + A/B/X/Y camera control (0.2.11)** · Made for first-person games where you move and turn at the same time. In **This game**, choose **Button mapping → L2** (or **R2**) **→ ABXY → C-Stick** and press **START**. While you hold that trigger, **X** moves the C-Stick up, **B** down, **Y** left and **A** right; press two for a diagonal. Let go of the trigger and the buttons are normal again. The chosen trigger no longer works as ZL or ZR in that game. The trigger chosen as **Tilt button** tilts first. To have both, use one trigger for tilt and the other for the camera.

In **This game**, choose **Copy from game** to preview another layout. **X** resets one assignment. **Reset all** restores inheritance from global controls. **START** applies changes and **B** cancels. After editing during play, release the buttons and center the stick. To give the tilt trigger another job, change **Tilt button** or turn it off.

Press **F → Down → Rename game** to enter up to 56 characters. Restore the original name from the same screen. Files and saves stay in place.

**Tilt button** · Select a game, open **X → Controls**, press **Y** to switch to this game and set **Tilt button** to **R2** or **L2**. Up to 0.2.10 only R2 is available and the setting is called **R2 tilt**. From 0.1.10, changes in the pause menu take effect when you resume. If you held that button in the menu, release it first. On 0.1.9, exit and relaunch the game. Hold the chosen button and move the left stick to tilt. Push farther for a steeper angle. While held, the stick stops moving your character. Release it to return to level. R2 replaces ZR, L2 replaces ZL, and the option is off by default. For fast-forward, hold **F** first and then press **R2**.

**Stick dead zone (0.2.5)** · In **X → Controls**, the default 15% filters small movements on each axis after calibration. If a game drifts, raise the setting for that game and relaunch. Set 0% for unfiltered analog movement. The calibration screen still shows the unfiltered values.

**Left stick** · Open **X → Controls → SELECT** in the library. Release the stick, press A and slowly trace the full outer edge. Release and press A to save. Reopen to check the corrected percentages. X then A resets calibration.

**Console name and Play Coins (0.2.11)** · Open **X → Manage → Console info**. Press **A** on Console name to type up to 10 characters, or **X** to go back to AZAHAR. On Play Coins, Left and Right change the count by 10 and **A** lets you type a number from 0 to 300. Both apply to every game from the next launch. Start any game once before the first change. A name already stored in a game save stays as it is, and a resumed game shows the new name after a normal start.

**Homebrew sound** · Open **X → Controls → START**, switch to **Device & diagnostics** with L if needed, then choose **Install OpenDSP** and confirm. Peel adds missing files under `sdmc:/3ds/` and keeps existing ones. Restart the homebrew.

**Reclaim menu memory** is on by default for RG DS Plus on BananaOS 0.7.0. Peel also supports stock BananaOS 0.8.0 and, since 0.3.1, 0.8.1. From BananaOS 0.8.3 on, the system menu gives this memory back by itself and Peel leaves it alone. On the earlier versions, at game launch a helper briefly pauses the stock home menu to return unused memory. If the home menu stalls, disable this in **X → System**. The setting also supports per-game overrides. The last attempt is logged in `peel/menu-trim.log`. The amount reclaimed varies.

With run diagnostics enabled, v0.2.6 records the menu memory request status in `menu_trim`. When the memory guard stops a session, `memory_at_guard` reports the available RAM and free swap in KiB.

The library and pause menu use five cues for movement, selection, saving, unavailable actions and going back. BananaOS controls the sound preference.

- **Start at 1×.** Internal resolution ranges from 0.75× to 2× in 0.25× steps. Try 0.75× if rendering is slow. For a sharper picture, try 1× with SGSR before increasing resolution. SGSR filters the finished image.
- **Top screen fit.** Choose Keep aspect, Stretch, Crop sides, Half-way or 16:10. When you press **F + L3**, the new mode briefly appears at the top of the upper screen. The two controls on the lower library screen adjust the selected game directly.
- **4:3 Vert+ (test)** is under **Graphics → Advanced** and works with OpenGL and Vulkan. Choose a game, select its settings and restart it after changing the mode. **Off** (default) uses your saved screen fit. **Auto** expands the top view for detected 3D scenes and returns to 5:3 after sustained 2D scenes. **On** keeps the panel filled. Disable widescreen cheats first. Scenes can stutter once more the first time, as their shaders are made again for this view. If objects disappear at the edges or text looks stretched, use Off. Bottom resolution and Auto scale work independently.
- **Motion.** Auto frame skip starts on. It can help a slow game keep up by showing fewer distinct frames. Leave 30 FPS pacing on Auto initially.
- **Language.** Press **X → L → L → Interface language**. Follow BananaOS or select English, 한국어, 简体中文 or 繁體中文. The library changes immediately and the pause menu follows on the next launch. This is app-wide. **3DS language** separately offers 12 console languages for games that support them.

**If the top screen goes black**, exit the game and choose **X → Manage → Device & diagnostics → Reconnect both displays** in the library. Both panels briefly go dark before the library reopens. The Pause and General tabs preview each fit. On 640 × 480 panels, Peel now scales the image inside a fixed output. Recovery on the original RG DS still needs confirmation. On RG DS and RG DS Plus, Peel restarts both panels when display interrupts surge and slow the game down. The screens go dark for about three seconds, then the game continues. This happens up to three times per launch.

**Screen off when idle** · After 5 minutes without a button, stick or touch, only the screens go off. The game keeps running and this is not sleep. The first press or touch turns the screens back on and does nothing else. Change the time (1 to 30 minutes) or turn it off in **X → System → Screen off when idle**. The library follows the same setting.

## Mii and presentation settings in 0.3.2

Open **System → Mii** in the library and press A. Choose a Mii for all games or use the per-game settings to pick a different one. **Auto (saved Mii)** uses the first valid Mii saved on the console. Without one it uses the built-in Mii. You can rename the built-in Mii, select a specific profile or use **Ask each time**. The selection applies to games that call the emulated Mii selector. Some games read the console's Mii list directly. When that list is missing or completely empty, Peel adds its built-in Mii as a game starts. It never changes a list that has anything in it. Mii Maker always starts without this step.

### Mii setup

Peel does not include Mii Maker or console system files. Use your own legally obtained files.

| Purpose | File | Where to put it |
|---|---|---|
| Display Mii faces | One unencrypted CFA `.app` with an intact RomFS and Title ID `0004009B00010202` | `peel/mii/` on SD2 |
| Create or edit Miis | Decrypted `MiiMaker.cxi` | `roms/3ds/` on either card |

1. Copy the files you need, then open Peel. The face file can have any name, such as `00000000.app`. Keep only one `.app` in the folder.
2. In the library, press **X** to open global settings. Go to **System → Mii → Import system files**, select **Mii face data** and press **X**.
3. Check for **Installed**. Peel checks the Title ID and file integrity, skips identical copies and leaves conflicting files untouched. Once installed, you can remove the source `.app`.
4. To create or edit a Mii, keep the CXI on the card and choose **System → Mii → Mii Maker**. Save your Mii and return to the library.

**ZIP option.** Place `system.zip` in `peel/mii/` on SD2 and select **System archive** in step 2. Include the face `.app` in the ZIP. Country data, shared fonts and the word list are optional. If both cards have a copy, Peel checks SD2 first for a single `.app` and `/data/peel/mii/` first for `system.zip`.

### Mii profiles and console location

The Mii list reads the shared database and also checks `/data/peel/mii/CFL_DB.dat` and SD2 `peel/mii/CFL_DB.dat` for additional profiles. The shared version takes priority for the same ID.

To change the console location, open **Country and region** after the first game launch. Pick a country, use its suggested subregion or enter a valid local ID (0 for none), then choose **Save location**. This affects all games, independently of game region and language. Peel keeps the initial configuration as `config.before-location`. Start a fresh session after changes.

### Presentation settings

- **Controls** lets you assign or disable L3 and R3 where available. The tilt setting takes priority over the selected button assignment. F + L3 still cycles screen fit.
- **Graphics → Advanced → Screen scaling** changes how the completed image fits the display. Nearest preserves hard edges. Default keeps the previous behavior. Texture sampling and LCD effects remain separate.
- **Low latency** shortens the audio queue. Frequent underruns temporarily restore the usual buffer. Leave it off for the original target.

## Per-game shared fonts

Thanks to [XJChan](https://github.com/ievy3/Peel/pull/20) for the original patch.

Leave **Shared font** on **Default** unless a translation requires a particular 3DS system font. Games with their own fonts may ignore this option.

1. Put your 3DS shared font dumps in `/data/peel/save/Azahar/sysdata/fonts/` with distinct filenames ending in `.bin`. Each needs the 0x80-byte APT header and an uncompressed CFNT or CFNU font. Renaming a TTF or OTF file will not work.
2. Select a game, open **X → System → Y (This game) → Shared font**, and use Left/Right or the touch arrows. The selection is saved for this game only. Press **X** on this row to restore **Default**.
3. Start without loading a save state. A state can retain the previous font. Regular in-game saves still work.

The top screen shows the active folder. If `/data/3ds-dev/save/` exists, Peel uses that save root. An existing `Azahar/sysdata/shared_font.bin` can also be selected. No user fonts are bundled or copied automatically. A failed selection keeps the previous choice. If the selected file is missing or invalid at launch, Peel uses the NAND or built-in font.

## Graphics and mod profiles

**Preview a profile.** Select a game and open **X → Manage → Y**, or press **Select** on Game mods. Up and Down preview a folder, **L/R** changes pages, **A** applies the choice and **B** cancels. The list check marks the saved profile. The top checks only show which files exist. Put any required `exheader.bin` directly in the named profile folder. Peel checks the header at launch. For Legacy, keep the files directly in the title folder. Press **X** on the Game mods row to disable mods without deleting files.

**3DS language.** Check the next launch language and region in System. When a per-game setting takes priority, press **Y** from the global row, then **X** to clear just that override. Fully close and relaunch the game. Its own language preference may take priority.

Press **X → Graphics → Advanced** in the library or **F → X** in a game. Highlight an option in the library to read its description on the upper screen. During play, press **Select** to show the same help. Press it again for the shortcuts and once more for the game. **Select** keeps working while a restart is waiting.

Both menus use the same files. If the mod row shows a dash, try it in the pause menu where the title ID may be available. Bottom resolution is shared across games. In OpenGL a higher per-game Bottom minimum takes priority when Auto scale is active. **Game Mods** selects one profile per title.

- **Bottom Resolution** follows the main scale by default. Select 0.75× for 240×180 on a 320×240 lower screen. Shared or unidentified render targets can keep the main scale. **Reuse Bottom** skips compositing an unchanged lower layer when the two screens do not overlap.
- **Reuse shaders** and **Faster depth** (Vertex shader dedup and Vertex W depth up to 0.3.6) are on by default. Changing them can start a separate cache. If depth ordering looks wrong, try turning off Faster depth. In the library, accurate multiplication defaults to off and the driver cache limit to 2 GB.
- **Game Mods** defaults to Off. Select **Legacy** for the previous Azahar search order. For a named profile, place your own files under `peel/save/Azahar/load/mods/<TITLE_ID>/peel/<name>/` on the first card. Use the 16-digit ID on the menu. An existing `3ds-dev/save/` can replace `peel/save/`. A profile accepts `romfs/`, `romfs_ext/` and at most one `code.ips` or `code.bps` at its root or in `exefs/`. Profiles with conflicting code patches are hidden. If a patch prevents startup, close Peel and write `.off` on one line in `peel/.active` under that title ID.
- **Half-size 3D scenes** (Half-scale targets up to 0.3.6) is off by default starting in 0.1.7. It can reduce GPU work by drawing some 3D scenes at a smaller size before display. Luigi's Mansion 2 (Dark Moon) draws its 3D scene at twice the width and overloads the GPU, so starting in 0.2.11 this one game has it on as its game default. Choose Off for the game to override it. Turn it off if text or fine details look blurry. Relaunch the game after a change. For a single game, highlight **Half-size 3D scenes** in the library, press **Y**, then use left or right to choose Global, On or Off. **X** restores inheritance. In **F → X** during play this row edits only the current game. **X** restores the global value. Relaunch to apply.
- **Graphics API** is at the top of **Graphics**. OpenGL is the default. Press **Y** first to change just one game. Selecting Vulkan opens a short notice in the library or pause menu. Confirm and relaunch. It may be faster or slower depending on the game. If you have a problem, switch back to OpenGL. Recording requires OpenGL.
- **Vulkan startup.** Peel includes the Arm driver for BananaOS 0.8.0 and 0.8.1. On BananaOS 0.8.3 and later it runs with the GPU module that comes with the system. After a kernel update, an installed EasyPSP driver can also work if it matches. If no driver matches or no picture appears, Peel shows a notice and starts on OpenGL. Select Vulkan again to retry. Both renderers support save states. New scenes can stutter while shaders are built.
- **Vulkan driver** has two choices under **Graphics → Advanced**. **Arm** is the default. **MaliSX2 (test)** is an open driver that Peel changed for this GPU. Some games run faster or stop less at new scenes with it, others run slower, so choose it per game: press **Y** first, then relaunch. Monster Hunter 4 Ultimate and Pokémon Ultra Moon start with MaliSX2 when you choose Vulkan. It uses more memory. If no picture appears, Peel starts on OpenGL that time and on Arm's driver from then on, until you change the setting. The first launch with the other driver builds its shaders again.
- **Vulkan borders** use a spare hardware layer for a color or PNG. The border follows screen swaps. If there are too few layers, the bars stay black.
- **Screen filter** works on both renderers. Choose LCD Soft for fine lines, LCD Classic for a grid or LCD RGB for colored stripes. Set **Filter strength** to 25%, 50%, 75% or 100%. **Color correction** works even with the filter off. Use **Apply to** to select the top, bottom or both. Both effects follow the selected game screen when swapped. Relaunch after changes.
- **Shader Log** writes `peel-gles.log` in the save root on normal exit. First visits can stall even with the new options. In the library, Skip draws may shorten waits but some objects can appear late.

## Cheats

Select a game and open **X → Manage → Cheats** or **F → Up → Cheats**. **L/R** switches between **My cheats**, your own Gateway codes, and **Built-in**, a list derived from the community database Sharkive. Changes apply on the next launch.

- Every built-in cheat is **off** and **Unverified** until you turn it on. Press **A** on a row. The first time, Peel shows a notice and asks for a second **A**. Cheats are not guaranteed to work and can affect saves and progress, so back up your save first.
- The top screen shows the cheat's status, category, version hint and its 8-character **ID**. A red `!` means the cheat needs a game update or was made for another game version. Peel never blocks a cheat for this.
- **X** searches cheat names, **SELECT** steps through categories, **Y** twice turns off all built-in cheats of the game and **START** turns the whole Built-in list off or on for every game. Your own cheats are never changed by these keys.
- Peel writes enabled built-in cheats into the game's cheat file as a block marked `*peel-db` and leaves your own codes as they are. After a crash, the launch recovery choices start the game without built-in cheats.
- If **Cheat file needs attention** appears and a file named `<TITLE_ID>.txt.peel-new` sits next to the cheat file (or `<TITLE_ID>.state.peel-new` in `/data/peel/cheats`), a write was interrupted. With the game stopped, keep the copy you want under the normal name, delete the other and reopen Cheats.

To report a cheat, open a [cheat issue](https://github.com/ievy3/Peel/issues/new/choose) with the Title ID, the cheat ID, the built-in DB version shown at the bottom of the Built-in tab and the Update value from Game details. Please don't write game names or post game screenshots. Details: [Library tools](../test-device/LIBRARY-TOOLS.md#cheats).

## Saves, troubleshooting and removal

Paths below are relative to the first card’s data partition.

**Run diagnostics.** Under **X → System**, switch off **Run diagnostics** before starting a game to disable extra sampling and the interruption prompt. Basic launch and exit logs remain. With sampling on, the JSON can include up to ten recent speed, temperature and memory readings per log, speed before and during fast-forward, and stick readings before calibration, after calibration and after mapping. Version 0.2.5 records the dead zone and effective right-stick mode, plus up to eight directions per stick, including diagonals. It keeps one example per direction without storing the sequence of button presses or touch coordinates. These are measurements at the frontend boundary. They cannot tell how a particular game interprets the input.

If Peel can match a reported crash address to a known executable module, the report includes its name and relative offset. It omits absolute addresses. An encryption warning means the loader reported encryption. A header flag alone cannot prove that the entire file is encrypted.

**After an unexpected shutdown** · In Manage, open Diagnostics and choose **Export & GitHub QR**. The report is in `/data/peel/diagnostics/*.json`. On the next game launch Peel retains the last available interrupted log separately. The report includes counters under `logs.interrupted` when available. If Peel finds an interrupted session at startup, it can offer a report once. Press **A** to save locally or **B** to skip. A forced reboot can still lose the latest samples. Review the JSON and attach it yourself if needed. The QR code opens a draft.

| Symptom or task | Where to look |
| --- | --- |
| Missing saves | Back up `peel/save/` and `peel/system/`. If `3ds-dev/save/` or `3ds-dev/system/` already exists, the launcher uses that legacy folder for the corresponding data. |
| A setting changed or a favorite vanished | Check `peel/settings.conf`, `peel/games/` and `peel/library.conf`. Profiles and favorites use the card slot and relative path. Moving or renaming a file changes its identity. |
| Empty list | Return to the All tab, clear the filter with B, check the folder and extension, then reopen Peel to rescan. |
| A game closes unexpectedly | Check `peel/standalone.log` for the launch path, `peel/last.log` for runtime messages and `peel/guard.log` for low-memory exits. Recent records launch attempts, including failures. |

**Memory on stock BananaOS.** The library releases its memory before starting a game. The launcher also has the BananaOS menu return memory it has freed but still holds. The launcher monitors available memory and can stop the game to protect the system. Stock BananaOS 0.7.0 on RG DS Plus [disables swap and zram](https://github.com/Bananalinux/BananaLinux/blob/v0.7.0/buildroot/board/rgds/linux-banana.fragment#L177-L180). Stock [0.8.0 also disables swap](https://github.com/Bananalinux/BananaLinux/blob/v0.8.0/buildroot/board/rgds/linux-banana.fragment#L204). Installing Peel leaves that unchanged. Memory-intensive games may close during longer sessions. Save frequently.

**Uninstall.** Remove only `store/apps/peel3ds/`, `store/tiles/Peel 3DS.sh`, `store/tiles/media/box/Peel 3DS.png`, `store/tiles/media/label/Peel 3DS.png`. Keep `peel/` and `3ds-dev/` to preserve your data.
