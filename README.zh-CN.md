<p align="center"><a href="README.md">English</a> · <a href="README.ko.md">한국어</a> · <strong>简体中文</strong></p>

<p align="center"><a href="assets/logo.png"><img src="assets/logo.png" width="180" height="180" alt="剥开的橘子上印有 Peel 3DS 字样"></a></p>

<h1 align="center">Peel 3DS</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/current-release.svg" alt="最新版本"></a>
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="https://img.shields.io/github/downloads/ievy3/Peel-3DS/total?label=GitHub%20Downloads&amp;color=176da3&amp;cacheSeconds=3600" alt="GitHub 发布附件累计下载次数"></a>
  <a href="https://github.com/ievy3/Peel-3DS/blob/v0.3.0/LICENSE"><img src="https://img.shields.io/badge/License-GPL--3.0--or--later-167645" alt="Peel 3DS 许可证 GPL-3.0-or-later"></a>
</p>

<p align="center">一款独立运行的双屏 Nintendo 3DS 模拟器，针对 RG DS Plus 优化了模拟核心和图形驱动。</p>

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/tag/v0.3.0"><strong>v0.3.0 · 预发布版</strong></a> · BananaOS 0.7.0 和 0.8.0</p>

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/download/v0.3.0/Peel-3DS-v0.3.0-BananaOS-aarch64.zip"><strong>下载 ZIP · AArch64 · 60.5 MiB</strong></a> · <a href="#安装到-bananaos">安装方法</a> · <a href="https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.zh-CN.md">使用指南</a></p>

<p align="center">
  <a href="assets/screenshots/v0.1.8/library-top-zh-cn.png"><img src="assets/screenshots/v0.1.8/library-top-zh-cn.png" width="48%" alt="Peel 3DS 游戏库中展示八款虚构游戏，当前选中 Skybound"></a>
  <a href="assets/screenshots/v0.1.8/fit-top-zh-cn.png"><img src="assets/screenshots/v0.1.8/fit-top-zh-cn.png" width="48%" alt="上屏预览保持原始比例时画面上下的留白"></a>
  <br>
  <a href="assets/screenshots/v0.1.8/library-bottom-zh-cn.png"><img src="assets/screenshots/v0.1.8/library-bottom-zh-cn.png" width="48%" alt="触摸屏上可启动 Skybound、调整分辨率和上屏显示方式"></a>
  <a href="assets/screenshots/v0.1.8/fit-bottom-zh-cn.png"><img src="assets/screenshots/v0.1.8/fit-bottom-zh-cn.png" width="48%" alt="快捷设置中选择保持比例的上屏显示选项"></a>
</p>

<p align="center"><sub>Peel 3DS v0.1.8 · 左侧为游戏库，右侧为快捷设置。八款游戏均为虚构示例，图标由 AI 生成。安装包不含游戏。</sub></p>

<details><summary>查看管理菜单</summary>

<p align="center">
  <a href="assets/screenshots/v0.1.8/manage-top-zh-cn.png"><img src="assets/screenshots/v0.1.8/manage-top-zh-cn.png" width="48%" alt="上屏显示 CIA 安装功能支持的内容类型"></a>
  <a href="assets/screenshots/v0.1.8/manage-bottom-zh-cn.png"><img src="assets/screenshots/v0.1.8/manage-bottom-zh-cn.png" width="48%" alt="管理菜单中的游戏模组和已安装内容快捷键"></a>
</p>
</details>

## v0.3.0 更新内容

- **4:3 视野扩展（Vert+，实验功能）** 让上屏显示 3D 场景上下方的更多内容。使用 OpenGL 时，请先关闭宽屏金手指，在单个游戏的 **图形 → 高级设置 → 4:3 视野扩展** 中选择 **自动**，然后重新启动游戏。持续显示 2D 场景时会恢复为 5:3。
- **动态分辨率** 可在游戏中自动调整下屏或双屏的分辨率。按 **F → SELECT** 为每款游戏设置最低倍率。双屏自动模式下，上屏最低倍率默认为 1 倍。使用 OpenGL 时，下屏最低倍率默认为 0.75 倍。按 **F + Y** 查看双屏实时倍率。
- **紧急恢复** 会在内存不足时尝试保存进度。若保存成功，下次启动游戏时可选择恢复。从游戏库读档时，存档记录的动态分辨率模式仅在本次运行中生效。请经常在游戏内保存进度。
- **Vulkan** 是实验功能，部分游戏可能变慢或显示异常。录制和 Vert+ 仅支持默认的 OpenGL。两种图形 API 均支持 LCD 滤镜和色彩校正。

[0.3.0 完整更新说明与致谢（英文）](https://github.com/ievy3/Peel-3DS/releases/tag/v0.3.0) · [上一版本 · v0.2.11](https://github.com/ievy3/Peel-3DS/releases/tag/v0.2.11)

## 主要功能

- 在上屏浏览游戏，用下方触摸屏启动游戏、添加收藏或调整画面。
- 每款游戏都可以单独设置分辨率、上屏显示模式和模组。可用屏幕键盘输入文字。启用倾斜控制后，按住 **L2** 或 **R2** 并移动左摇杆即可模拟机身倾斜。
- 每款游戏有五个即时存档槽。开启快速继续后，可以从上次退出的位置继续游戏。请经常在游戏内保存进度，尤其是在退出前。
- 每款游戏都可以开启内置列表中的金手指，或添加自己的 Gateway 代码。内置金手指默认关闭且不保证有效，请先备份存档。

## 游戏设置分享

<p align="center"><a href="https://ievy3.github.io/Peel-3DS-Settings/?lang=zh-CN"><img src="assets/screenshots/settings/site-zh-cn.png" width="720" alt="Peel 3DS Settings 简体中文页面，可按游戏名或标题 ID 搜索，并按设备和实测记录筛选"></a></p>

按游戏名或标题 ID 搜索，选择设备并比较实测结果。找到合适的设置后，可以手动填入游戏的单独设置中。计划在[后续版本](https://github.com/ievy3/Peel-3DS/milestone/14)中加入在应用内下载和分享设置的功能。

[Peel 3DS Settings](https://ievy3.github.io/Peel-3DS-Settings/?lang=zh-CN) · [分享我的设置](https://github.com/ievy3/Peel-3DS-Settings/issues/new?template=share-settings-zh-cn.yml)

<a id="安装到-bananaos-070"></a>

## 安装到 BananaOS

已在 **RG DS Plus** 实机上测试。**RG DS** 仍处于实验阶段，仅在软件环境下验证了 640×480 布局。

**从 v0.1.4 或更新版本升级**时，请先在游戏内保存并备份数据。连接 Wi-Fi，选择 **X → 系统 → START → 更新通道 → 测试版**，然后[检查更新](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.zh-CN.md#应用内更新)。旧版本请开启 **包括预发布版**。稳定版通道不会显示 v0.3.0。

1. 从[发布页面](https://github.com/ievy3/Peel-3DS/releases/tag/v0.3.0)下载适用于 BananaOS 的 AArch64 安装 ZIP。关闭掌机，取出第一张 SD 卡。如果卡上有 `peel/` 或 `3ds-dev/` 目录，请先备份。
2. 将 ZIP 解压到**第一张卡的数据分区根目录**。合并已有的 `store/` 目录，只覆盖 Peel 文件。确认 `store/tiles/Peel 3DS.sh` 存在。
3. 将自己导出并解密的游戏或自制程序放入任意一张卡的 `roms/3ds/` 目录。安装包不含游戏或主机密钥。
4. 插回 SD 卡并开机，打开 [**Apps → Peel 3DS**](assets/screenshots/bananaos-apps.png)，按 **A** 启动游戏。游戏库为空时，可选择 **自制软件 → 屏幕和按键测试** 测试按键和触屏。

**验证安装包** · 从 v0.2.11 起，两个通道的应用内更新都会在安装前[验证 ZIP 签名](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/release-signing.md)。GitHub 的 Verified 标记表示源码提交的签名已通过验证。手动安装时，请将 ZIP 的 SHA-256 与下方的值进行比对。

<details><summary>验证安装包 · SHA-256</summary><code>d0a2a8aeb5392bee83d35950750ac6df9e4e7ca2312047ad4e3738ec8423d389</code></details>

## 常用操作

| 位置 | 按键 | 功能 |
| --- | --- | --- |
| 游戏库 | **SELECT** / **X** | 搜索 / 打开设置 |
| 游戏库 | **F → SELECT** / **START** | 动态分辨率 / 有手动存档时预览存档位 |
| 游戏中 | **F** | 打开暂停菜单 |
| 游戏中 | **F + R1** / **F + L1** | 覆盖当前存档槽 / 读取该槽 |
| 游戏中 | **F + L3** / **F + Y** | 切换上屏显示模式 / 切换帧率显示 |
| 游戏中 | **F + START** | 退出游戏并返回游戏库 |

[使用指南](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.zh-CN.md) · [CIA 安装](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.zh-CN.md#cia) · [画面与模组](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.zh-CN.md#画面与游戏模组) · [存档与故障排查](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/guide.zh-CN.md#存档排查问题和卸载)

## 致谢与许可

[Noctil Patchworks (@ievy3)](https://github.com/ievy3) 为 RG DS Plus 修改了 Azahar RF 核心和 Mesa 驱动，并开发了双屏前端与独立应用。

Peel 自身的代码以 [GNU GPL 第 3 版或更高版本](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/LICENSE) 授权。第三方组件保留各自的许可，见[致谢与许可](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/THIRD_PARTY.md)。

[构建](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/docs/build.md) · [测试](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/test-device/README.md) · [运行时源码](https://github.com/ievy3/Peel-3DS/releases/download/v0.3.0/Peel-3DS-v0.3.0-source.tar.gz) · [致谢与许可](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/THIRD_PARTY.md) · [补充许可声明](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/test-device/vendor/THIRD-PARTY-NOTICES.txt) · [金手指数据库](https://github.com/ievy3/Peel-3DS/blob/v0.3.0/cheats/README.md)
