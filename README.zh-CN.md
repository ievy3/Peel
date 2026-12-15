<p align="center"><a href="README.md">English</a> · <a href="README.ko.md">한국어</a> · <strong>简体中文</strong></p>

<p align="center">
  <a href="assets/logo.png"><img src="assets/logo.png" width="180" height="180" alt="剥开的橘子上印有 Peel 3DS 字样"></a>
</p>

<h1 align="center">Peel 3DS</h1>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="assets/current-release.svg" alt="最新版本"></a>
  <a href="https://github.com/ievy3/Peel-3DS/releases"><img src="https://img.shields.io/github/downloads/ievy3/Peel-3DS/total?label=GitHub%20Downloads&amp;color=176da3&amp;cacheSeconds=3600" alt="GitHub 发布附件累计下载次数"></a>
</p>

<p align="center">一款独立运行的双屏 Nintendo 3DS 模拟器，针对 RG DS Plus 优化了模拟核心和图形驱动。</p>

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/tag/v0.1.8"><strong>v0.1.8 · 预发布版</strong></a> · BananaOS 0.7.0</p>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases/download/v0.1.8/Peel-3DS-v0.1.8-BananaOS-aarch64.zip"><strong>下载 ZIP · AArch64 · 32.9 MiB</strong></a> · <a href="#安装到-bananaos-070">安装方法</a> · <a href="THIRD_PARTY.md">致谢与源码</a>
</p>

<p align="center">
  <a href="assets/screenshots/v0.1.8/library-top-zh-cn.png"><img src="assets/screenshots/v0.1.8/library-top-zh-cn.png" width="48%" alt="Peel 3DS 游戏库中展示八款虚构游戏，当前选中 Skybound"></a>
  <a href="assets/screenshots/v0.1.8/library-bottom-zh-cn.png"><img src="assets/screenshots/v0.1.8/library-bottom-zh-cn.png" width="48%" alt="触摸屏上可启动 Skybound、调整分辨率和上屏显示方式"></a>
</p>

<p align="center"><sub>Peel 3DS v0.1.8 · 游戏库中的八款游戏均为虚构示例，图标由 AI 生成。安装包不含游戏。</sub></p>

## v0.1.8 更新内容

- **设置图解** · 上屏用图示说明画面比例、跳帧、下屏分辨率等 17 个选项。管理卡片标明功能适用于当前游戏、SD 卡还是设备。
- **模组预览** · 打开 **X → 管理 → Y**，用方向键查看文件，按 **A** 应用或 **B** 取消。独立配置现在可以读取并检查自己的 `exheader.bin`。
- **启动时的 3DS 语言** · 系统页会显示下次启动所用的语言和地区。即使固定地区，游戏首次查询时也能读到所选语言。
- **游戏卡** · 在历史或建议页按 **Y** 查看双屏数据。现在可以对比渲染目标减半的效果，数据不足时会暂缓建议。

<details>
<summary>查看快捷设置和管理界面</summary>

<p align="center">
  <a href="assets/screenshots/v0.1.8/fit-top-zh-cn.png"><img src="assets/screenshots/v0.1.8/fit-top-zh-cn.png" width="44%" alt="上屏预览保持原始比例时画面上下的留白"></a>
  <a href="assets/screenshots/v0.1.8/manage-top-zh-cn.png"><img src="assets/screenshots/v0.1.8/manage-top-zh-cn.png" width="44%" alt="上屏显示 CIA 安装功能支持的内容类型"></a>
  <br>
  <a href="assets/screenshots/v0.1.8/fit-bottom-zh-cn.png"><img src="assets/screenshots/v0.1.8/fit-bottom-zh-cn.png" width="44%" alt="快捷设置中选择保持比例的上屏显示选项"></a>
  <a href="assets/screenshots/v0.1.8/manage-bottom-zh-cn.png"><img src="assets/screenshots/v0.1.8/manage-bottom-zh-cn.png" width="44%" alt="管理菜单中的游戏模组和已安装内容快捷键"></a>
</p>

<p align="center"><sub>Peel 3DS v0.1.8 · 左侧为快捷设置，右侧为管理菜单。每列上方是上屏预览，下方是触摸屏操作界面。</sub></p>

</details>

## 使用 Peel 3DS

今后 Peel 的开发工作将集中在 **Peel 3DS**。[PeeledOS 固件](https://github.com/ievy3/PeeledOS)已停止开发。此 ZIP 用于在 BananaOS 0.7.0 上安装独立应用。

- **从 v0.1.4 至 v0.1.7 升级**时，请开启预发布版并检查更新。更早的版本请手动安装 ZIP。
- **[应用内更新](docs/guide.zh-CN.md#应用内更新)** · 在游戏库按 **X → R 两次 → START**。有新版本时，选择**下载并安装**，按两次 **A** 确认。
- **[恢复上一版本](docs/guide.zh-CN.md#恢复上一版本)** · 通过应用内更新安装新版本后，可在同一菜单查看备份并恢复。手动安装 ZIP 不会创建备份。
- **即时存档** · 在暂停菜单中按**左右键**选择 1 至 5 号存档位，按两次 **A** 保存或读取。**F + R1** 立即覆盖当前存档位，**F + L1** 读取。要回到手动读取前的进度，请在读取栏的 1 号位按左键，选择**撤销**。
- **CIA** · 仅支持自行导出的文件，无法安装加密文件。将有权使用的 `.cia` 放入 `roms/3ds`，在**安装**标签页按 **A** 查看并确认安装游戏、更新或 DLC。哈希值不匹配时安装将停止。DLC 需要与游戏 ID 匹配的票据。安装更新或 DLC 后，旧即时存档可能无法使用。
- 在游戏库按 **F** 打开游戏卡，查看固定截图、游玩时间、最近记录并比较设置。可手动应用或撤销建议。
- **回收菜单内存**在搭载 BananaOS 0.7.0 的 RG DS Plus 上启动游戏时运行。如返回主菜单时出现问题，可在 **X → 系统** 中关闭。
- **自动缩放**为实验功能，默认关闭。内部渲染分辨率设为 1× 后，按 **F → Select** 为单个游戏启用。游戏库和暂停菜单共用图标和五种音效。
- **默认设置**为关闭精确乘法和模组，驱动缓存上限为 2 GB。保留已有设置。

[画面与游戏模组](docs/guide.zh-CN.md#画面与游戏模组) · [运行时源码包](https://github.com/ievy3/Peel-3DS/releases/download/v0.1.8/Peel-3DS-v0.1.8-source.tar.gz)

## Peel 有哪些不同？

- **双屏游戏库** — 在上屏浏览游戏，轻触下屏即可启动游戏或添加到收藏。
- **单独设置** — 为每款游戏分别设置内部分辨率、上屏显示模式和图像放大方式。
- **针对 RG DS Plus 优化** — Peel r27 核心和修改过的 Mesa 驱动在 Mali-G52 上复用着色器，减少 CPU 与 GPU 之间的数据复制。只有 Peel 会加载随附的驱动。
- **跳帧** — 游戏变慢时，自动跳过部分上屏画面有助于维持运行速度。

[核心和驱动改动 · r1 至 r20 开发历程与实测结果](docs/r20.zh-CN.md)

## 安装到 BananaOS 0.7.0

**RG DS Plus** 已测试菜单操作和短时间游戏。**RG DS** 仍处于实验阶段，仅在软件环境下验证了 640×480 布局。

1. 下载 [v0.1.8 ZIP](https://github.com/ievy3/Peel-3DS/releases/download/v0.1.8/Peel-3DS-v0.1.8-BananaOS-aarch64.zip)。从旧版升级时，请覆盖原有的应用文件。
2. 关闭掌机并取出第一张 SD 卡。若已有 `peel/` 和 `3ds-dev/` 目录，请先备份。
3. 将 ZIP 解压到**第一张卡的数据分区根目录**。合并已有的 `store/` 目录，保留其他应用。确认 `store/tiles/Peel 3DS.sh` 存在。
4. 将自己导出并解密的游戏或自制程序放入任意一张卡的 `roms/3ds/` 目录。安装包不含商业游戏或主机密钥。
5. 插回 SD 卡，打开 [**Apps → Peel 3DS**](assets/screenshots/bananaos-apps.png)，按 **A** 启动游戏。

**没有游戏也能测试。** 在空游戏库中选择 **Test controls** 即可测试按键和触屏。

<details>
<summary>校验安装包 · SHA-256</summary>

```text
387d6d22a7ac88c9eb670b1e9df8fefdce2579b782ddc9d5d170bdb64096116b
```

</details>

## 常用操作

| 位置 | 按键 | 功能 |
| --- | --- | --- |
| 暂停时 | **X** | 打开画面与模组 |
| 游戏库 | **Select** | 搜索当前标签页 |
| 游戏库 | **X** → **Y** | 打开全局设置，再切换到当前游戏的设置 |
| 游戏中 | **F** | 打开暂停菜单 |
| 游戏中 | **F + L3** | 切换上屏显示模式 |
| 游戏中 | **F + Y** | 切换帧率显示 |
| 游戏中 | **F + Start** | 退出游戏并返回游戏库 |

占用内存较多的游戏长时间运行后可能退出。请经常存档，退出前也请先在游戏中保存进度。

[使用指南](docs/guide.zh-CN.md) · [图形与语言设置](docs/guide.zh-CN.md#全局设置和单独设置) · [存档、排查问题和卸载](docs/guide.zh-CN.md#存档排查问题和卸载)

## 致谢与许可

[Noctil Patchworks (@ievy3)](https://github.com/ievy3) 为 RG DS Plus 修改了 Azahar RF 核心和 Mesa 驱动，并开发了双屏前端与独立应用。

[构建与测试](test-device/README.md) · [致谢、许可和源码](THIRD_PARTY.md) · [补充许可声明](test-device/vendor/THIRD-PARTY-NOTICES.txt)
