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

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/tag/v0.1.0"><strong>v0.1.0 · 预发布版</strong></a> · 在 BananaOS 0.7.0 上手动安装</p>

Peel 3DS 采用 Azahar 模拟核心和 Peel 双屏前端。RG DS Plus 版本使用 OpenGL ES 渲染 3DS 的上下屏画面，并分别显示在掌机对应的屏幕上。

<p align="center">
  <a href="assets/bananaos-home-mockup.png"><img src="assets/bananaos-home-mockup.png" width="46%" alt="BananaOS 双屏主界面，下屏已选中 Peel 3DS 应用"></a>
  <a href="assets/peel-display-test-pause-menu.png"><img src="assets/peel-display-test-pause-menu.png" width="46%" alt="Peel 3DS 游戏暂停菜单，Screen fit 已设为 Half-way"></a><br>
  <em>界面示意图：左侧为 BananaOS 主界面，右侧为 Peel 3DS 游戏暂停菜单。</em>
</p>

## 安装方法

1. 在 [Peel 3DS v0.1.0](https://github.com/ievy3/Peel-3DS/releases/tag/v0.1.0) 的 **Assets** 中下载 `Peel-3DS-v0.1.0-BananaOS-aarch64.zip`。
2. 备份存档并关闭掌机，将 ZIP 解压到第一张 SD 卡的数据分区根目录。合并 `store` 文件夹，保留其他应用。
3. 打开 **应用 → Peel 3DS**。按 **SELECT** 搜索游戏，按 **X** 打开设置。在设置中按两次 **R** 即可切换界面语言。

**RG DS Plus** 已在原版 BananaOS 0.7.0 上进行实机测试。**RG DS** 为实验性支持。已通过软件检查 640×480 界面，游戏运行和触控仍需实机验证。

## 模拟器与发行版本

Peel 3DS v0.1.0 基于 **Peel r20**，默认启用自动跳帧。

在 RG DS Plus 上，r20 使用经过修改的 Azahar 核心，并在自身进程中加载打过补丁的 Mesa 26.3.1 Panfrost 用户态驱动。这些补丁支持复用顶点着色器，以及缓存的 GPU 缓冲区的 CPU 映射。

用户可以调整内部渲染分辨率和上屏画面缩放，也可以启用帧生成。

## 游戏兼容性

Peel r20 可以读取从自有 Nintendo 3DS 游戏中导出并解密的游戏文件。

打开 **应用 → Peel 3DS** 即可浏览两张 SD 卡上的 `roms/3ds` 文件夹。列表支持 `.3ds`、`.cci`、`.cxi`、`.3dsx` 和 `.zcci` 文件。即使没有游戏，也可以通过内置自制程序测试双屏和输入。[测试版本说明](test-device/README.md)

**原版 BananaOS 0.7.0 的内存限制。** RG DS Plus 的原版内核禁用了交换空间和 zram，安装应用也无法启用压缩交换空间。内存占用较高的游戏在长时间运行时可能会因内存不足而退出。原版系统的真机游戏兼容性仍在验证中。[原版内核配置](https://github.com/Bananalinux/BananaLinux/blob/v0.7.0/buildroot/board/rgds/linux-banana.fragment#L177-L180)

## 致谢

- [Azahar](https://github.com/azahar-emu/azahar) 提供基于 Citra 的 Nintendo 3DS 模拟核心。
- 双屏前端 Peel 由 [PeeledOS](https://github.com/ievy3/PeeledOS) 项目开发。
- [BananaOS](https://github.com/Bananalinux/BananaLinux) 提供掌机操作系统和应用商店。
