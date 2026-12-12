<p align="center"><strong>English</strong> · <a href="README.ko.md">한국어</a> · <a href="README.zh-CN.md">简体中文</a></p>

<p align="center">
  <a href="assets/logo.png"><img src="assets/logo.png" width="256" height="256" alt="Peel 3DS lettering inside a peeled orange"></a>
</p>

<h1 align="center">Peel 3DS</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/current-release.svg" alt="Current release"></a>
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/github-downloads.svg" alt="Total GitHub release asset downloads"></a>
</p>

<p align="center">A standalone Nintendo 3DS emulator designed to run efficiently on devices with limited RAM, such as the RG DS Plus.</p>

<p align="center"><strong>In development</strong> · Testing Peel r20 for the RG DS Plus on stock BananaOS 0.7.0 ahead of its first App Store release.</p>

Peel 3DS pairs the Azahar emulation core with the Peel dual-screen frontend. The RG DS Plus build uses OpenGL ES to render the upper and lower 3DS views on the handheld’s two screens.

<p align="center">
  <a href="assets/bananaos-home-mockup.png"><img src="assets/bananaos-home-mockup.png" width="46%" alt="Dual-screen BananaOS home menu with the Peel 3DS app tile highlighted"></a>
  <a href="assets/peel-display-test-pause-menu.png"><img src="assets/peel-display-test-pause-menu.png" width="46%" alt="Peel 3DS in-game pause menu with Screen fit set to Half-way"></a><br>
  <em>Mockups of the BananaOS home screen (left) and the Peel 3DS in-game pause menu (right).</em>
</p>

## Emulator and release builds

The standalone prototype is based on **Peel r20**. Automatic frame skipping is enabled by default.

On the RG DS Plus, r20 pairs a modified Azahar core with a patched build of Mesa 26.3.1’s Panfrost userspace driver. Peel loads this driver for its own process. The patches let it reuse vertex shaders and CPU mappings for cached GPU buffers.

Peel supports adjustable internal resolution, upper-screen scaling and optional frame generation.

## Game compatibility

Peel r20 accepts decrypted dumps of your own Nintendo 3DS games.

Open **Apps → Peel 3DS** to browse `roms/3ds` on either SD card. The prototype lists `.3ds`, `.cci`, `.cxi`, `.3dsx` and `.zcci` files. An included homebrew test lets you check both screens and input without adding a game. [Test build notes](test-device/README.md)

**Memory on stock BananaOS 0.7.0.** On the RG DS Plus, the stock kernel disables swap and zram, so installing the app cannot enable compressed swap. Games with high memory usage may run out of memory during long sessions. Game compatibility on stock hardware is still under test. [Stock kernel configuration](https://github.com/Bananalinux/BananaLinux/blob/v0.7.0/buildroot/board/rgds/linux-banana.fragment#L177-L180)

## Credits

- [Azahar](https://github.com/azahar-emu/azahar) provides the Citra-derived Nintendo 3DS emulation core.
- [PeeledOS](https://github.com/ievy3/PeeledOS) is where the Peel dual-screen frontend was developed.
- [BananaOS](https://github.com/Bananalinux/BananaLinux) provides the handheld operating system and App Store.
