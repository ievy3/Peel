<p align="center"><strong>English</strong> · <a href="README.ko.md">한국어</a> · <a href="README.zh-CN.md">简体中文</a></p>

<p align="center">
  <a href="assets/logo.png"><img src="assets/logo.png" width="180" height="180" alt="Peel 3DS lettering inside a peeled orange"></a>
</p>

<h1 align="center">Peel 3DS</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/current-release.svg" alt="Current release"></a>
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/github-downloads.svg" alt="Total GitHub release asset downloads"></a>
</p>

<p align="center">A standalone, dual-screen Nintendo 3DS emulator with a core and graphics driver tuned for the RG DS Plus.</p>

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/tag/v0.1.4"><strong>v0.1.4 · Pre-release</strong></a> · BananaOS 0.7.0</p>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases/download/v0.1.4/Peel-3DS-v0.1.4-BananaOS-aarch64.zip"><strong>Download ZIP · AArch64 · 34.6 MiB</strong></a> · <a href="#install-on-bananaos-070">Install</a> · <a href="THIRD_PARTY.md">Credits and sources</a>
</p>

<p align="center">
  <a href="assets/screenshots/library-en.png"><img src="assets/screenshots/library-en.png" width="46%" alt="Game library and touch controls"></a>
  <a href="assets/screenshots/quick-en.png"><img src="assets/screenshots/quick-en.png" width="46%" alt="Quick settings with 1× internal resolution"></a>
</p>

<sub>Game library and quick settings on stock BananaOS 0.7.0 in QEMU. The library shows the bundled input test.</sub>

## New in v0.1.4

Peel 3DS is now the home of Peel development. Development of the [PeeledOS firmware](https://github.com/ievy3/PeeledOS) has ended. This ZIP installs the standalone app on BananaOS 0.7.0.

- **Install v0.1.4 manually from the ZIP.** This is the first public release with an in-app updater. Earlier public versions cannot install v0.1.4 from inside Peel.
- **Future updates** · Once a newer version is published, press **X → R twice → START** in the library and choose **Check for updates**. Startup checks and pre-releases are enabled by default. Installation requires confirmation.
- **Save states** · Both r24u cores now support one manual slot per ROM. During play, press **F → Save state → A → A**. To resume from that point, use **F → Load state → A → A**. Press **B** to cancel confirmation.
- **F** opens a Play Card with a pinned scene, play time, recent performance and settings comparisons. Review a suggestion before applying it and use Undo to restore previous overrides.
- **Reclaim menu memory** runs at launch on RG DS Plus with BananaOS 0.7.0. Turn it off under **X → System** if the home menu has trouble resuming.
- **Auto scale** is experimental and off by default. At 1×, press **F → Select** in the library to enable it for a game. The library and pause menu share visual cues and five sounds.
- **Defaults** are accurate multiplication off, mods off and a 2 GB driver cache limit. Existing choices take priority.

[Graphics and mod profiles](docs/guide.md#graphics-and-mod-profiles) · [Runtime source bundle](https://github.com/ievy3/Peel-3DS/releases/download/v0.1.4/Peel-3DS-v0.1.4-source.tar.gz)

## What makes Peel different?

- **Dual-screen library.** Browse games on the top screen. Use the touchscreen to launch a game or mark a favorite.
- **Per-game settings.** Set the resolution, top-screen fit and upscaling for each title.
- **RG DS Plus optimizations.** The Peel r24u core and patched Mesa driver reuse shaders and reduce CPU–GPU copies on the Mali-G52. Only Peel loads the bundled driver.
- **Frame skipping.** Automatic frame skipping can help a slow game keep up.

[Core and driver changes · r1–r20 history and measurements](docs/r20.md)

## Install on BananaOS 0.7.0

On **RG DS Plus**, testing covered menus and short game sessions. **RG DS** support is experimental. Only the 640×480 layout has been checked in software.

1. Download the [v0.1.4 ZIP](https://github.com/ievy3/Peel-3DS/releases/download/v0.1.4/Peel-3DS-v0.1.4-BananaOS-aarch64.zip). Replace the previous app files when upgrading from an earlier version.
2. Power off the handheld and remove the first SD card. Back up `peel/` and `3ds-dev/` if present.
3. Extract the ZIP to the **root of the first card’s data partition**. Merge `store/` with the existing folder, keeping other apps. Check for `store/tiles/Peel 3DS.sh`.
4. Put your own decrypted games or homebrew in `roms/3ds/` on either card. The ZIP contains no commercial games or console keys.
5. Reinsert the card, open [**Apps → Peel 3DS**](assets/screenshots/bananaos-apps.png) and press **A** to launch a game.

**No games yet?** Choose **Test controls** in the empty library to try the buttons and touchscreen.

<details>
<summary>Verify the installation ZIP · SHA-256</summary>

```text
a6393b4c992c33332d14e349480588841ef2358d665eed20670a55062f0d3544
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
