<p align="center"><a href="README.md">English</a> · <a href="README.ko.md">한국어</a> · <strong>简体中文</strong></p>

<p align="center">
  <a href="assets/logo.png"><img src="assets/logo.png" width="256" height="256" alt="剥开的橘子上印有 Peel 3DS 字样"></a>
</p>

<h1 align="center">Peel 3DS</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/current-release.svg" alt="最新正式版本"></a>
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/github-downloads.svg" alt="GitHub 发布附件累计下载次数"></a>
</p>

<p align="center">一款独立运行的 Nintendo 3DS 模拟器，旨在让 RG DS Plus 等内存有限的设备也能高效运行 3DS 游戏。</p>

Peel 3DS 采用 Azahar 模拟核心和为 PeeledOS 开发的 Peel 前端。RG DS Plus 版本使用 OpenGL ES 渲染 3DS 的上下屏画面，并分别显示在掌机对应的屏幕上。

<p align="center">
  <a href="assets/bananaos-home-mockup.png"><img src="assets/bananaos-home-mockup.png" width="320" alt="BananaOS 双屏主界面，下屏已选中 Peel 3DS 应用"></a><br>
  <em>在 BananaOS 主界面选中 Peel 3DS 的效果示意图。</em>
</p>

## 发布计划

首个版本面向 Anbernic RG DS Plus，正在开发中，计划通过 BananaOS 应用商店发布。现在就想在 RG DS Plus 上体验现有版本，可以参考 [PeeledOS 的 3DS 游戏运行指南](https://github.com/ievy3/PeeledOS#play-3ds-games-with-peel)。

## 模拟器与发行版本

应用商店版计划采用发布时最新的 Peel 稳定版运行时。当前独立应用正在测试 **Peel r18**，该版本随 [PeeledOS v8.5 预发行版](https://github.com/ievy3/PeeledOS/releases/tag/v8.5)提供。

在 RG DS Plus 上，r18 使用经过修改的 Azahar 核心和随附的 Mesa Panfrost 驱动。用户可以调整内部渲染分辨率和上屏画面缩放，也可以启用帧生成。[Peel r18 设置](https://github.com/ievy3/PeeledOS/blob/v8.5/tools/peeledos/peel-runtime.json)

## 游戏兼容性

当前的 PeeledOS 版本可以从 `roms/3ds/` 目录读取从自有 3DS 游戏中导出并解密的游戏文件。

**原版 BananaOS 0.7.0 的内存限制。** RG DS Plus 的原版内核禁用了交换空间和 zram，安装应用也无法启用压缩交换空间。PeeledOS 默认启用 zram。同一款游戏在原版系统上长时间运行时，可能会因内存不足而退出。原版系统的真机游戏兼容性仍在验证中。[原版内核配置](https://github.com/Bananalinux/BananaLinux/blob/v0.7.0/buildroot/board/rgds/linux-banana.fragment#L177-L180)

## 致谢

- [Azahar](https://github.com/azahar-emu/azahar) 提供基于 Citra 的 Nintendo 3DS 模拟核心。
- 双屏前端 Peel 由 [PeeledOS](https://github.com/ievy3/PeeledOS) 项目开发。
- [BananaOS](https://github.com/Bananalinux/BananaLinux) 提供掌机操作系统和应用商店。
