<p align="center"><strong>English</strong> · <a href="README.ko.md">한국어</a> · <a href="README.zh-CN.md">简体中文</a></p>

<p align="center"><a href="assets/logo.png"><img src="assets/logo.png" width="180" height="180" alt="Peel lettering inside a peeled orange"></a></p>

<h1 align="center">Peel</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel/releases"><img src="assets/current-release.svg" alt="Current release"></a>
  <a href="https://github.com/ievy3/Peel/releases"><img src="https://img.shields.io/github/downloads/ievy3/Peel/total?label=GitHub%20Downloads&amp;color=176da3&amp;cacheSeconds=3600" alt="Total GitHub release asset downloads"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPL--3.0--or--later-167645" alt="Peel license GPL-3.0-or-later"></a>
</p>

<p align="center">A standalone Nintendo 3DS emulator for the Anbernic RG DS series and, in beta, the Retroid Pocket Duo Lite and Android phones and dual-screen handhelds.</p>
<p align="center"><sub>Peel is independent of Nintendo. Nintendo 3DS is a trademark of Nintendo.</sub></p>

## Choose your device

| Device | System | Status | Download |
| --- | --- | --- | --- |
| Anbernic **RG DS Plus** | BananaOS 0.7.0, 0.8.0 or 0.8.1 | **Stable.** Tested on the device | [ZIP](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-3DS-v0.3.5-BananaOS-aarch64.zip) · [Install](#rg-ds-series) |
| Anbernic **RG DS** | BananaOS 0.7.0, 0.8.0 or 0.8.1 | Experimental. Only the 640×480 layout has been checked in software | [ZIP](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-3DS-v0.3.5-BananaOS-aarch64.zip) · [Install](#rg-ds-series) |
| Retroid Pocket **Duo Lite** | BananaOS for the Duo Lite, on an SD card | Beta. Tested on one device | [ZIP](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-DuoLite-v0.3.5-beta1.zip) · [Install](#duo-lite-beta) |
| **Android** phone or dual-screen handheld | Android 9 or later, 64-bit ARM, OpenGL ES 3.2 | Beta. Tested on an LG V50 and an AYN Thor | [APK](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-Android-v0.3.5-beta1.apk) · [Install](#android-beta) |

The Duo Lite package does not support the Retroid Pocket Duo or Lite Plus.

<p align="center">
  <a href="assets/screenshots/v0.3.1/library-rally-top-en.png"><img src="assets/screenshots/v0.3.1/library-rally-top-en.png" width="48%" alt="Eight fictional games in the Peel library with Night Rally selected"></a>
  <a href="assets/screenshots/v0.3.1/resume-top-en.png"><img src="assets/screenshots/v0.3.1/resume-top-en.png" width="48%" alt="Quick resume for Night Rally saves on quit and resumes on launch"></a>
  <br>
  <a href="assets/screenshots/v0.3.1/library-rally-bottom-en.png"><img src="assets/screenshots/v0.3.1/library-rally-bottom-en.png" width="48%" alt="Touch controls for Night Rally with Play, resolution and screen fit options"></a>
  <a href="assets/screenshots/v0.3.1/resume-bottom-en.png"><img src="assets/screenshots/v0.3.1/resume-bottom-en.png" width="48%" alt="Game tools with Quick resume set to Automatic"></a>
</p>

<p align="center">Peel v0.3.1 on the RG DS series · Select a game in the library (left). Press <kbd>F</kbd> then <kbd>↓</kbd> to open Game tools (right) and set Quick resume to Automatic.<br><sub>The eight fictional games use AI-generated icons. No games are included.</sub></p>

<details><summary>View Quick settings</summary>

<p align="center">
  <a href="assets/screenshots/v0.3.1/fit-top-en.png"><img src="assets/screenshots/v0.3.1/fit-top-en.png" width="48%" alt="Top screen fit preview with the original aspect ratio and bars above and below"></a>
  <a href="assets/screenshots/v0.3.1/fit-bottom-en.png"><img src="assets/screenshots/v0.3.1/fit-bottom-en.png" width="48%" alt="Quick settings with Top screen fit set to Keep aspect"></a>
</p>
</details>

<details><summary>View the Manage menu</summary>

<p align="center">
  <a href="assets/screenshots/v0.3.1/manage-top-en.png"><img src="assets/screenshots/v0.3.1/manage-top-en.png" width="48%" alt="Manage explains what the CIA installer can install"></a>
  <a href="assets/screenshots/v0.3.1/manage-bottom-en.png"><img src="assets/screenshots/v0.3.1/manage-bottom-en.png" width="48%" alt="Manage menu with shortcuts for installation, diagnostics, cheats and saves"></a>
</p>
</details>

## New in v0.3.5

- The first **Android** beta is out. On one screen it offers several layouts and touch buttons, and on two it shows one 3DS screen on each.

On the RG DS series:

- New scenes stop the game for less time with **Vulkan**, and pauses caused by a slow card are shorter with both renderers.
- **Vulkan driver** lets you choose between Arm and MaliSX2 (test) for each game. Speed can differ by game with each driver. OpenGL ES stays the default renderer.
- 4:3 Vert+ no longer leaves color bands in some cutscenes.
- Games that need a Mii on the console now find one, even if you never made one.

[Full 0.3.5 notes, including Duo Lite and Android](https://github.com/ievy3/Peel/releases/tag/v0.3.5) · [Previous release · v0.3.4](https://github.com/ievy3/Peel/releases/tag/v0.3.4)

## Features

- Browse games on the top screen and use the touchscreen to launch them, mark favorites or adjust the picture.
- Set resolution, screen fit and mods per game. Use the on-screen keyboard for text and **L2** or **R2** with the left stick for optional tilt controls.
- Each game has five save slots. Enable Quick Resume to save separately when you quit. Save in-game regularly, especially before quitting.
- Turn on cheats from the built-in list or add your own Gateway codes per game. Built-in cheats are not available on Android yet. They are off by default and not guaranteed to work. Back up your save first.

### Differences by device

| | RG DS series | Duo Lite (beta) | Android (beta) |
| --- | --- | --- | --- |
| Screens | Two | Two | One or two |
| Highest internal resolution | 2× | 3× | 6× |
| Vulkan driver | Arm or MaliSX2 (test) | From the system | From the system, or your own ZIP on Qualcomm devices |
| Updates | In the app | By hand | By hand |
| CIA installation, backups, built-in cheats | Yes | Yes | Not yet |
| Saves and settings | `peel/` | `peel-duolite/` | `Peel/` on the internal storage |

OpenGL ES is the default renderer on every device.

## Community settings

<p align="center"><a href="https://ievy3.github.io/Peel-Settings/?lang=en"><img src="assets/screenshots/settings/peel-settings.png" width="720" alt="Peel Settings — Share settings that run well"></a></p>

Search by game name or title ID, filter by device and compare performance reports. Enter the values you want to try in the game’s settings. In-app downloads and sharing are [planned for a later release](https://github.com/ievy3/Peel/milestone/14).

[Peel Settings](https://ievy3.github.io/Peel-Settings/?lang=en) · [Share your settings](https://github.com/ievy3/Peel-Settings/issues/new?template=share-settings.yml)

<a id="install-on-bananaos-070"></a>

<a id="install-on-bananaos"></a>

## Install

### RG DS series

**Updating from v0.1.4 or later?** Connect to Wi-Fi, open **X → System → START** and [check for updates](docs/guide.md#in-app-updates). To include pre-releases, choose **Update channel → Beta** or enable **Include pre-releases** in older versions.

1. Download the BananaOS AArch64 ZIP from [Releases](https://github.com/ievy3/Peel/releases/tag/v0.3.5). Power off the handheld, remove the first SD card and back up any `peel/` and `3ds-dev/` folders.
2. Extract the ZIP to the **root of the first card’s data partition**. Merge `store/` with the existing folder, replacing only Peel files. Keep the original launcher filename in `store/tiles/`.
3. Put your own decrypted games or homebrew in `roms/3ds/` on either card. The ZIP includes no games or console keys.
4. Reinsert the card, power on and open [**Apps → Peel**](test-device/tile.png). Press **A** to play or choose **Homebrew → Display & input test** if the library is empty.

After the first launch, refresh the launcher to see **Apps → Peel**. Custom names are preserved.

### Duo Lite (beta)

Use this package only with BananaOS for the Duo Lite, started from an SD card.

1. Power off the handheld and back up `peel-duolite/` if the card already has it.
2. Extract the Duo Lite ZIP to the **root of the system card’s data partition** and merge `store/`.
3. Put your own decrypted games or homebrew in `roms/3ds/`, then open **Peel** in BananaOS. If it is missing, go to the BananaOS home screen once.

Saves and settings stay in `peel-duolite/`. The app does not check for updates. It uses the graphics drivers of the operating system, and PNG borders are not supported. [Details (Korean)](platforms/duolite/README.ko.md)

### Android (beta)

For Android 9 or later on a 64-bit ARM device with OpenGL ES 3.2. It has been tested only on one phone (LG V50) and one device with two screens (AYN Thor).

1. Install the [APK](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-Android-v0.3.5-beta1.apk) and allow access to files when it first opens.
2. Put your own decrypted games or homebrew in `roms/3ds/` on the internal storage or the SD card. Saves and settings stay in `Peel/` on the internal storage.
3. In a game, choose a layout with **SCREEN** and open the menu with **F**. If the buttons are hidden (two screens or a gamepad), touch the upper display outside the picture.

On Qualcomm devices, **SCREEN → GPU driver** in the library installs a Vulkan driver ZIP that you downloaded yourself. The app does not check for updates, and some features of the handheld version are missing. [Details (Korean)](docs/android.ko.md)

<details><summary>Verify your download · SHA-256</summary>

RG DS series: `5ec52825e24353aefb36c386c36178e205f269e05ae53b28a00002408fa34776`

Other files: [Duo Lite](https://github.com/ievy3/Peel/releases/download/v0.3.5/SHA256SUMS-DuoLite) · [Android](https://github.com/ievy3/Peel/releases/download/v0.3.5/SHA256SUMS-Android)

</details>

## Mii setup (v0.3.2)

Peel does not include Mii Maker or console system files. Use your own legally obtained files. The Android beta cannot import system files yet.

1. To display Mii faces, put one unencrypted `.app` file with Title ID `0004009B00010202` (for example, `00000000.app`) in `peel/mii/` on SD2 (RG DS series) or `peel-duolite/mii/` (Duo Lite).
2. In the library, press **X** to open global settings. Go to **System → Mii → Import system files**, select **Mii face data** and press **X**. Check for **Installed**.
3. To create or edit Miis, also put your decrypted `MiiMaker.cxi` in `roms/3ds/` on either card. Reopen Peel and choose **System → Mii → Mii Maker**.

See the [Mii setup guide](docs/guide.md#mii-setup) for the `system.zip` option.

## Quick controls

| Where | Buttons | Action |
| --- | --- | --- |
| Library | **SELECT** / **X** | Search / Open settings |
| Library | **F → SELECT** / **START** | Auto scale / Preview available manual states |
| In game | **F** | Pause and open the menu |
| In game | **F + R1** / **F + L1** | Overwrite the selected save slot / Load it |
| In game | **F + L3** / **F + Y** | Cycle screen fit / Toggle FPS |
| In game | **F + START** | Quit to the library |

On **Android**, tap a game to select it and tap it again to play. Hold it for its play card and swipe to turn the page. In a game, the **F** touch button works the same way. If the buttons are hidden, touch the upper display outside the picture.

[User guide](docs/guide.md) · [CIA installation](docs/guide.md#cia) · [Graphics and mods](docs/guide.md#graphics-and-mod-profiles) · [Saves and troubleshooting](docs/guide.md#saves-troubleshooting-and-removal)

## Credits and licenses

[Noctil Patchworks (@ievy3)](https://github.com/ievy3) adapted Azahar RF for dual-screen handhelds and Mesa for the RG DS Plus, and built Peel’s dual-screen frontend, standalone app and Android version. The Duo Lite display code builds on the [Duo Lite port](https://github.com/rzrbld/bananaos_duo) by [@rzrbld](https://github.com/rzrbld).

Peel’s own code is licensed under the [GNU GPL version 3 or later](LICENSE). Third-party components keep their own terms. See [Credits and licenses](THIRD_PARTY.md).

[Build](docs/build.md) · [Test](test-device/README.md) · Source for [RG DS series](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-3DS-v0.3.5-source.tar.gz), [Duo Lite](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-DuoLite-v0.3.5-beta1-source.tar.gz) and [Android](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-Android-v0.3.5-beta1-source.tar.gz) · [Credits and licenses](THIRD_PARTY.md) · [Supplemental notices](vendor/THIRD-PARTY-NOTICES.txt) · [Cheat database](cheats/README.md)
