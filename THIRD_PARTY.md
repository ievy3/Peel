# Peel · Credits and source guide

[English](README.md) · [한국어](README.ko.md) · [简体中文](README.zh-CN.md) · [Pre-release](https://github.com/ievy3/Peel-3DS/releases/tag/v0.3.0) · [Supplemental notices](vendor/THIRD-PARTY-NOTICES.txt)

## Peel 3DS v0.3.0 · Peel r35net.1-0300

The [corresponding source archive](https://github.com/ievy3/Peel-3DS/releases/download/v0.3.0/Peel-3DS-v0.3.0-source.tar.gz) includes the modified Azahar RF core, vendored libraries, game frontend, Zest, library UI, build scripts and license files. The combined core is distributed under GNU GPL version 3. Retain individual copyright notices and license terms.

- The [r35net patches](test-device/r35net/BUILD.md) add local rooms, protect state loads during wireless sessions, support image and tag input, reduce texture copies in cutscenes and compile GPU geometry shader programs in the background. The 0.2.11 patches reclaim unused JIT code, clear stale texture bindings and improve Download Play discovery. OpenGL uses Mesa. The [Vulkan driver](drivers/vulkan/driver/licenses/SOURCES.txt) has its own notices and corresponding sources in the archive under `vulkan-driver/`.
- The [r34 patches](docs/archive/r34/BUILD.md) keep video clock control active during fast-forward and add optional normal-speed audio. Both cores use the same save format.
- The [r31 core patch](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r31/core-r31.patch) adds GPU geometry shader support. It builds on the [r30 changes](test-device/r30/README.md) for plugin loading, diagnostics and shadow rendering.
- [XJChan](https://github.com/ievy3/Peel-3DS/pull/20) contributed the original shared font patch. Peel adds [per-game selection and validation](test-device/r29/README.md).
- [OpenDSP v1.3.1](https://github.com/Cellenseres/OpenDSP/tree/f115ee7564f1d09a3110bda4bdbd70a8d4cb7a63) by Cellenseres provides the optional, unmodified `firmware/opendsp.cdc`. Its [BSD 2-Clause notice](vendor/OpenDSP-LICENSE.txt) also ships in `runtime/licenses/`.
- The [r21 patch notes](test-device/changes/README.md) trace the AArch64 PICA JIT, Dynarmic, scheduler and save I/O backports.
- Peel adapted the RF [vertex shader key](https://github.com/rfandango/azahar-rf/commit/5fc2a8a3322c7ec23bc0670575b52579e3102288) and [W depth](https://github.com/rfandango/azahar-rf/commit/f708dbf09b93a729e93661dc4fc88e0458bd6953) changes for its GLES renderer. The [r22 notes](test-device/r22/README.md) describe the changes and tests.
- Peel added bottom-screen tracking and composition reuse, diagnostic counters and profile selection on top of Azahar’s existing mod readers. [RF also has a mod manager](https://github.com/rfandango/azahar-rf/commit/19994baa14639c14492835c72a918df89d46738f). Peel’s picker reads the same settings as the pause menu. Its tones are synthesized by [sound.h](src/library/sound.h). The audio output follows BananaLinux’s ALSA routing and speaker startup behavior.

- The [in-app updater](test-device/update.py) uses BananaOS Python 3 and curl to check GitHub releases. The [r27 patch](docs/archive/r27/README.md) checks profile headers and sets the 3DS language at startup. The [r26 patches](test-device/r26) add render counters and change how Panfrost allocates GPU buffers. The [r25.3 patch](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r25.3/fastforward-r25.3.patch) changes audio timing during fast-forward and handles repeated guest faults and log entries. The [r25.2 changes](test-device/r25.2) add memory and renderer improvements, exit reporting and the unencrypted title installer. The distribution patch excludes the HTTP credential fallback and requires a matching DLC ticket and content hashes. QR codes use [Nayuki’s generator](vendor/qrcodegen.py) under the MIT license.
- The [save state port](test-device/state) adapts Peel’s experimental r20 streaming format to r24u. It uses the existing Azahar RF serialization hooks, Boost archives, Zstandard and xxHash. The archive contains the implementation and notices.
- The [r29 core patch](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r29/core-r29.patch) adds reuse of compiled vertex shaders. The [Mesa cache patch](test-device/r29/mesa-cache-r29.patch) skips unnecessary file lookups and reduces compression work. Apply each after its r28 counterpart. See the [r29 build instructions and checksums](test-device/r29/README.md).
- The [r28 core patch](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/r28/core-r28.patch) writes shader caches in the background. Apply the [r28 driver patch](test-device/r28/mesa-draw-link-r28.patch) after the r26 pool patch for Panfrost shader variant reuse. See the [build sequence and checksums](test-device/r28/README.md).
- The keyboard includes a small offline [Pinyin table](test-device/play-card/build-pinyin.py) generated from Unicode Unihan 17.0. See the [Unicode license](vendor/Unicode-License.txt).
- The [r24u changes](test-device/r24u) pair general fragment shaders and shader lookahead with a Mesa vertex shader pass. The v0.2.10 archive includes the Mesa headers, patches and notices. The [Mesa guide](drivers/mesa/README.md) builds the driver from the upstream commit and all ten patches. For the earlier route, apply the [r26 pool patch](test-device/r26/mesa-pool-r26.patch) to the Mesa sources in the [v0.1.4 source asset](https://github.com/ievy3/Peel-3DS/releases/download/v0.1.4/Peel-3DS-v0.1.4-source.tar.gz). See the [verified extraction script](test-device/r25.2/mesa-source.py). The drivers up to v0.2.10 kept the build ID of v0.1.2.
- Peel's [Play Card](test-device/play-card) adds local history, manual A/B tests and reversible recommendations. The optional automatic scale variant adds the dynamic patch and controller to the same r35net source. Fixed mode uses the state-enabled r35net core.
- The built-in cheat database `runtime/cheats.db` is derived from [Sharkive](https://github.com/FlagBrew/Sharkive/tree/aeab5fd3b001ed22c013efd1a02b092575d825ed) by FlagBrew and the Sharkive contributors (`3ds/`, GPL-3.0). Modified by the Peel project (normalised, corrected, extended and filtered); last modified 2026-12-19; changes listed in [cheats/metadata/CHANGELOG.md](cheats/metadata/CHANGELOG.md); source and generator in [cheats/](cheats) of Peel-3DS-<tag>-source.tar.gz. The [GPLv3 text](vendor/Sharkive-GPL-3.0.txt) ships as `runtime/licenses/Sharkive-GPL-3.0.txt`. See [cheats/CREDITS.md](cheats/CREDITS.md).

## Historical package · v0.1.0

The original standalone BananaOS AArch64 package used Peel r20. The [original ZIP](https://github.com/ievy3/Peel-3DS/releases/download/v0.1.0/Peel-3DS-v0.1.0-BananaOS-aarch64.zip) contains 12 notice files under `store/apps/peel3ds/runtime/licenses/`. Read them together with the supplemental notices above. The original ZIP predates that supplement. The current [packaging script](test-device/build.sh) includes it in the same folder. Packages no longer copy files from this ZIP. The same font, artwork, input test and 12 notices come from the [pinned asset list](test-device/assets/README.md), with the origin of each file.

**Correction to the original manifest.** The `core_upstream` field in the original `peel-runtime.json` says `GPL-2.0-or-later`. The archived `core/src/core/core.cpp` header specifies GPL version 3 or later. The archived `core/LICENSE.txt` and the ZIP’s `Azahar.txt` contain identical GPLv3 text. Current packaging points to the source headers and notices. Each component retains its own terms.

## License guide

Peel’s own code (frontend, library, launcher, updater, packaging, build and test scripts) is licensed under the GNU GPL version 3 or, at your option, any later version. See [LICENSE](LICENSE). A file that states other terms keeps them. The components below keep their own terms. This grant does not cover the original artwork.

| Component | Terms and where to read them |
| --- | --- |
| Modified Azahar RF core | The ZIP includes `Azahar.txt` ([GPLv3](https://opensource.org/license/gpl-3.0)). From v0.3.0 it also includes the GPLv2 text in `Azahar-GPL-2.0.txt` for the parts that state GPL-2.0-or-later. In v0.2.10 and v0.2.11 that file held the GPLv3 text by mistake. Check individual headers. For example, `src/core/core.cpp` states GPL-3.0-or-later, while the [r20 GS Fast Emit header](https://github.com/ievy3/PeeledOS/blob/v8.6/tools/peeledos/v8.6/core/core-8.4-to-8.6.patch#L2364-L2623) states GPL-2.0-or-later. The [source guide below](#finding-the-sources-for-the-release) links the base, changes and build scripts. |
| BananaLinux UI code, SMDH reader, ROCKNIXDS RndsRaster and libretro API header | MIT. See `BananaLinux.txt`, `PeeledOS-LICENSE.txt` and the [supplement](vendor/THIRD-PARTY-NOTICES.txt) for the ROCKNIXDS and RetroArch team notices. The header’s license applies to that header. |
| Mesa 26.3.1 and Panfrost | Mostly MIT. Check `Mesa-license.rst`, the source file SPDX identifiers and the `mesa/licenses/` directory in the r14 archive. |
| Qualcomm SGSR 1 and Zstandard | BSD-3-Clause notices in `snapdragon-gsr.txt` and `ZSTD-LICENSE.txt`. |
| Noto Sans KR, Inter, Fusion Pixel and related fonts | SIL OFL 1.1 and additional font-specific permissions. See [Fonts](#fonts). |
| libctru, SoundTouch and FAAD2 | libctru uses zlib-style terms. SoundTouch specifies LGPL-2.1-or-later and FAAD2’s decoder specifies GPL-2.0-or-later. See the [supplement](vendor/THIRD-PARTY-NOTICES.txt) for texts and acknowledgments, including Newlib and the LibreSSL/OpenSSL components. |
| Built-in cheat database (Sharkive data) | GPL-3.0. See `Sharkive-GPL-3.0.txt`, [cheats/CREDITS.md](cheats/CREDITS.md) and [cheats/README.md](cheats/README.md). The `cheats/tools` scripts are GPL-3.0-or-later. |

## What changed in Peel r20

Noctil Patchworks adapted [Azahar RF `249b6c58e719dddc5a4aad1b5d2d432047e42320`](https://github.com/rfandango/azahar-rf/tree/249b6c58e719dddc5a4aad1b5d2d432047e42320) for Linux and OpenGL ES on the RG DS Plus. The **v0.1.0** release of **12 December 2026** includes the resulting r20 core. The SHA-256 hashes of `azahar_libretro.so`, `peel` (Zest Light) and `mesa/libgallium-26.3.1.so` in the installation ZIP match the [v8.6 manifest](https://github.com/ievy3/PeeledOS/blob/v8.6/tools/peeledos/peel-runtime.json). The standalone launcher uses app-local libraries and settings, and leaves kernel memory configuration to BananaOS.

| Comparison | Modified | Added | Omitted |
| --- | ---: | ---: | ---: |
| Core `src/` | 93 | 17 | 1 |
| Of those, `src/video_core/` | 67 | 13 | 0 |

**How to reproduce the counts.** Export `src/` from the pinned upstream commit with `git archive`. Compare each file’s relative path and SHA-256 with `core-8.6-src-tree.sha256` in the [r20 source archive](https://github.com/ievy3/PeeledOS/releases/download/v8.6/peel-8.6-source.tar.gz). The baseline has 1,863 files and the manifest lists 1,879. The one omitted path is the optional built-in key header. The build disables `ENABLE_BUILTIN_KEYBLOB`. These are source differences, including diagnostics and inactive backends. They do not count optimizations or measure speed.

**Driver comparison.** Count each destination path once across the six patches listed under `mesa.patches` in the manifest. They touch 28 files, including 17 under `src/gallium/drivers/panfrost/`. The patches cover [shader reuse and NIR caching](https://github.com/ievy3/PeeledOS/blob/v8.6/tools/peeledos/mesa-26.3.1-panfrost.patch), [buffer mappings and GL threading](https://github.com/ievy3/PeeledOS/blob/v8.6/tools/peeledos/r14/mesa-bocache-glthread.patch), [index ranges](https://github.com/ievy3/PeeledOS/blob/v8.6/tools/peeledos/v8.1/mesa/mesa26-glthread-keep-index-range.patch), [job overlap](https://github.com/ievy3/PeeledOS/blob/v8.6/tools/peeledos/v8.2/mesa/mesa26-panfrost-jm-overlap.patch) and [the two r20 queue and fence patches](https://github.com/ievy3/PeeledOS/tree/v8.6/tools/peeledos/v8.6/mesa).

**Geometry shaders.** [Citra documented PICA200 geometry shaders in 2017](https://citra.azahar-emu.org/entry/citra-progress-report-2017-september/). The [Azahar RF pipeline](https://github.com/rfandango/azahar-rf/blob/249b6c58e719dddc5a4aad1b5d2d432047e42320/src/video_core/pica/geometry_pipeline.cpp#L320-L384) already invokes the shader. Peel’s [GS Fast Emit implementation](https://github.com/ievy3/PeeledOS/blob/v8.6/tools/peeledos/v8.6/core/core-8.4-to-8.6.patch#L2364-L2623) precomputes the output mapping for the draw and streamlines triangle submission. The r20 launcher sets `PEEL_PICA_GS_FASTEMIT=1`. A separate diagnostic mode compares the fast path against the original path. This is an optimization of the output stage. It does not move the entire guest geometry shader onto the host GPU.

## People and projects

| Contribution | Credits and provenance |
| --- | --- |
| Peel development | [Noctil Patchworks (@ievy3)](https://github.com/ievy3) developed the RG DS Plus port, core and Mesa changes, dual-screen frontend, standalone library, settings, launcher integration and input test, and created the orange artwork. [Earlier credits](https://github.com/ievy3/PeeledOS/blob/v8.6/tools/peeledos/credits.txt) use the short name **Noctil** for the same developer. |
| 3DS emulation | The Citra and [Azahar](https://github.com/azahar-emu/azahar) contributors and [rfandango’s Azahar RF](https://github.com/rfandango/azahar-rf). Peel modifies the libretro core for the handheld. The [libretro](https://github.com/libretro/libretro-common) API header credits the RetroArch team, 2010–2023. |
| Dual-screen interface | The [Peel frontend and pause menu](https://github.com/ievy3/PeeledOS/tree/v8.6/tools/peeledos/v8.6/peel) and [SMDH reader](https://github.com/ievy3/PeeledOS/blob/v8.6/ui/src/rom3ds_icon.cpp) come from PeeledOS. [BananaLinux](https://github.com/Bananalinux/BananaLinux/tree/4df49ae946516692c83afaf2ac7fa9eef74c97d3) by JorreFog and the Banana contributors supplies display, input and colour handling and [ROCKNIXDS](https://github.com/Bananalinux/ROCKNIXDS) Pixel’s RndsRaster. Its [MIT notice](https://github.com/Bananalinux/ROCKNIXDS/blob/main/LICENSE) is in the supplement. See `BananaLinux.txt`, `PeeledOS-LICENSE` and `PeeledOS-LICENSE.txt`. |
| Duo Lite version | Runs and is tested on [BananaOS Duo](https://github.com/dj5927/BananaLinux-Duo) by [@dj5927](https://github.com/dj5927). The display code builds on the [Duo Lite port](https://github.com/rzrbld/bananaos_duo/tree/3abcbcdd57b2da5f85d7cf4a56ed97a124f7d90d) by [@rzrbld](https://github.com/rzrbld), under the MIT license. Its notice ships as `BananaOS-Duo-Lite.txt`. See the [Duo Lite guide (Korean)](platforms/duolite/README.ko.md). |
| Graphics | [Mesa](https://www.mesa3d.org/) and Panfrost contributors. The private 26.3.1 build includes Gallium, EGL, GBM and OpenGL ES libraries. See `Mesa-license.rst` and the individual driver source files. [Snapdragon Game Super Resolution 1](https://github.com/ievy3/PeeledOS/tree/v8.6/tools/peeledos/sgsr) is adapted from Qualcomm Innovation Center, Inc. See `snapdragon-gsr.txt`. |
| Frame generation | [Zest Light](https://github.com/ievy3/PeeledOS/tree/v8.6/tools/peeledos/zest) is Peel’s top-screen interpolation implementation. Its design was inspired by Lossless Scaling. |
| Icons and compression | [Zstandard](https://github.com/facebook/zstd), Meta Platforms, Inc. and affiliates. The picker statically links libzstd for compressed icons. See `ZSTD-LICENSE.txt`. |
| Homebrew input test | [probe.c](test-device/probe.c), built with [build-probe.sh](test-device/assets/build-probe.sh), uses [devkitPro](https://devkitpro.org/), devkitARM, [Newlib 4.6.0](https://github.com/devkitPro/newlib/blob/57bd8e1ade3cf46d2e61a72516ac8bfaf8fdfd62/COPYING.NEWLIB), [libctru](https://github.com/devkitPro/libctru/tree/v2.7.0) and [3dsxtool](https://github.com/devkitPro/3dstools). |
| System dependencies | BananaOS provides FreeType, libpng, libdrm, ALSA, zlib, the system loader and the C, C++ and GCC runtime libraries. See [BananaLinux’s component credits](https://github.com/Bananalinux/BananaLinux/blob/v0.7.0/THIRD_PARTY.md) for the host OS. |

### Fonts

- The ZIP ships a weight-600 subset of **Noto Sans KR**. Adobe, 2014–2021. See `NotoSansKR-OFL.txt` and the [vendored font](vendor/NotoSansKR-600.ttf).
- The interface loads **[Inter](https://github.com/rsms/inter)** by Rasmus Andersson and contributors and **[Fusion Pixel](https://github.com/TakWolf/fusion-pixel-font)** by TakWolf from BananaOS. The Peel frontend source also contains baked glyphs. Inter’s notice is in the [system font directory](https://github.com/Bananalinux/BananaLinux/tree/v0.7.0/ui/assets/banana/fonts).
- The ZIP’s `fusion-pixel-licenses/` contains `OFL.txt`, `ark-pixel-OFL.txt`, `cubic-11-OFL.txt` and `galmuri-LICENSE.txt`. These credit Fusion Pixel, Ark Pixel, Cubic 11, JF Dot M+H 12, the M+ Fonts Project, M+ Bitmap Fonts by COZ and Galmuri by Lee Minseo.

### Core dependencies

The [supplement](vendor/THIRD-PARTY-NOTICES.txt) collects notices from the core source tree and associated upstream projects. It covers the following groups, including headers and build inputs. The source archive also contains optional backends that this build disables.

- **CPU, memory and data** — Dynarmic, mcl, oaknut, Boost, robin-map, {fmt}, Crypto++, microtar, xxHash, Zstandard and JSON for Modern C++.
- **Graphics** — DDS-KTX, glad, Khronos platform headers, LodePNG and nihstro.
- **Audio** — Teakra, SoundTouch by Olli Parviainen and FAAD2 by M. Bakker and Nero AG.
- **Network and platform** — ENet, cpp-httplib, LibreSSL, OpenSSL, SSLeay and Feral Interactive’s GameMode client header.
- **System archives** — [B3n30/citra_system_archives](https://github.com/B3n30/citra_system_archives/tree/0baa5f5773432f04e3e671859780ded965c4248c) generates the replacement archives described in `core/externals/open_source_archives/Readme.md`. Its font inputs include GNU Unifont.

Code from FAAD2 is copyright (c) Nero AG, www.nero.com

This product includes software developed by the OpenSSL Project for use in the OpenSSL Toolkit. (http://www.openssl.org/)

This product includes cryptographic software written by Eric Young (eay@cryptsoft.com). This product includes software written by Tim Hudson (tjh@cryptsoft.com).

### Achievements

The frontend contains the offline part of **[rcheevos](https://github.com/RetroAchievements/rcheevos)** by RetroAchievements.org, which evaluates the conditions of achievement sets, and the engine of **[Peel-Achievements](https://github.com/ievy3/Peel-Achievements)**. Both are under the MIT licence; the text for rcheevos is in the [supplement](vendor/THIRD-PARTY-NOTICES.txt). Peel does not connect to RetroAchievements and is not affiliated with it.

## GPU driver for the Vulkan renderer (0.3.0)

The app package includes three files that keep their own licences: `libmali.so.1`, Arm's proprietary Mali userspace driver, unchanged, under Arm's [End User Licence Agreement](drivers/vulkan/driver/licenses/Mali-EULA.txt); `mali_kbase.ko`, the Mali kernel driver, under GPL-2.0; and `libvulkan.so.1`, the Khronos Vulkan loader, under Apache-2.0. [SOURCES.txt](drivers/vulkan/driver/licenses/SOURCES.txt) lists the origin of each. The source of the kernel driver and the loader is in `vulkan-driver/` of the release's source archive.

Starting with 0.3.5 it also includes `libvulkan_malisx2.so`, the [MaliSX2](https://github.com/bmdhacks/malisx2) Vulkan driver by ARMSX2 and bmdhacks with parts of Mesa, under the MIT licence and with [Peel's changes](patches/malisx2/README.md). [LICENSES.txt](drivers/vulkan/malisx2/LICENSES.txt) has its sources and the licences of all parts.

## Android beta

The APK also includes the NDK's C++ library `libc++_shared.so`, under Apache-2.0 with LLVM exceptions, FreeType and libpng under their own licences, and [libadrenotools](https://github.com/bylaws/libadrenotools) with linkernsbypass by Billy Laws, under the BSD 2-Clause licence. Its Vulkan core contains glslang, SPIRV-Tools, sirit, Vulkan Memory Allocator and the Vulkan headers. The licence texts are in the APK under `assets/app/runtime/licenses/`. The APK contains no GPU driver. The release's Android source archive has the source of all parts.

## Finding the sources for the release

Follow the [build instructions](test-device/README.md#build-from-pinned-inputs) with the [v0.2.10 archive](https://github.com/ievy3/Peel-3DS/releases/download/v0.2.10/Peel-3DS-v0.2.10-source.tar.gz) and [v0.2.11 app tree](https://github.com/ievy3/Peel-3DS/tree/v0.2.11/test-device). The [v0.1.0 tree](https://github.com/ievy3/Peel-3DS/tree/v0.1.0/test-device) contains the original input test, artwork packaging and build instructions.

The following source chain documents the earlier r20 runtime and the Mesa base used before the r24u patch. Start with the base and apply the incremental updates in order.

| Step | Source archive | What to use |
| --- | --- | --- |
| 1 | [v8.0 · Peel r14](https://github.com/ievy3/PeeledOS/releases/download/v8.0/Peel-r14-source.tar.gz) | `BUILD.md`, `core/`, `mesa/`, `peel/`, build scripts, third-party sources and their license files. |
| 2 | [v8.1](https://github.com/ievy3/PeeledOS/releases/download/v8.1/peel-8.1-source.tar.gz) | r14 → 8.1 |
| 3 | [v8.2](https://github.com/ievy3/PeeledOS/releases/download/v8.2/peel-8.2-source.tar.gz) | 8.1 → 8.2, including driver changes |
| 4 | [v8.3](https://github.com/ievy3/PeeledOS/releases/download/v8.3/peel-8.3-source.tar.gz) | 8.2 → 8.3 |
| 5 | [v8.4](https://github.com/ievy3/PeeledOS/releases/download/v8.4/peel-8.4-source.tar.gz) | 8.3 → 8.4 |
| 6 | [v8.6 · Peel r20](https://github.com/ievy3/PeeledOS/releases/download/v8.6/peel-8.6-source.tar.gz) | Follow `README-SOURCE.md` for the 8.4 → 8.6 core patch, Mesa queue and fence patches, and final frontend with Zest Light. |

See the [patch index](https://github.com/ievy3/PeeledOS/tree/v8.6/tools/peeledos/v8.6) and `runtime/peel-runtime.json` for build identifiers and hashes. The upstream version numbers in this table identify source inputs. The standalone app uses its own version number.

Peel 3DS is an independent project. Nintendo and Nintendo 3DS are trademarks of Nintendo. References to upstream projects and trademarks imply no endorsement.
