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

Peel 3DS pairs the Azahar emulation core with the Peel frontend developed for PeeledOS. The RG DS Plus build uses OpenGL ES to render the upper and lower 3DS views on the handheld’s two screens.

<p align="center">
  <a href="assets/bananaos-home-mockup.png"><img src="assets/bananaos-home-mockup.png" width="320" alt="Dual-screen BananaOS home menu with the Peel 3DS app tile highlighted"></a><br>
  <em>Mockup of Peel 3DS selected on the BananaOS home screen.</em>
</p>

## Availability

The first release is in development for the Anbernic RG DS Plus, with distribution planned through the BananaOS App Store. To try the existing emulator on an RG DS Plus today, see the [PeeledOS guide to playing 3DS games](https://github.com/ievy3/PeeledOS#play-3ds-games-with-peel).

## Emulator and release builds

The App Store edition will use the latest stable Peel runtime available at release time. The standalone build currently under test uses **Peel r18**, the runtime shipped in the [PeeledOS v8.5 prerelease](https://github.com/ievy3/PeeledOS/releases/tag/v8.5).

On the RG DS Plus, r18 pairs a modified Azahar core with a bundled Mesa Panfrost driver. It supports adjustable internal resolution, upper-screen scaling and optional frame generation. [Peel r18 settings](https://github.com/ievy3/PeeledOS/blob/v8.5/tools/peeledos/peel-runtime.json)

## Game compatibility

The current PeeledOS version loads decrypted dumps of your own 3DS games from `roms/3ds/`.

**Memory on stock BananaOS 0.7.0.** On the RG DS Plus, the stock kernel disables swap and zram, so installing the app cannot enable compressed swap. PeeledOS enables zram by default. A game that runs there may run out of memory on stock BananaOS, especially during a long session. Game compatibility on stock hardware is still under test. [Stock kernel configuration](https://github.com/Bananalinux/BananaLinux/blob/v0.7.0/buildroot/board/rgds/linux-banana.fragment#L177-L180)

## Credits

- [Azahar](https://github.com/azahar-emu/azahar) provides the Citra-derived Nintendo 3DS emulation core.
- [PeeledOS](https://github.com/ievy3/PeeledOS) is where the Peel dual-screen frontend was developed.
- [BananaOS](https://github.com/Bananalinux/BananaLinux) provides the handheld operating system and App Store.
