# Library tools · 0.2.6 development

## New controls in the development build

- **Top screen fit → 16:10** uses the full width, stretches the top image slightly vertically and keeps both sides visible. The lower screen keeps its original layout. Cycle fits with **F + L3** in game. Choose **Keep aspect** to restore the original proportions. Existing settings are preserved.
- **X → Manage → Y → X** opens the per-game 3GX picker. Put a trusted plugin in `Azahar/sdmc/luma/plugins/<TITLE_ID>/` under the active save root. Select a file with **A** or choose **Off** (default). The picker leaves regular mod profiles alone. Both r30 cores support selection and report load failures. See the [device checks](r30/README.md#device-checks-on-2026-12-17). Restart the game after changing the selection. A loaded save state can keep its own plugin active until a restart.
- **Game details → X** shows time played, sessions, last measured speed and FPS, game file size and total state slot size. Missing measurements appear as a dash. Performance Advice pauses recommendations after two consecutive tracked launch failures. Finish a normal play session to resume.
- **Launch recovery** can compare the current settings with those from the last normal play session. If available, select the previous settings, then press **A** and **X** to try them once. After a successful trial, **A** then **X** saves the changes for that game. **B** keeps the original settings. Recovery never re-enables a different 3GX file. A card read error identifies the card and the failed check. A readable header alone cannot confirm the entire file is valid.
- **Save manager → X** opens the backup list for the selected save or slot. Browse with Left and Right, and switch cards with **X**. Export copies to SD2 under `roms/peel-backups/`. Import a copy to SD1 before restoring it. Highlight the desired operation and press **A** twice. Restoring preserves the current save first.
- **Auto backup on quit** is off by default. Enable it separately for each title under its in-game save on SD1. Peel keeps up to three verified automatic copies of changed SD save data. Manual backups, pre-restore copies and state slots are separate. NAND and extdata are excluded.

## Library shortcuts

Open **X → Manage** from the library for the six management cards. Use L/R to switch settings tabs, or touch the tab name. **X → Controls → START** still opens the selected title’s tools. With a selected game, **F → Up** or the Tools button on its Play card opens the same view. L and R change pages. With an empty list press F for device tools. Use B to cancel a confirmation. No new menu is added to the game core.

For developer credits and license information, open **X → System → Select**. Press B to return to the same settings row.

## Installed content

Open **X → Manage → X** even if no games are visible. The list comes from the core's title database. Check the selected title ID, type, size and version, press A to review, then X to remove just that title. B cancels. Removing the base game leaves updates and DLC available here. Original packages, saves and states stay on the card. Save in-game before changing content as prior states may become incompatible.

## Game details

The top screen shows the file size, format, Title ID, region flags and installed versions where readable. An em dash means information is unavailable. The compatibility preset stores 1×, fixed scale, SGSR off, shader wait and game-controlled texture sampling for that entry. Confirm twice with A. Undo restores the old values except where a later edit has changed them. The preset leaves accurate multiplication unchanged.

The new right-stick default is C-Stick. Existing saved settings still take precedence. Change the default in Controls, or change the stick pointer for this game under Tools. The touchscreen remains usable.

## Temperature and fast-forward

- During play, open the pause menu with **F** and press **SELECT → Info**. CPU and GPU temperatures appear below the game title even with the FPS counter off. Each reading refreshes once per second. A dash indicates an unavailable sensor. Press SELECT again to return to the scene.
- The counter uses the upper-left margin of the top LCD in Aspect and Half modes. Stretch and Crop fill the LCD, so the counter overlays the top-left corner of the picture. Displays that reject the extended margin also use the in-picture position.
- In **Quick settings → FPS counter**, choose **FPS + °C**. The display shows emulation calls per second, speed as a percentage and the CPU temperature in blue and GPU temperature in green. The upper left of the top screen shows a single line such as `60 100% CPU 54°C GPU 51°C`. Temperatures refresh once a second while visible. If a sensor is unavailable only that reading is omitted. F + Y hides and restores the overlay during play.
- In **Controls → Fast-forward limit**, choose 1.5×, 2× (default), 3×, 4× or Unlimited. F + R2 toggles fast-forward. You can also change the limit during play from the Controls tab. The setting is a ceiling. A 2× limit targets up to 120 emulation calls per second on the 60 Hz core. Game rendering and panel refresh are separate. Actual speed varies with load.
- The frontend now reports fast-forward to the core, paces every emulation call including duplicate frames, and resets audio on return to normal speed. Loading a state returns to normal speed. Local diagnostic JSON includes recent fast-forward counters for the cap, calls, duplicate frames and audio samples. A real-game fix for issue #3 still needs confirmation on a standard RG DS.

## Cheats

Select a game with a readable Title ID and open **X → Manage → Cheats** or **F → Up → Cheats**.

### Enter a code on the handheld

1. Press **X** to add a cheat. The default name is Code plus a number. Use **Y** to change the name using letters, digits, spaces, dashes or underscores. Return with **Y** or **START**.
2. Use the touchscreen or D-pad and A to enter hexadecimal digits. Spaces and new lines are automatic. Each line contains two groups of eight digits. L and R move the cursor and X deletes the preceding digit. Enter up to 128 lines.
3. Press **START** to review complete lines, then **A** to save. B returns to editing. B from the editor asks before discarding a draft. New cheats are saved disabled. Select the entry and press **A** to enable it on the next launch.
4. Use codes intended for the installed version. Back up saves before testing. Format checks cannot establish that a code is safe.

### Import a file

1. Open **F → Up → Cheats**. The empty view shows the exact path for this title. No cheat database is bundled.
2. With the game stopped, put your own Citra-compatible Gateway TXT file in the folder shown. The default is `/data/peel/save/Azahar/cheats/<TITLE_ID>.txt`. Legacy profiles use `/data/3ds-dev/save/Azahar/cheats/`. Use the 16-digit uppercase hexadecimal Title ID. Two copies of a game with the same ID share this file.
3. Reopen Cheats. Move with Up/Down, change pages with L/R or Left/Right, and press A or tap a code to toggle it. Press Y twice to disable all. B cancels a pending reset. Changes are saved immediately and apply on the next game launch.
4. Back up your game saves and the original TXT file. Only use codes you trust for the correct game version. The core can activate existing enabled entries even before you first open the menu. The editor checks file structure, not the effect of the codes.

The editor accepts UTF-8 without a byte order mark, named sections in square brackets, asterisk comments and pairs of eight hexadecimal digits separated by one space. It handles up to 4,096 sections and 1 MiB per file. It preserves comments, code text and line endings when it updates activation markers. Externally changed files must be reopened. Extended CTRPF instructions and arbitrary Action Replay dialects have not been certified.

## Achievement sets

Not in a release. The row only matters with a test build whose cores can judge achievements, see [ach/README.md](ach/README.md).

Select a game with a readable Title ID and open **F → Up**. On **Game details** choose **Achievement set** and press **A** twice. Peel then asks `https://ievy3.github.io/Peel-3DS-Achievements/` for its list of sets and, when this game has one that is newer than the installed one, for that single file. It needs Wi-Fi. Nothing is fetched at any other time: not when the library opens, not in the background and never from a running game.

The line under the rows says what happened:

- **Installed** with the revision and the number of achievements. The set's own title appears below. It is used from the next launch of the game.
- **Already up to date** when the installed revision is the same or newer. Nothing is written.
- **No set for this game on the site yet.**
- **No connection or the download failed.**
- **The file from the site was rejected** when a size, a SHA-256, the format or the Title ID inside the file is not what the list promised.

After anything but **Installed** the set on the card is exactly what it was before. A new set is written beside the old one and takes its place in one rename, as `/data/peel/achievements/sets/<TITLE_ID>.json`. Requests use HTTPS with certificate checks, carry no query and nothing about the game list, the player or the device beyond what any HTTPS request shows a server. Both answers are limited to 1 MiB. The file address is made from the Title ID, never from text in the list.

`update.py` does the work (`ach-set <TITLE_ID>`), because `manage.py` is the offline worker and has no network code. Its answers are `set installed <revision> <count> <title>`, `set current <revision>`, `set none`, or `error` with `network`, `invalid`, `storage` or `space`.

## Saves

For recovery after an accidental load, open **F → Load state** in game and press Left from slot 1. Choose **Undo** and confirm twice. See [Undo a manual load](state/README.md#undo-a-manual-load) for limits.

Choose the in-game save or slots 1–5 using Left and Right. Highlight Back up, Restore latest backup or Back up and delete, then press A twice. The backup includes the external slot preview if present. The in-game save option covers this base title's Azahar SD data directory including its metadata. NAND, extdata, DLC and game content are outside that scope. The option is hidden for unsupported IDs.

Backups go to `/data/peel/vault/` on card 1. The latest pointer selects the most recent explicit backup or pre-deletion backup. Restoring verifies SHA-256 digests and preserves the displaced version as a separate timestamped archive. Older archives remain on disk and consume space. Keep another copy off the card. Do not power off during a write. Checksums do not establish file origin. Only use your own local backups.

## Reporting a problem

1. After a problem, return to Peel before starting another title. Go to **X → Controls → START → L** with a title selected. The device page shows live CPU and GPU sensor readings, clocks, cooling state, available RAM and storage, battery and the date of the last memory guard log. It refreshes while the library is open.
2. Choose **Export & GitHub QR**. The device saves a JSON summary and a text link in `/data/peel/diagnostics/`. The QR code is generated locally. It contains a link to the issue editor for ievy3/Peel-3DS. Opening the link shares the URL with GitHub. Nothing is posted automatically.
3. Scan the upper screen with a phone, or open the link from the text file. Sign in to GitHub if required. Add a descriptive title, game, exact steps and expected behavior. Review the report before submitting it publicly. The app never asks for a token or attaches local files.
4. The issue body includes a compact JSON block with the latest diagnosis, the number of frame gaps of at least 100 ms, audio recoveries and milliseconds of dropped or stretched audio. Missing counters are omitted. The QR and the saved text link open the same draft. The full JSON stays on the device.
5. The link includes app version, supported board and OS version if available, last exit status and available peak RSS and latest state-operation memory readings. The link also shows the most recent fast-forward limit, last reported time and longest core frame when available. The local JSON records up to 12 recent fast-forward sessions and the sources and results of recent state loads. A memory guard stop, failed state restore, frontend fatal error and nonzero exit have distinct labels. A missing stop marker can indicate an incomplete log. A game may stop responding while its core continues to deliver frames. Game names, paths and raw log lines are excluded. An incomplete exit is not evidence of a particular crash cause.
6. If a panel is missing, choose **Reconnect both displays** and confirm. The picker restarts and reopens both panels. The picker also retries opening the display twice on a failed initial connection. These steps cannot fix every panel fault.

**Auto diagnosis** and **Export & GitHub QR** use the same playback checks. The game card shows the selected game's baseline. The export describes the most recent run, which can be a different game or a temporary trial. For a valid baseline, play at normal speed and fixed resolution for at least 60 seconds, then exit from the F menu.

- A frame gap counts when at least 100 ms elapse between new frames on the top screen. The JSON records the exact count in `logs.runtime.diagnosis.holds_100ms`. The older `playback_totals.hitches` counter measures missed refreshes (about 50 ms on a 60 Hz panel) and is retained for analysis only.
- Two or more audio recoveries or at least 100 ms of dropped audio flag an audio interruption. Audio stretching alone does not.
- Exit failures take priority. A clean log without the shared diagnosis, including an older log, shows **Some readings unavailable**.

The QR encoder is Project Nayuki's QR Code generator library 1.8.0 (MIT, license included in `vendor/qrcodegen.py`). The build uses the packaged source offline.

## CIA integration

If the installer reports encryption, the message identifies which check blocked installation. **TMD** means the CIA metadata marks an included item as encrypted. **NCCH** means a header inside the package indicates encryption. The list checks the metadata first. Open **Review** to check the internal headers as well. Either flag blocks installation even if another tool reports the file as decrypted.

Only your own dumps are supported. Encrypted files cannot be installed. Use the **Install** tab on the game list or **X → Manage → CIA installer**. The library reads .cia packages in roms/3ds on either card. Only the installer lists the original packages. Game, update and DLC labels come from the package metadata. The review checks the package against the currently installed version. A matching version does not establish that all optional DLC was installed. Press A for a review of the title, content type, version, size and available space. A package is never passed directly to the emulator. Encrypted, invalid and unsupported packages are blocked. Confirm only packages you are authorized to use. Updates and DLC can make earlier save states incompatible. Make an in-game save and a backup first.

The bundled `runtime/peel-cia` helper checks content hashes during installation. Unsupported encryption, a mismatched hash or a missing or mismatched DLC ticket stops installation. Peel cannot tell who created a dump. These checks do not prove ownership or authenticate the publisher. The original file stays on the card. After success the library rescans installed base games. Updates and DLC have no launch entry. See the [installer API](r25.2/API.md).

## Tests

From the repository run `python3 -B test-device/test-manage.py`, `python3 -B test-device/test-update.py`, `bash test-device/play-card/test-launch.sh` and the sanitizer suite in play-card/README.md. The install protocol test uses a stub and synthetic metadata. The achievement set tests in `test-update.py` answer from a made-up site and open no connection. Use disposable data for hardware verification.

Run `python3 -B test-device/r25.2/test-install.py /path/to/store/apps/peel3ds` on ARM64. Set `QEMU=1` on a Linux cross-build host with qemu-user. The test uses temporary data and synthetic packages only.

## Left stick calibration

From the library press **X → Controls → SELECT**, or choose **Calibrate left stick** under **Device & diagnostics**. Release the stick, press A, then move it slowly around the full outer edge. The four bars track the furthest raw travel in each direction. Reach at least 60% on each side and release the stick to enable Save. Finish the full circle even if Save becomes available sooner.

Press A to save or B to discard the measurement. Reopen to preview the corrected X and Y percentages. Press X then A to restore the original ranges. The setting lives in `/data/peel/stick.conf` and applies to the built-in left stick on the next game launch. The right stick, external pads and dead zone settings are independent.

When several controllers are connected, Peel keeps the two axes of each stick together. For each stick it uses the controller with the largest movement on either axis. The built-in pad wins ties. With run diagnostics enabled, the report includes the number of left-stick sources and whether built-in calibration was loaded.

## Homebrew audio

In **Device & diagnostics**, select **Install OpenDSP** and confirm with A. Restart the homebrew. This offline operation uses [OpenDSP v1.3.1](https://github.com/Cellenseres/OpenDSP/tree/v1.3.1). It supplies `sdmc:/3ds/dspfirm.cdc` for libctru and `sdmc:/3ds/opendsp.cdc` for ports that look there. Both contain the same firmware. Existing files are preserved, including empty placeholders. If a port still has no sound, check its own audio requirements.

The virtual SD folder is `/data/peel/save/Azahar/sdmc/3ds/` or `/data/3ds-dev/save/Azahar/sdmc/3ds/` when the legacy save directory exists.
