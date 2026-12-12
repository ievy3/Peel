# Peel 3DS · v0.1.0 · BananaOS

This pre-release targets the RG DS Plus running stock BananaOS 0.7.0. It is a manual installation for testing ahead of Store submission. The ZIP contains the r20 frontend, Azahar core, patched Mesa, a standalone picker and a small 3DSX input test. It contains no commercial games.

## Try it on a handheld

1. Back up any existing `peel` and `3ds-dev` data on the system card. The r20 launcher reuses existing saves, settings and caches.
2. With the device off, extract the ZIP into the root of the **data partition** on the first card. Merge the `store` folder with the existing one. Keep all other apps. The tile should be at `store/tiles/Peel 3DS.sh`.
3. Optionally place your own decrypted games or homebrew in `roms/3ds` on either card. The picker scans that folder and up to seven levels of subfolders when it opens. It ignores hidden files, symlinks and Pocket Native scripts.
4. Open **Apps → Peel 3DS**. Use the D-pad to move through the grid, L/R to change tabs, Y to mark a favorite, X to open settings, A or Start to play and B to exit. With no games on the card, **Test controls** opens the bundled 3DSX test. The top screen counts A presses and the lower screen reports touch coordinates. Use **Quit game** or F + Start to return to the picker after a normal game exit. B in the unfiltered game list closes Peel.
5. Check `peel/standalone.log` for the selected path and `peel/last.log` for frontend diagnostics. A low-memory exit is recorded in `peel/guard.log`. The package leaves kernel memory settings and the system graphics stack unchanged.

To remove this build, delete only `store/tiles/Peel 3DS.sh`, `store/tiles/media/box/Peel 3DS.png`, `store/tiles/media/label/Peel 3DS.png` and `store/apps/peel3ds/`. Keep `peel/` and `3ds-dev/` for your saves.

## Library

The upper screen shows eight titles per page. The bottom screen accepts taps on the tabs, star, launch and settings controls. Swipe horizontally or tap the outer arrows to move through games. Tap the left or right half of a resolution or screen fit control to change that game's profile. A star next to a setting name means the game overrides the global setting.

Long selected titles scroll on both panels after a short pause. Press **Select** or tap **Search** to filter the current tab. Enter letters with the touch keyboard or the D-pad and A. L/R pages through additional characters from the titles, including Korean initials. ASCII case, spaces and hyphens are ignored. X deletes a character, Y clears the query, Start applies, and B cancels. B in the filtered list removes the filter.

The picker releases its display and memory before the game runs. After a clean exit it rescans both cards and restores the same tab, search and title. If the file is gone it opens All games. Failed launches and external termination return control to BananaOS.

Only visible games are opened for artwork. Peel uses the embedded SMDH icon, then a same-name PNG next to the game (for example `Demo.png` for `Demo.3dsx`, up to 2048 × 2048), then a pixel landscape. Up to 24 icons are cached while browsing. Recent launches and favorites are saved in `peel/library.conf` by card and relative path. Recent entries track launch requests, including games that fail to start. No sample games from the design preview are installed.

## Settings

Press **X** in the game list, then **R** twice to open **System → Interface language**. Choose System Default, English, 한국어, 简体中文 or 繁體中文. The library switches immediately. The pause menu uses the same choice the next time a game starts. Press X on the language row to follow BananaOS again. This setting is app-wide and stored only in `peel/settings.conf`. The separate **3DS language** row controls supported games.

In the game list press **X** for the defaults. Press **Y** there to edit only the highlighted game. Use L/R or tap the page arrows to switch between Quick settings, Graphics, System and Controls. Use Up/Down to select a row and Left/Right or A to change it. Each change is saved immediately. Press X on a row to reset it, or B to return to the list.

- **Internal resolution** changes 3D rendering from 0.75× to 2× in 0.25× steps. The bundled core starts at 1×. **Top screen fit** changes only how the image fills the panel.
- **Upscaling** applies SGSR to the rendered image. **Auto frame skip**, **frame generation** and **FPS counter** are separate switches.
- **Graphics** includes SGSR sharpness, texture sampling, 30 FPS pacing, shader compilation, accurate multiplication and the shared driver cache limit.
- **System** includes console language, region, model and emulated CPU clock. **Controls** includes right stick mode, dead zone and microphone noise.
- The r20 defaults keep automatic frame skipping on and render pacing on Auto. Skipping can improve emulation speed at the cost of fewer distinct images. Frame generation stays off. Existing overrides take priority.
- Game settings take effect on launch. While playing, F opens the existing pause menu, F + L3 cycles the top screen fit and F + Y toggles the FPS counter.

Defaults are stored in `peel/settings.conf`, outside the app installation. Per-game overrides in `peel/games/` are keyed by SD slot and relative file path. Renaming a file or changing slots gives it a new profile. An asterisk marks an override. Resetting a game row restores inheritance from the defaults. Resetting a global row removes the override and lets the original system or runtime setting apply. The app never edits BananaOS settings.

## Build from pinned inputs

Use Linux with Bash, Python 3, pkg-config, an AArch64 C++17 cross compiler, arm64 development packages for FreeType, libdrm, libpng and static libzstd, and devkitPro's 3DS toolchain with libctru and 3dsxtool. The default compiler and pkg-config paths follow Debian multiarch. Override `CXX`, `PKG_CONFIG_LIBDIR` and `DEVKITPRO` if needed.

- Get `peel-8.6-runtime.tar.gz` from [PeeledOS v8.6](https://github.com/ievy3/PeeledOS/releases/tag/v8.6). The build checks its SHA-256 and verifies the frontend, core and Mesa against the included manifest. See the [r20 source changes and build scripts](https://github.com/ievy3/PeeledOS/releases/download/v8.6/peel-8.6-source.tar.gz) and [source history](https://github.com/ievy3/PeeledOS/tree/v8.6/tools/peeledos/v8.6) for the core, frontend and Mesa.
- Use [BananaLinux v0.7.0](https://github.com/Bananalinux/BananaLinux/tree/4df49ae946516692c83afaf2ac7fa9eef74c97d3) for the panel, input, colour and text rendering sources. Its license is included alongside the r20 notices.

From the repository root run

```sh
bash test-device/build.sh /path/to/peel-8.6-runtime.tar.gz /path/to/BananaLinux Peel-3DS-v0.1.0-BananaOS-aarch64.zip
```

The adapted SMDH reader comes from the [v8.6 frontend](https://github.com/ievy3/PeeledOS/blob/883cfc88/ui/src/rom3ds_icon.cpp). The Korean UI uses a static subset of Noto Sans KR at weight 600. The notices under `vendor/` are copied to the release ZIP.

## Verify the handoff

An optional integration test uses a **disposable stock QEMU fixture** with files named `Image`, `card.img` and `ssh-key`. The fixture needs a configured 0.7.0 data partition with no games, root SSH access using that key and two virtual outputs. The test uses snapshot mode, installs the ZIP inside the VM, runs the stock Store launcher and drives the picker through virtual key presses. It writes screen captures and logs to a temporary directory.

```sh
bash test-device/smoke-vm.sh /path/to/qemu-stock Peel-3DS-v0.1.0-BananaOS-aarch64.zip
```

A simulated normal game exit tests return to the picker and checks the active r20 environment. The test restores the real runtime and ends at the expected graphics initialization failure on virtio-gpu. Confirm rendering, audio, controls, saves and long sessions on real RG DS Plus hardware before release.
