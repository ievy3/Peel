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

<p align="center"><a href="https://github.com/ievy3/Peel-3DS/releases/tag/v0.2.0"><strong>v0.2.0 · 预发布版</strong></a> · BananaOS 0.7.0</p>

<p align="center">
  <a href="https://github.com/ievy3/Peel-3DS/releases/download/v0.2.0/Peel-3DS-v0.2.0-BananaOS-aarch64.zip"><strong>下载 ZIP · AArch64 · 33.1 MiB</strong></a> · <a href="#安装到-bananaos-070">安装方法</a> · <a href="THIRD_PARTY.md">致谢与源码</a>
</p>

<p align="center">
  <a href="assets/screenshots/v0.1.8/library-top-zh-cn.png"><img src="assets/screenshots/v0.1.8/library-top-zh-cn.png" width="48%" alt="Peel 3DS 游戏库中展示八款虚构游戏，当前选中 Skybound"></a>
  <a href="assets/screenshots/v0.1.8/fit-top-zh-cn.png"><img src="assets/screenshots/v0.1.8/fit-top-zh-cn.png" width="48%" alt="上屏预览保持原始比例时画面上下的留白"></a>
  <br>
  <a href="assets/screenshots/v0.1.8/library-bottom-zh-cn.png"><img src="assets/screenshots/v0.1.8/library-bottom-zh-cn.png" width="48%" alt="触摸屏上可启动 Skybound、调整分辨率和上屏显示方式"></a>
  <a href="assets/screenshots/v0.1.8/fit-bottom-zh-cn.png"><img src="assets/screenshots/v0.1.8/fit-bottom-zh-cn.png" width="48%" alt="快捷设置中选择保持比例的上屏显示选项"></a>
</p>

<p align="center"><sub>Peel 3DS v0.1.8 · 左侧为游戏库，右侧为快捷设置。八款游戏均为虚构示例，图标由 AI 生成。安装包不含游戏。</sub></p>

## v0.2.0 更新内容

- **为每个游戏设置按键**。在 **X → 输入** 中选中 **按键映射**，按 **Y** 选择当前游戏或所有游戏。可以交换方向键和左摇杆、重新分配按键或复制布局。按 **START** 应用，按 **B** 取消。
- **游戏重命名**。在游戏库按 **F → 下 → 重命名游戏**。文件和存档保持不变。
- **即时存读档**。使用 **F + R1** 或 **F + L1** 后重新读取按键状态，避免松开 F 后无法操作。
- **菜单和音效**。长标题可以分两行显示，快速移动时音效平滑衔接。在 **系统 → SELECT → X** 中重看快速指南。
- **减少首次卡顿**。两个 r29 核心复用已编译的顶点着色器，内置驱动减少缓存查找和写入开销。无需清空缓存。

## v0.1.10 修复 R2 倾斜

在暂停菜单中开启或关闭 **R2 倾斜**，回到游戏后立即生效。按住 **R2** 并移动左摇杆即可倾斜，松开 R2 后恢复水平。v0.1.9 需要重新启动游戏才能应用更改。

## v0.1.9 更新内容

- **游戏键盘**支持触摸和方向键。按 **Y** 切换语言，快速点两下 **Shift** 或连按两次 **X** 锁定大写。
- **R2 倾斜**默认关闭。在输入设置中开启后，按住 **R2** 并移动左摇杆即可模拟倾斜，松开 R2 恢复水平。
- **快速继续**可按游戏开启，退出时单独保存进度，不占用手动存档槽。下次启动时可选择继续或正常启动。在游戏库按 **F → 下** 打开游戏工具。
- **游戏性能建议**中按 **START**，每款游戏最多可比较 32 组实测设置。记录仅保存在本机，总容量上限为 10 MB。
- **减少着色器卡顿**。两个 r28 核心都会在后台写入缓存，随附的 Mesa 驱动可以复用更多着色器。现有缓存仍然可用。
- **更新备份**仅保留上一版。新版成功显示首屏后会清理更早的备份。

<details>
<summary>查看管理菜单</summary>

<p align="center">
  <a href="assets/screenshots/v0.1.8/manage-top-zh-cn.png"><img src="assets/screenshots/v0.1.8/manage-top-zh-cn.png" width="48%" alt="上屏显示 CIA 安装功能支持的内容类型"></a>
  <a href="assets/screenshots/v0.1.8/manage-bottom-zh-cn.png"><img src="assets/screenshots/v0.1.8/manage-bottom-zh-cn.png" width="48%" alt="管理菜单中的游戏模组和已安装内容快捷键"></a>
</p>

<p align="center"><sub>管理菜单 · 左侧为上屏，右侧为触摸屏。</sub></p>

</details>

## 使用 Peel 3DS

今后 Peel 的开发工作将集中在 **Peel 3DS**。[PeeledOS 固件](https://github.com/ievy3/PeeledOS)已停止开发。此 ZIP 用于在 BananaOS 0.7.0 上安装独立应用。

- **从 v0.1.4 至 v0.1.10 升级**时，请开启预发布版并检查更新。更早的版本请手动安装 ZIP。
- **[应用内更新](docs/guide.zh-CN.md#应用内更新)** · 在游戏库按 **X → R 两次 → START**。有新版本时，选择**下载并安装**，按两次 **A** 确认。
- **[恢复上一版本](docs/guide.zh-CN.md#恢复上一版本)** · 通过应用内更新安装新版本后，可在同一菜单查看备份并恢复。手动安装 ZIP 不会创建备份。
- **即时存档** · 在暂停菜单中按**左右键**选择 1 至 5 号存档位，按两次 **A** 保存或读取。**F + R1** 立即覆盖当前存档位，**F + L1** 读取。要回到手动读取前的进度，请在读取栏的 1 号位按左键，选择**撤销**。
- **CIA** · 仅支持自行导出的文件，无法安装加密文件。将有权使用的 `.cia` 放入 `roms/3ds`，在**安装**标签页按 **A** 查看并确认安装游戏、更新或 DLC。哈希值不匹配时安装将停止。DLC 需要与游戏 ID 匹配的票据。安装更新或 DLC 后，旧即时存档可能无法使用。
- 在游戏库按 **F** 打开游戏卡，查看固定截图、游玩时间、最近记录并比较设置。可手动应用或撤销建议。
- **回收菜单内存**在搭载 BananaOS 0.7.0 的 RG DS Plus 上启动游戏时运行。如返回主菜单时出现问题，可在 **X → 系统** 中关闭。
- **自动缩放**为实验功能，默认关闭。内部渲染分辨率设为 1× 后，按 **F → Select** 为单个游戏启用。游戏库和暂停菜单共用图标和五种音效。
- **默认设置**为关闭精确乘法和模组，驱动缓存上限为 2 GB。保留已有设置。

[画面与游戏模组](docs/guide.zh-CN.md#画面与游戏模组) · [运行时源码包](https://github.com/ievy3/Peel-3DS/releases/download/v0.2.0/Peel-3DS-v0.2.0-source.tar.gz)

## Peel 有哪些不同？

- **双屏游戏库** — 在上屏浏览游戏，轻触下屏即可启动游戏或添加到收藏。
- **单独设置** — 为每款游戏分别设置内部分辨率、上屏显示模式和图像放大方式。
- **针对 RG DS Plus 优化** — Peel r29 核心和修改过的 Mesa 驱动在 Mali-G52 上复用着色器，减少 CPU 与 GPU 之间的数据复制。只有 Peel 会加载随附的驱动。
- **跳帧** — 游戏变慢时，自动跳过部分上屏画面有助于维持运行速度。

[核心和驱动改动 · r1 至 r20 开发历程与实测结果](docs/r20.zh-CN.md)

## 安装到 BananaOS 0.7.0

**RG DS Plus** 已测试菜单操作和短时间游戏。**RG DS** 仍处于实验阶段，仅在软件环境下验证了 640×480 布局。

1. 下载 [v0.2.0 ZIP](https://github.com/ievy3/Peel-3DS/releases/download/v0.2.0/Peel-3DS-v0.2.0-BananaOS-aarch64.zip)。从旧版升级时，请覆盖原有的应用文件。
2. 关闭掌机并取出第一张 SD 卡。若已有 `peel/` 和 `3ds-dev/` 目录，请先备份。
3. 将 ZIP 解压到**第一张卡的数据分区根目录**。合并已有的 `store/` 目录，保留其他应用。确认 `store/tiles/Peel 3DS.sh` 存在。
4. 将自己导出并解密的游戏或自制程序放入任意一张卡的 `roms/3ds/` 目录。安装包不含商业游戏或主机密钥。
5. 插回 SD 卡，打开 [**Apps → Peel 3DS**](assets/screenshots/bananaos-apps.png)，按 **A** 启动游戏。

**没有游戏也能测试。** 在空游戏库中选择 **Test controls** 即可测试按键和触屏。

<details>
<summary>校验安装包 · SHA-256</summary>

```text
cba79019f503d27e5bf3831a09b36d9a7ca293d73b5615d71bbdc86c84a4c194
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
