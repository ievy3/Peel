# Peel 3DS · r20 hardware test

This local prototype targets the RG DS Plus running stock BananaOS 0.7.0. It is a manual installation for testing ahead of Store submission. The ZIP contains the r20 frontend, Azahar core, patched Mesa, a standalone picker and a small 3DSX input test. It contains no commercial games.

## Try it on a handheld

1. Back up any existing `peel` and `3ds-dev` data on the system card. The r20 launcher reuses existing saves, settings and caches.
2. With the device off, extract the ZIP into the root of the **data partition** on the first card. Merge the `store` folder with the existing one. Keep all other apps. The tile should be at `store/tiles/Peel 3DS.sh`.
3. Optionally place your own decrypted games or homebrew in `roms/3ds` on either card. The picker scans that folder and up to seven levels of subfolders when it opens. It ignores hidden files, symlinks and Pocket Native scripts.
4. Open **Apps → Peel 3DS**. Move with the D-pad, jump with L/R, launch with A or Start, and go back with B. First run **Display & input test**. The top screen should count A presses and the bottom screen should report touch coordinates. Press F + Start to quit.
5. Check `peel/standalone.log` for the selected path and `peel/last.log` for frontend diagnostics. A low-memory exit is recorded in `peel/guard.log`. The package leaves kernel memory settings and the system graphics stack unchanged.

To remove this prototype, delete only `store/tiles/Peel 3DS.sh`, `store/tiles/media/box/Peel 3DS.png` and `store/apps/peel3ds/`. Keep `peel/` and `3ds-dev/` for your saves.

## Build from pinned inputs

Use Linux with Bash, Python 3, pkg-config, an AArch64 C++17 cross compiler, arm64 development packages for FreeType, libdrm and libpng, and devkitPro's 3DS toolchain with libctru and 3dsxtool. The default compiler and pkg-config paths follow Debian multiarch. Override `CXX`, `PKG_CONFIG_LIBDIR` and `DEVKITPRO` if needed.

- Get `peel-8.6-runtime.tar.gz` from [PeeledOS v8.6](https://github.com/ievy3/PeeledOS/releases/tag/v8.6). The build checks its SHA-256 and verifies the frontend, core and Mesa against the included manifest. See the same release for the corresponding source archive and patch history.
- Use [BananaLinux v0.7.0](https://github.com/Bananalinux/BananaLinux/tree/4df49ae946516692c83afaf2ac7fa9eef74c97d3) for the panel, input, colour and text rendering sources. Its license is included alongside the r20 notices.

From the repository root run

```sh
bash test-device/build.sh /path/to/peel-8.6-runtime.tar.gz /path/to/BananaLinux Peel-3DS-r20-stock-test.zip
```

## Verify the handoff

An optional integration test uses a **disposable stock QEMU fixture** with files named `Image`, `card.img` and `ssh-key`. The fixture needs a configured 0.7.0 data partition with no games, root SSH access using that key and two virtual outputs. The test uses snapshot mode, installs the ZIP inside the VM, runs the stock Store launcher and drives the picker through virtual key presses. It writes screen captures and logs to a temporary directory.

```sh
bash test-device/smoke-vm.sh /path/to/qemu-stock Peel-3DS-r20-stock-test.zip
```

The test ends at the expected graphics initialization failure on virtio-gpu. Confirm rendering, audio, controls, saves and long sessions on real RG DS Plus hardware before release.
