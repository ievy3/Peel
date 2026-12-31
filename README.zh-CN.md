<p align="center"><a href="README.md">English</a> · <a href="README.ko.md">한국어</a> · <strong>简体中文</strong></p>

<p align="center"><a href="assets/logo.png"><img src="assets/logo.png" width="180" height="180" alt="剥开的橘子上印有 Peel 字样"></a></p>

<h1 align="center">Peel</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel/releases"><img src="assets/current-release.svg" alt="最新版本"></a>
  <a href="https://github.com/ievy3/Peel/releases"><img src="https://img.shields.io/github/downloads/ievy3/Peel/total?label=GitHub%20Downloads&amp;color=176da3&amp;cacheSeconds=3600" alt="GitHub 发布附件累计下载次数"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPL--3.0--or--later-167645" alt="Peel 许可证 GPL-3.0-or-later"></a>
</p>

<p align="center">一款独立的 Nintendo 3DS 模拟器，支持 Anbernic RG DS series，并为 Retroid Pocket Duo Lite 以及 Android 手机和双屏掌机提供测试版。</p>
<p align="center"><sub>Peel 是独立项目，与任天堂无关联。Nintendo 3DS 是任天堂的商标。</sub></p>

## 选择你的设备

| 设备 | 系统 | 支持状态 | 下载 |
| --- | --- | --- | --- |
| Anbernic **RG DS Plus** | BananaOS 0.7.0、0.8.0 或 0.8.1 | **正式版。** 已在实机上测试 | [ZIP](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-3DS-v0.3.5-BananaOS-aarch64.zip) · [安装方法](#rg-ds-series) |
| Anbernic **RG DS** | BananaOS 0.7.0、0.8.0 或 0.8.1 | 实验性支持，仅在软件环境下验证了 640×480 布局 | [ZIP](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-3DS-v0.3.5-BananaOS-aarch64.zip) · [安装方法](#rg-ds-series) |
| Retroid Pocket **Duo Lite** | 从 SD 卡启动的 Duo Lite 版 BananaOS | 测试版，已在一台设备上测试 | [ZIP](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-DuoLite-v0.3.5-beta1.zip) · [安装方法](#duo-lite测试版) |
| **Android** 手机或双屏掌机 | Android 9 或更新版本、64 位 ARM、OpenGL ES 3.2 | 测试版，已在 LG V50 和 AYN Thor 上测试 | [APK](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-Android-v0.3.5-beta1.apk) · [安装方法](#android测试版) |

Duo Lite 版安装包不支持 Retroid Pocket Duo 和 Lite Plus。

<p align="center">
  <a href="assets/screenshots/v0.3.1/library-rally-top-zh-cn.png"><img src="assets/screenshots/v0.3.1/library-rally-top-zh-cn.png" width="48%" alt="Peel 游戏库中展示八款虚构游戏，当前选中 Night Rally"></a>
  <a href="assets/screenshots/v0.3.1/resume-top-zh-cn.png"><img src="assets/screenshots/v0.3.1/resume-top-zh-cn.png" width="48%" alt="Night Rally 的快速继续说明，退出时保存，下次启动时自动继续"></a>
  <br>
  <a href="assets/screenshots/v0.3.1/library-rally-bottom-zh-cn.png"><img src="assets/screenshots/v0.3.1/library-rally-bottom-zh-cn.png" width="48%" alt="触摸屏上可启动 Night Rally、调整分辨率和上屏显示方式"></a>
  <a href="assets/screenshots/v0.3.1/resume-bottom-zh-cn.png"><img src="assets/screenshots/v0.3.1/resume-bottom-zh-cn.png" width="48%" alt="游戏工具中的快速继续已设为自动继续"></a>
</p>

<p align="center">RG DS series 上的 Peel v0.3.1 · 在左侧游戏库中选择游戏，依次按 <kbd>F</kbd> 和 <kbd>↓</kbd> 打开右侧的游戏工具，将“快速继续”设为“自动继续”。<br><sub>八款游戏均为虚构示例，图标由 AI 生成。安装包不含游戏。</sub></p>

<details><summary>查看快捷设置</summary>

<p align="center">
  <a href="assets/screenshots/v0.3.1/fit-top-zh-cn.png"><img src="assets/screenshots/v0.3.1/fit-top-zh-cn.png" width="48%" alt="上屏预览保持原始比例时画面上下的留白"></a>
  <a href="assets/screenshots/v0.3.1/fit-bottom-zh-cn.png"><img src="assets/screenshots/v0.3.1/fit-bottom-zh-cn.png" width="48%" alt="快捷设置中选择保持比例的上屏显示选项"></a>
</p>
</details>

<details><summary>查看管理菜单</summary>

<p align="center">
  <a href="assets/screenshots/v0.3.1/manage-top-zh-cn.png"><img src="assets/screenshots/v0.3.1/manage-top-zh-cn.png" width="48%" alt="上屏显示 CIA 安装功能支持的内容类型"></a>
  <a href="assets/screenshots/v0.3.1/manage-bottom-zh-cn.png"><img src="assets/screenshots/v0.3.1/manage-bottom-zh-cn.png" width="48%" alt="管理菜单中的安装、诊断、金手指与存档管理快捷入口"></a>
</p>
</details>

## v0.3.5 更新内容

- 首次发布 **Android** 测试版。单屏设备可选择多种屏幕布局并使用触摸按键，双屏设备则在两个屏幕上各显示一个 3DS 画面。

RG DS series 的更新：

- 使用 **Vulkan** 时，首次进入新场景的停顿缩短。两种渲染器因存储卡较慢造成的停顿也有所减少。
- 可以为每款游戏选择 **Vulkan 驱动**：Arm 或 MaliSX2（测试）。不同驱动的游戏性能可能有差异。默认渲染器仍为 OpenGL ES。
- 修复开启 4:3 视野扩展后部分过场动画出现色带的问题。
- 需要主机 Mii 的游戏，即使没有创建过 Mii 也能运行。

[0.3.5 完整更新说明，含 Duo Lite 和 Android（英文）](https://github.com/ievy3/Peel/releases/tag/v0.3.5) · [上一版 · v0.3.4](https://github.com/ievy3/Peel/releases/tag/v0.3.4)

## 主要功能

- 在上屏浏览游戏，用下方触摸屏启动游戏、添加收藏或调整画面。
- 每款游戏都可以单独设置分辨率、上屏显示模式和模组。可用屏幕键盘输入文字。启用倾斜控制后，按住 **L2** 或 **R2** 并移动左摇杆即可模拟机身倾斜。
- 每款游戏有五个即时存档槽。开启快速继续后，可以从上次退出的位置继续游戏。请经常在游戏内保存进度，尤其是在退出前。
- 每款游戏都可以开启内置列表中的金手指，或添加自己的 Gateway 代码。Android 版暂不支持内置金手指。内置金手指默认关闭且不保证有效，请先备份存档。

### 各设备的差异

| | RG DS series | Duo Lite（测试版） | Android（测试版） |
| --- | --- | --- | --- |
| 屏幕 | 两个 | 两个 | 一个或两个 |
| 最高内部分辨率 | 2× | 3× | 6× |
| Vulkan 驱动 | Arm 或 MaliSX2（测试） | 系统驱动 | 系统驱动，高通设备也可安装自行下载的 ZIP |
| 更新 | 应用内更新 | 手动 | 手动 |
| CIA 安装、备份、内置金手指 | 支持 | 支持 | 暂不支持 |
| 存档和设置 | `peel/` | `peel-duolite/` | 内部存储的 `Peel/` |

所有设备的默认渲染器均为 OpenGL ES。

## 游戏设置分享

<p align="center"><a href="https://ievy3.github.io/Peel-Settings/?lang=zh-CN"><img src="assets/screenshots/settings/peel-settings.png" width="720" alt="Peel Settings · 分享游戏设置"></a></p>

按游戏名或标题 ID 搜索，选择设备并比较实测结果。找到合适的设置后，可以手动填入游戏的单独设置中。计划在[后续版本](https://github.com/ievy3/Peel/milestone/14)中加入在应用内下载和分享设置的功能。

[Peel Settings](https://ievy3.github.io/Peel-Settings/?lang=zh-CN) · [分享我的设置](https://github.com/ievy3/Peel-Settings/issues/new?template=share-settings-zh-cn.yml)

<a id="安装到-bananaos-070"></a>

<a id="安装到-bananaos"></a>

## 安装

### RG DS series

**从 v0.1.4 或更新版本升级**时，请连接 Wi-Fi，在 **X → 系统 → START** 中[检查更新](docs/guide.zh-CN.md#应用内更新)。如需测试版，请选择 **更新通道 → 测试版**，旧版本请开启 **包括预发布版**。

1. 从[发布页面](https://github.com/ievy3/Peel/releases/tag/v0.3.5)下载适用于 BananaOS 的 AArch64 安装 ZIP。关闭掌机，取出第一张 SD 卡。如果卡上有 `peel/` 或 `3ds-dev/` 目录，请先备份。
2. 将 ZIP 解压到**第一张卡的数据分区根目录**。合并已有的 `store/` 目录，只覆盖 Peel 文件。请保留 `store/tiles/` 中启动脚本的原文件名。
3. 将自己导出并解密的游戏或自制程序放入任意一张卡的 `roms/3ds/` 目录。安装包不含游戏或主机密钥。
4. 插回 SD 卡并开机，打开 [**Apps → Peel**](test-device/tile.png)，按 **A** 启动游戏。游戏库为空时，可选择 **自制软件 → 屏幕和按键测试** 测试按键和触屏。

首次启动后，刷新启动器即可在 **Apps → Peel** 中找到应用。自定义名称保持不变。

### Duo Lite（测试版）

仅适用于从 SD 卡启动的 Duo Lite 版 BananaOS。

1. 关闭掌机。如果卡上已有 `peel-duolite/` 目录，请先备份。
2. 将 Duo Lite 版 ZIP 解压到**系统卡的数据分区根目录**，并合并 `store/` 目录。
3. 将自己导出并解密的游戏或自制程序放入 `roms/3ds/`，然后在 BananaOS 中打开 **Peel**。如果没有显示，请先回到 BananaOS 主界面一次。

存档和设置保存在 `peel-duolite/`。应用不会检查更新。图形驱动使用系统自带的版本，不支持 PNG 边框。[详细说明（韩文）](platforms/duolite/README.ko.md)

### Android（测试版）

适用于 Android 9 或更新版本、支持 OpenGL ES 3.2 的 64 位 ARM 设备。目前仅在一部手机（LG V50）和一台双屏设备（AYN Thor）上测试过。

1. 安装 [APK](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-Android-v0.3.5-beta1.apk)，首次打开时允许访问文件。
2. 将自己导出并解密的游戏或自制程序放入内部存储或 SD 卡的 `roms/3ds/`。存档和设置保存在内部存储的 `Peel/`。
3. 游戏中用 **SCREEN** 按钮选择屏幕布局，用 **F** 按钮打开菜单。双屏设备或使用手柄时按钮会隐藏，触摸上方屏幕画面以外的区域即可显示。

在高通设备上，可在游戏库的 **SCREEN → GPU driver** 中安装自行下载的 Vulkan 驱动 ZIP。应用不会检查更新，掌机版的部分功能尚未提供。[详细说明（韩文）](docs/android.ko.md)

<details><summary>验证下载的文件 · SHA-256</summary>

RG DS series：`5ec52825e24353aefb36c386c36178e205f269e05ae53b28a00002408fa34776`

其他文件：[Duo Lite](https://github.com/ievy3/Peel/releases/download/v0.3.5/SHA256SUMS-DuoLite) · [Android](https://github.com/ievy3/Peel/releases/download/v0.3.5/SHA256SUMS-Android)

</details>

## Mii 设置（v0.3.2）

Peel 不附带 Mii Maker 或主机系统文件。请使用自己合法取得的文件。Android 测试版暂时无法导入系统文件。

1. 要正常显示 Mii 的脸部，请将一个标题 ID 为 `0004009B00010202` 的未加密 `.app` 文件（如 `00000000.app`）放入 SD2 的 `peel/mii/` 目录（Duo Lite 为 `peel-duolite/mii/`）。
2. 在游戏库按 **X** 打开全局设置。进入 **系统 → Mii → 导入系统文件**，选择 **Mii 脸部数据**，按 **X**，确认状态显示为 **已安装**。
3. 要创建或编辑 Mii，还需将已解密的 `MiiMaker.cxi` 放入任意一张卡的 `roms/3ds/` 目录。重新打开 Peel，选择 **系统 → Mii → Mii Maker**。

如需通过 `system.zip` 安装，请参阅 [Mii 设置指南](docs/guide.zh-CN.md#mii-设置)。

## 常用操作

| 位置 | 按键 | 功能 |
| --- | --- | --- |
| 游戏库 | **SELECT** / **X** | 搜索 / 打开设置 |
| 游戏库 | **F → SELECT** / **START** | 动态分辨率 / 有手动存档时预览存档位 |
| 游戏中 | **F** | 打开暂停菜单 |
| 游戏中 | **F + R1** / **F + L1** | 覆盖当前存档槽 / 读取该槽 |
| 游戏中 | **F + L3** / **F + Y** | 切换上屏显示模式 / 切换帧率显示 |
| 游戏中 | **F + START** | 退出游戏并返回游戏库 |

在 **Android** 上，点按游戏即可选中，再次点按启动。长按打开游玩卡片，左右滑动翻页。游戏中屏幕上的 **F** 按钮用法相同。如果按钮已隐藏，请触摸上方屏幕画面以外的区域。

[使用指南](docs/guide.zh-CN.md) · [CIA 安装](docs/guide.zh-CN.md#cia) · [画面与模组](docs/guide.zh-CN.md#画面与游戏模组) · [存档与故障排查](docs/guide.zh-CN.md#存档排查问题和卸载)

## 致谢与许可

[Noctil Patchworks (@ievy3)](https://github.com/ievy3) 为双屏掌机修改了 Azahar RF 核心，为 RG DS Plus 修改了 Mesa 驱动，并开发了双屏前端、独立应用与 Android 版。Duo Lite 的显示代码基于 [@rzrbld](https://github.com/rzrbld) 的 [Duo Lite 移植版](https://github.com/rzrbld/bananaos_duo)。

Peel 自身的代码以 [GNU GPL 第 3 版或更高版本](LICENSE) 授权。第三方组件保留各自的许可，见[致谢与许可](THIRD_PARTY.md)。

[构建](docs/build.md) · [测试](test-device/README.md) · 源码：[RG DS series](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-3DS-v0.3.5-source.tar.gz)、[Duo Lite](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-DuoLite-v0.3.5-beta1-source.tar.gz)、[Android](https://github.com/ievy3/Peel/releases/download/v0.3.5/Peel-Android-v0.3.5-beta1-source.tar.gz) · [致谢与许可](THIRD_PARTY.md) · [补充许可声明](vendor/THIRD-PARTY-NOTICES.txt) · [金手指数据库](cheats/README.md)
