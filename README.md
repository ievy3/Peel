<p align="center"><strong>English</strong> · <a href="README.ko.md">한국어</a> · <a href="README.zh-CN.md">简体中文</a></p>

<p align="center"><a href="assets/logo.png"><img src="assets/logo.png" width="180" height="180" alt="Peel 3DS lettering inside a peeled orange"></a></p>

<h1 align="center">Peel 3DS</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/current-release.svg" alt="Current release"></a>
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="https://img.shields.io/github/downloads/ievy3/Peel-3DS/total?label=GitHub%20Downloads&amp;color=176da3&amp;cacheSeconds=3600" alt="Total GitHub release asset downloads"></a>
  <a href="https://github.com/ievy3/Peel-3DS/blob/v0.3.0/LICENSE"><img src="https://img.shields.io/badge/License-GPL--3.0--or--later-167645" alt="Peel 3DS license: GPL-3.0-or-later"></a>
</p>

<p align="center">A standalone, dual-screen Nintendo 3DS emulator with a core and graphics driver tuned for the RG DS Plus.</p>

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/tag/v0.3.0"><strong>v0.3.0 · Pre-release</strong></a> · BananaOS 0.7.0 and 0.8.0</p>

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/download/v0.3.0/Peel-3DS-v0.3.0-BananaOS-aarch64.zip"><strong>Download ZIP · AArch64 · 60.5 MiB</strong></a> · <a href="#install-on-bananaos">Install</a> · <a href="https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.md">User guide</a></p>

<p align="center">
  <a href="assets/screenshots/v0.1.8/library-top-en.png"><img src="assets/screenshots/v0.1.8/library-top-en.png" width="48%" alt="Eight fictional games in the Peel 3DS library with Skybound selected"></a>
  <a href="assets/screenshots/v0.1.8/fit-top-en.png"><img src="assets/screenshots/v0.1.8/fit-top-en.png" width="48%" alt="Top screen fit preview with the original aspect ratio and bars above and below"></a>
  <br>
  <a href="assets/screenshots/v0.1.8/library-bottom-en.png"><img src="assets/screenshots/v0.1.8/library-bottom-en.png" width="48%" alt="Touch controls for Skybound with Play, resolution and screen fit options"></a>
  <a href="assets/screenshots/v0.1.8/fit-bottom-en.png"><img src="assets/screenshots/v0.1.8/fit-bottom-en.png" width="48%" alt="Quick settings with Top screen fit set to Keep aspect"></a>
</p>

<p align="center"><sub>Peel 3DS v0.1.8 · Game library (left) and Quick settings (right). The eight fictional games use AI-generated icons. No games are included.</sub></p>

<details><summary>View the Manage menu</summary>

<p align="center">
  <a href="assets/screenshots/v0.1.8/manage-top-en.png"><img src="assets/screenshots/v0.1.8/manage-top-en.png" width="48%" alt="Manage explains what the CIA installer can install"></a>
  <a href="assets/screenshots/v0.1.8/manage-bottom-en.png"><img src="assets/screenshots/v0.1.8/manage-bottom-en.png" width="48%" alt="Manage menu with shortcuts for game mods and installed content"></a>
</p>
</details>

## New in v0.3.0

- **Experimental 4:3 Vert+** expands the top view above and below a 3D scene. In OpenGL, turn off widescreen cheats, choose **Graphics → Advanced → 4:3 Vert+ → Auto** for a game and restart it. Auto switches back to 5:3 during extended 2D scenes.
- **Auto scale** adjusts the bottom screen or both screens as the game runs. Set minimums per game with **F → SELECT**. The top defaults to 1× in Both screens. In OpenGL, the bottom minimum defaults to 0.75×. Press **F + Y** to see both scales.
- **Emergency recovery** tries to save a checkpoint when memory runs low. If it succeeds, you can restore it at the next launch. Loading a state from the library applies its saved Auto scale mode for that session only. Keep saving in-game.
- **Experimental Vulkan** may run slower or show graphical glitches in some games. OpenGL is the default and is required for recording and Vert+. Both renderers support LCD filters and color correction.

[Full 0.3.0 notes and credits](https://github.com/ievy3/Peel-3DS/releases/tag/v0.3.0) · [Previous release · v0.2.11](https://github.com/ievy3/Peel-3DS/releases/tag/v0.2.11)

## Features

- Browse games on the top screen and use the touchscreen to launch them, mark favorites or adjust the picture.
- Set resolution, screen fit and mods per game. Use the on-screen keyboard for text and **L2** or **R2** with the left stick for optional tilt controls.
- Each game has five save slots. Enable Quick Resume to save separately when you quit. Save in-game regularly, especially before quitting.
- Turn on cheats from the built-in list or add your own Gateway codes per game. Built-in cheats are off by default and not guaranteed to work. Back up your save first.

## Community settings

<p align="center"><a href="https://ievy3.github.io/Peel-3DS-Settings/?lang=en"><img src="assets/screenshots/settings/site-en.png" width="720" alt="Peel 3DS Settings with a game and title ID search box, a device filter and a measured results filter"></a></p>

Search by game name or title ID, filter by device and compare performance reports. Enter the values you want to try in the game’s settings. In-app downloads and sharing are [planned for a later release](https://github.com/ievy3/Peel-3DS/milestone/14).

[Peel 3DS Settings](https://ievy3.github.io/Peel-3DS-Settings/?lang=en) · [Share your settings](https://github.com/ievy3/Peel-3DS-Settings/issues/new?template=share-settings.yml)

<a id="install-on-bananaos-070"></a>

## Install on BananaOS

Peel has been tested on **RG DS Plus**. **RG DS** support is experimental. Only the 640×480 layout has been checked in software.

**Updating from v0.1.4 or later?** Save in-game and back up your data. Connect to Wi-Fi, open **X → System → START**, choose **Update channel → Beta** and [check for updates](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.md#in-app-updates). On older versions, enable **Include pre-releases**. The Stable channel skips v0.3.0.

1. Download the BananaOS AArch64 ZIP from [Releases](https://github.com/ievy3/Peel-3DS/releases/tag/v0.3.0). Power off the handheld, remove the first SD card and back up any `peel/` and `3ds-dev/` folders.
2. Extract the ZIP to the **root of the first card’s data partition**. Merge `store/` with the existing folder, replacing only Peel files. Check for `store/tiles/Peel 3DS.sh`.
3. Put your own decrypted games or homebrew in `roms/3ds/` on either card. The ZIP includes no games or console keys.
4. Reinsert the card, power on and open [**Apps → Peel 3DS**](assets/screenshots/bananaos-apps.png). Press **A** to play or choose **Homebrew → Display & input test** if the library is empty.

**Verify the download** · Starting with v0.2.11, Peel [verifies the ZIP signature](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/release-signing.md) before installing an in-app update on either channel. GitHub’s Verified badge refers to the source commit. For a manual installation, compare the ZIP’s SHA-256 with the value below.

<details><summary>Verify the installation ZIP · SHA-256</summary><code>d0a2a8aeb5392bee83d35950750ac6df9e4e7ca2312047ad4e3738ec8423d389</code></details>

## Quick controls

| Where | Buttons | Action |
| --- | --- | --- |
| Library | **SELECT** / **X** | Search / Open settings |
| Library | **F → SELECT** / **START** | Auto scale / Preview available manual states |
| In game | **F** | Pause and open the menu |
| In game | **F + R1** / **F + L1** | Overwrite the selected save slot / Load it |
| In game | **F + L3** / **F + Y** | Cycle screen fit / Toggle FPS |
| In game | **F + START** | Quit to the library |

[User guide](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.md) · [CIA installation](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.md#cia) · [Graphics and mods](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.md#graphics-and-mod-profiles) · [Saves and troubleshooting](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.md#saves-troubleshooting-and-removal)

## Credits and licenses

[Noctil Patchworks (@ievy3)](https://github.com/ievy3) adapted Azahar RF and Mesa for the RG DS Plus and built Peel’s dual-screen frontend and standalone app.

Peel’s own code is licensed under the [GNU GPL version 3 or later](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/LICENSE). Third-party components keep their own terms. See [Credits and licenses](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/THIRD_PARTY.md).

[Build](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/build.md) · [Test](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/test-device/README.md) · [Runtime source](https://github.com/ievy3/Peel-3DS/releases/download/v0.3.0/Peel-3DS-v0.3.0-source.tar.gz) · [Credits and licenses](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/THIRD_PARTY.md) · [Supplemental notices](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/test-device/vendor/THIRD-PARTY-NOTICES.txt) · [Cheat database](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/cheats/README.md)
