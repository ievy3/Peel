<p align="center"><strong>English</strong> · <a href="README.ko.md">한국어</a> · <a href="README.zh-CN.md">简体中文</a></p>

<p align="center">
  <a href="assets/logo.png"><img src="assets/logo.png" width="180" height="180" alt="Peel 3DS lettering inside a peeled orange"></a>
</p>

<h1 align="center">Peel 3DS</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/current-release.svg" alt="Current release"></a>
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="https://img.shields.io/github/downloads/ievy3/Peel-3DS/total?label=GitHub%20Downloads&amp;color=176da3&amp;cacheSeconds=3600" alt="Total GitHub release asset downloads"></a>
</p>

<p align="center">A standalone, dual-screen Nintendo 3DS emulator with a core and graphics driver tuned for the RG DS Plus.</p>

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/tag/v0.2.0"><strong>v0.2.0 · Pre-release</strong></a> · BananaOS 0.7.0</p>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases/download/v0.2.0/Peel-3DS-v0.2.0-BananaOS-aarch64.zip"><strong>Download ZIP · AArch64 · 33.1 MiB</strong></a> · <a href="#install-on-bananaos-070">Install</a> · <a href="THIRD_PARTY.md">Credits and sources</a>
</p>

<p align="center">
  <a href="assets/screenshots/v0.1.8/library-top-en.png"><img src="assets/screenshots/v0.1.8/library-top-en.png" width="48%" alt="Eight fictional games in the Peel 3DS library with Skybound selected"></a>
  <a href="assets/screenshots/v0.1.8/fit-top-en.png"><img src="assets/screenshots/v0.1.8/fit-top-en.png" width="48%" alt="Top screen fit preview with the original aspect ratio and bars above and below"></a>
  <br>
  <a href="assets/screenshots/v0.1.8/library-bottom-en.png"><img src="assets/screenshots/v0.1.8/library-bottom-en.png" width="48%" alt="Touch controls for Skybound with Play, resolution and screen fit options"></a>
  <a href="assets/screenshots/v0.1.8/fit-bottom-en.png"><img src="assets/screenshots/v0.1.8/fit-bottom-en.png" width="48%" alt="Quick settings with Top screen fit set to Keep aspect"></a>
</p>

<p align="center"><sub>Peel 3DS v0.1.8 · Game library (left) and Quick settings (right). The eight fictional games use AI-generated icons. No games are included.</sub></p>

## New in v0.2.0

- **Make the controls fit each game.** Open **X → Controls → Button mapping**. Highlight the row and press **Y** to choose **This game** or **All games**. Swap the D-pad and left stick, reassign buttons or copy a layout. Press **START** to apply or **B** to cancel.
- **Rename games in the library.** Press **F → Down → Rename game**. Peel changes the display name and keeps the original files and saves in place.
- **Save and load shortcuts.** Peel reads the current button state after **F + R1** or **F + L1** so a missed release no longer blocks input.
- **Menus and audio.** Long titles get more room. Rapid navigation blends adjacent sounds. To replay the quick guide, open **System**, press **SELECT** for Credits, then **X**.
- **Fewer first-visit stalls.** Both r29 cores reuse compiled vertex shaders. The bundled driver speeds up cache lookups and writes. Keep your existing shader cache.

## R2 tilt in v0.1.10

Turn **R2 tilt** on or off in the pause menu and resume playing. Hold **R2** and move the left stick to tilt. Release R2 to return to level. On v0.1.9, changes made during play required a restart.

## New in v0.1.9

- **Type in games.** Use the touchscreen or D-pad when a game asks for the 3DS keyboard. Press **Y** for languages and double-tap **Shift** or press **X** twice for Caps Lock.
- **Tilt with the left stick.** Enable **R2 tilt** in Controls, hold **R2** and move the stick. Release R2 to level the system. Tilt is off by default.
- **Resume on your terms.** Open **F → Down** for Game tools. Enable Quick Resume per game to save on quit without using a manual slot. On the next launch, resume or start normally.
- **Compare your own settings.** In Advice, press **START** to compare up to 32 combinations per game. History stays on your device and uses up to 10 MB in total.
- **Fewer shader stalls.** Both r28 cores write cache files in the background. The bundled Mesa driver reuses more shaders. You can keep your existing caches.
- **One rollback copy.** After a successful in-app update, Peel keeps the previous installation and clears the older backup.

<details>
<summary>View the Manage menu</summary>

<p align="center">
  <a href="assets/screenshots/v0.1.8/manage-top-en.png"><img src="assets/screenshots/v0.1.8/manage-top-en.png" width="48%" alt="Manage explains what the CIA installer can install"></a>
  <a href="assets/screenshots/v0.1.8/manage-bottom-en.png"><img src="assets/screenshots/v0.1.8/manage-bottom-en.png" width="48%" alt="Manage menu with shortcuts for game mods and installed content"></a>
</p>

<p align="center"><sub>Manage menu · Top screen (left) and touch screen (right).</sub></p>

</details>

## Using Peel 3DS

Peel 3DS is now the home of Peel development. Development of the [PeeledOS firmware](https://github.com/ievy3/PeeledOS) has ended. This ZIP installs the standalone app on BananaOS 0.7.0.

- **Updating from v0.1.4–v0.1.10?** Enable pre-releases and check for updates. On older versions, install the ZIP manually.
- **[In-app updates](docs/guide.md#in-app-updates)** · From the library, press **X → R twice → START**. When a newer version is available, select **Download and install** and press **A** twice.
- **[Restore a previous version](docs/guide.md#restore-a-previous-version)** · After an in-app update, select the backup in the same menu to switch back. A manual ZIP installation creates no backup.
- **Save states** · Choose one of five slots with **Left/Right** in the pause menu and press **A** twice to save or load. **F + R1** overwrites the selected slot immediately. **F + L1** loads it. To return to the point before a manual load, go left from slot 1 on the Load row and choose **Undo**.
- **CIA** · Only your own dumps are supported. Encrypted files cannot be installed. Put the `.cia` in `roms/3ds`, open **Install** and press **A** to review the file. Confirm to install a game, update or DLC. Use only content you have permission to use. Installation stops on a content hash mismatch. DLC requires a matching ticket. Installing updates or DLC can invalidate older save states.
- **F** opens a Play Card with a pinned scene, play time, recent performance and settings comparisons. Review a suggestion before applying it and use Undo to restore previous overrides.
- **Reclaim menu memory** runs at launch on RG DS Plus with BananaOS 0.7.0. Turn it off under **X → System** if the home menu has trouble resuming.
- **Auto scale** is experimental and off by default. At 1×, press **F → Select** in the library to enable it for a game. The library and pause menu share visual cues and five sounds.
- **Defaults** are accurate multiplication off, mods off and a 2 GB driver cache limit. Existing choices take priority.

[Graphics and mod profiles](docs/guide.md#graphics-and-mod-profiles) · [Runtime source bundle](https://github.com/ievy3/Peel-3DS/releases/download/v0.2.0/Peel-3DS-v0.2.0-source.tar.gz)

## What makes Peel different?

- **Dual-screen library.** Browse games on the top screen. Use the touchscreen to launch a game or mark a favorite.
- **Per-game settings.** Set the resolution, top-screen fit and upscaling for each title.
- **RG DS Plus optimizations.** The Peel r29 core and patched Mesa driver reuse shaders and reduce CPU–GPU copies on the Mali-G52. Only Peel loads the bundled driver.
- **Frame skipping.** Automatic frame skipping can help a slow game keep up.

[Core and driver changes · r1–r20 history and measurements](docs/r20.md)

## Install on BananaOS 0.7.0

On **RG DS Plus**, testing covered menus and short game sessions. **RG DS** support is experimental. Only the 640×480 layout has been checked in software.

1. Download the [v0.2.0 ZIP](https://github.com/ievy3/Peel-3DS/releases/download/v0.2.0/Peel-3DS-v0.2.0-BananaOS-aarch64.zip). Replace the previous app files when upgrading from an earlier version.
2. Power off the handheld and remove the first SD card. Back up `peel/` and `3ds-dev/` if present.
3. Extract the ZIP to the **root of the first card’s data partition**. Merge `store/` with the existing folder, keeping other apps. Check for `store/tiles/Peel 3DS.sh`.
4. Put your own decrypted games or homebrew in `roms/3ds/` on either card. The ZIP contains no commercial games or console keys.
5. Reinsert the card, open [**Apps → Peel 3DS**](assets/screenshots/bananaos-apps.png) and press **A** to launch a game.

**No games yet?** Choose **Test controls** in the empty library to try the buttons and touchscreen.

<details>
<summary>Verify the installation ZIP · SHA-256</summary>

```text
cba79019f503d27e5bf3831a09b36d9a7ca293d73b5615d71bbdc86c84a4c194
```

</details>

## Quick controls

| Where | Buttons | Action |
| --- | --- | --- |
| While paused | **X** | Graphics and mods |
| Library | **Select** | Search the current tab |
| Library | **X**, then **Y** | Open defaults, then switch to the selected game’s settings |
| In game | **F** | Pause and open the menu |
| In game | **F + L3** | Cycle top-screen fit modes |
| In game | **F + Y** | Toggle the FPS counter |
| In game | **F + Start** | Quit and return to the library |

Save in the game before quitting. Save often during long sessions, as memory-intensive games may close unexpectedly.

[User guide](docs/guide.md) · [Graphics and language settings](docs/guide.md#tune-one-game-or-the-whole-library) · [Saves, troubleshooting and removal](docs/guide.md#saves-troubleshooting-and-removal)

## Credits and licenses

[Noctil Patchworks (@ievy3)](https://github.com/ievy3) adapted Azahar RF and Mesa for the RG DS Plus and built Peel’s dual-screen frontend and standalone app.

[Build and test](test-device/README.md) · [Credits, licenses and source code](THIRD_PARTY.md) · [Supplemental notices](test-device/vendor/THIRD-PARTY-NOTICES.txt)
