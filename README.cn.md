<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="112" height="112">
</p>

<h1 align="center">SwitchLink</h1>

<p align="center">
  <b>Nintendo Switch 版 Steam Remote Play 客户端</b> — 直接连接 Steam 串流，为每款游戏单独调优，并直接从主界面启动。
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-v1.7.0--alpha-f59e0b?style=flat-square" alt="版本 v1.7.0-alpha">
  <img src="https://img.shields.io/badge/platform-Nintendo%20Switch-e60012?style=flat-square" alt="Nintendo Switch">
  <img src="https://img.shields.io/badge/host-Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
  <img src="https://img.shields.io/badge/languages-8-64748b?style=flat-square" alt="8 种语言">
</p>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="README.ru.md">Русский</a> ·
  <a href="README.es.md">Español</a> ·
  <a href="README.de.md">Deutsch</a> ·
  <a href="README.pt.md">Português</a> ·
  <b>中文 (简体)</b> ·
  <a href="README.jp.md">日本語</a> ·
  <a href="README.kr.md">한국어</a>
</p>

<p align="center">
  <a href="../../releases"><b>下载</b></a> ·
  <a href="#install">安装</a> ·
  <a href="#comparison">对比</a> ·
  <a href="#build">编译</a> ·
  <a href="#ai-reference">技术参考（AI）</a>
</p>

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink 主菜单" width="840">
</p>

> **提示：** SwitchLink 在 AI 协助下开发（vibecoded），**并在真实 Nintendo Switch 主机上手动测试**。每次构建同时运行 **项自动化测试**。

---

## 通过 Bridge 在外网串流

**Bridge 正在进行 Alpha 测试。** 请从 [Releases](../../releases) 安装 `v1.7.0-alpha`。旧版本的更新器只能找到稳定版。在家通过局域网串流时，只需运行 Steam。

1. 先在家中通过局域网启动一次 Steam 串流。在同一台电脑上打开 [SwitchLink Bridge](https://github.com/Onizuk0/switchlink_bridge/releases) 并获取配对码。
2. 在 Switch 上进入 **设置 → 网络与电脑 → Bridge → 连接电脑**。阅读提示后，用 **L/R** 选择电脑，按 **配对**，依次输入全部 32 个字符，不加空格。
3. 保持电脑唤醒，并让 Steam 和 Bridge 继续运行。启动游戏时，SwitchLink 会先在局域网中搜索，再尝试通过 UDP 直连。严格的 NAT 或 UDP 限制可能导致连接失败。

Bridge 页面会显示已配对的电脑以及局域网中的 Steam 状态。**局域网测试 Bridge** 用于检查本地隧道。请切换到其他网络并确认显示 **Internet · Bridge**，以验证外网连接。**解除配对** 会保留 Steam 配对。

**设置 → 关于应用** 显示版本、Git 提交哈希、仓库链接及 [Telegram](https://t.me/truesigma15) 和 [GitHub Issues](https://github.com/Onizuk0/switchlink/issues) 二维码。**更新 SwitchLink** 会先比较版本号。版本号相同时，顺序为 `vX.Y.Z-alpha` < `vX.Y.Z-beta` < `vX.Y.Z`。下载测试版前，按 **A** 确认或按 **B** 取消。

---

## 为什么要做 SwitchLink

我最开始用的是 [`nsteamlink`](https://github.com/kxn/nsteamlink)，几乎所有地方都很满意——唯独它只支持 H.264。我想用得更舒服，于是试了 Moonlight，但 Moonlight 依赖 Sunshine，配置复杂得多，在 Linux 上体验很糟，而且在我自己的环境下串流画质也不理想。于是我做了 SwitchLink：直接连接原版 Steam，并补齐我想要的编码、控制和界面体验。

---

## 主要功能

- **直连 Steam Remote Play** — 在局域网内配对原版 Steam（支持可选 Wake-on-LAN、手动输入 IP 和 AnySteamLink）。
- **H.264 与 HEVC 硬件解码** — 基于 Tegra NVDEC 与 `deko3d` 渲染，支持 **720p / 900p / 1080p**（30/60/90/120 FPS）及底座模式 **1440p**（30/60 FPS）。
- **按游戏独立画质配置** — 为每款游戏分别保存**掌机**和**底座**预设。
- **主界面快捷方式与编辑器** — 将 SwitchLink 或近期游戏固定到 Switch 主界面，并直接在主机上自定义图标、名称、徽章和背景颜色。
- **内置 20 秒网络测试** — 检测连接情况并推荐掌机与底座模式设置。
- **串流内实时控制** — 随时切换缩放滤镜（`Bilinear`、`Lanczos2`、`Lanczos2 + CAS`）、开关统计叠层、调整音频缓冲、开关触屏、退出游戏或断开连接。
- **陀螺仪与 HD 震动** — 在 Steam Input 中模拟为 Switch Pro 手柄，支持摇杆死区和菜单/串流独立音量。
- **维护省心** — 便携 PC 安装器、应用内 `.nro` 更新（`Update SwitchLink`）以及 8 种可选界面语言。

### 将游戏直接固定到 Switch 主界面

游玩一次后，就能直接从近期游戏列表把游戏变成 Switch 主界面的独立快捷方式，无需在 PC 上使用额外工具。在游戏上按 **`X`** 即可选择图标（Steam 封面或 SD 卡上的 PNG/JPEG/ICO）、修改名称、显示或隐藏 SwitchLink 徽章，并从图标取色、预设或自定义 HEX 色值中选择背景色。

<p align="center">
  <img src="docs/images/edit_shortcut_menu.jpg" alt="游戏快捷方式编辑器" width="760">
</p>

### 简洁设置与应用内更新

按 **`+`** 打开串流画质、网络与电脑（含 Wake-on-LAN）以及应用设置。可切换 8 种语言、分别调整菜单与串流音量、设置摇杆死区、将 SwitchLink 本身固定到主界面、清理日志，或通过 **Update SwitchLink** 直接安装新版本。

<p align="center">
  <img src="docs/images/settings_application_page.jpg" alt="应用设置" width="760">
</p>

---

## 为什么值得一试

- **无需额外服务端** — 继续使用你原有的 Steam，不必在 Linux 或 Windows 上折腾 Sunshine。
- **主机端一站式快捷方式** — 任意近期 Steam 游戏都能在 Switch 上直接做成主界面图标。
- **按游戏与模式记忆设置** — 掌机或底座，每款游戏自动保留自己的画质方案。
- **安装更新都省力** — 通过 DBI MTP 连接点击 **Install**，后续在应用内直接更新即可。

---

<a id="comparison"></a>

## 客户端对比

| 功能 | **SwitchLink v1.7.0-alpha** | [Moonlight-Switch 1.5.0](https://github.com/XITRIX/Moonlight-Switch) | [nsteamlink](https://github.com/kxn/nsteamlink/blob/main/README.md) |
| :--- | :--- | :--- | :--- |
| **PC 主机端** | **Steam Remote Play** | Sunshine / GameStream | Steam Remote Play |
| **主界面游戏快捷方式** | **在 Switch 上直接安装** | NSP 转发器（PC 端制作） | 仅客户端快捷方式 |
| **快捷方式编辑器** | **图标、名称与配色** | PC 端转发器生成器 | — |
| **画质配置** | **按游戏 · 掌机 / 底座独立** | 分辨率、FPS 与码率 | 自动 720p / 1080p |
| **视频与模式** | **H.264 / HEVC · 最高 1440p，30–120 FPS** | H.264 / HEVC · 720p / 1080p，30/60 FPS | H.264 · 720p / 1080p，≤ 60 FPS |
| **滤镜与网络测试** | **Bilinear / Lanczos2 / CAS · 20 秒测试** | — | 网络测试与推荐设置 |
| **陀螺仪** | **通过 Steam Input 的 Switch Pro** | Sunshine 下模拟 DS4（1P） | Steam Input |
| **安装与语言** | **PC 图形安装器（DBI MTP）或 NRO · 8 种语言** | HB App Store 或 NRO · 跟随系统 | NRO · 英文 / 中文 |

<sub>基于初代 Nintendo Switch。破折号（`—`）表示所链接文档未确认对应功能。[Moonlight-NX 1.2.0](https://github.com/rock88/moonlight-nx) 为较早期的 GameStream 客户端（720p/1080p，30/60 FPS，NRO）。</sub>

---

<a id="install"></a>

## 安装方法

### 方式一：便携 PC 图形安装器（Windows 与 Linux）

前往 [**Releases**](../../releases) 下载对应安装器：
- **Windows：** `SwitchLink-Installer-Windows-x64.exe` — 双击运行（无需管理员权限）。
- **Linux：** `SwitchLink-Installer-Linux-x86_64.AppImage` — 执行 `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage`（不要加 `sudo`）后运行。

1. 在安装器窗口中选择语言并点击 **Next**。
2. 用 USB 连接 Switch，打开 **hbmenu** → **DBI** → **`Run MTP responder`**（或通过 Hekate USB Mass Storage / 读卡器挂载 SD 卡）。
3. 看到 **Nintendo Switch detected!** 后点击 **Install**（写入 `SD:/switch/switchlink/switchlink.nro`）。
4. 在 Switch 上启动 SwitchLink，并在主界面按 **`-`** 将图标添加到主界面。

### 方式二：手动安装 `.nro`

在 macOS 上，请按照以下步骤手动安装。可通过 Hekate USB Mass Storage 用 USB 连接并挂载 SD 卡，也可以使用读卡器。

1. 从 [**Releases**](../../releases) 下载 `switchlink.nro`。
2. 复制到 `sdmc:/switch/switchlink/switchlink.nro`。
3. 按住 **`R`** 启动任意已安装游戏以全内存模式打开 **Homebrew Menu**，然后启动 SwitchLink（按 **`-`** 可创建主界面快捷方式）。

> **初始推荐：** 原厂频率下建议从 **1080p @ 60 FPS**、**30–35 Mbps** 或 **Auto** 码率开始。`90/120 FPS` 和 `1440p` 属于负载更高的可选模式（Switch 屏幕本身为 60 Hz）。

### 首次连接与快捷键

1. 在 Steam 中开启 **Remote Play**，将两台设备连入同一局域网，然后在 SwitchLink 中选择电脑（`Y` 重新扫描，`X` 手动输入 IP）。
2. 在 PC 端 Steam 中输入 Switch 屏幕上显示的 PIN 码（若主机要求独立的 4–8 位连接 PIN，则在 Switch 上输入）。

| 快捷键 | 功能 |
| :--- | :--- |
| **`-`** *（主界面）* | 在主界面添加 / 更新 SwitchLink 快捷方式 |
| **`L + R + +`** *（串流中）* | 打开 SwitchLink 侧边菜单（滤镜、统计、音频缓冲、触屏、退出/断开） |
| **`L + R + -`** *（串流中）* | 打开 / 关闭 Steam Big Picture 叠层 |

<details>
<summary><b>常见问题</b>（Linux 画面捕获、Steam Input 陀螺仪）</summary>

- **Linux — 第三方启动器（Rockstar、EA、Ubisoft）、桌面模式或 Steam 侧边叠层黑屏：** 使用 `steam -pipewire` 启动 Steam，在屏幕共享弹窗中选择显示器，勾选 **Remember / Restore on future sessions** 并点击 **Share**。
- **PC 游戏中陀螺仪无响应：** Steam Input 默认模拟 Xbox 360 手柄（无陀螺仪）。请在 Steam 游戏 **Controller Settings** → **Gyro Behavior** 中设置为 **As Mouse** 或 **As Joystick**。

</details>

---

<a id="build"></a>

## 从源码编译

```bash
git clone --recurse-submodules https://github.com/Onizuk0/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

编译过程会自动生成 RomFS 资源、编译着色器和 `build-switch/switchlink.nro`，运行全部 **项主机自动化测试**，并将安装器打包至 `dist/`。

<details>
<summary><b>所需 devkitPro 与主机依赖</b></summary>

安装 **devkitPro**（`devkitA64`）与 Switch 开发包：

```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-libpng switch-mbedtls switch-libopus switch-zlib
```

主机端构建工具：`git`、`python3`、`cmake`、`ninja`、`gcc`、`g++`、`imagemagick`、`squashfs-tools`、`libpng-dev`、`libjpeg-dev`、`libcurl4-openssl-dev`、`libmbedtls-dev`、`libprotobuf-c-dev`、`libsdl2-dev`、`libsdl2-ttf-dev`、`libmtp-dev`、`g++-mingw-w64-x86-64`。

</details>

---

## 致谢

本项目基于 Switch 自制软件社区的开源成果构建：**[`nsteamlink`](https://github.com/kxn/nsteamlink)**（协议逆向与系统集成参考）、**[`ihslib`](https://github.com/mariotaku/ihslib)**、**[`deko3d`](https://github.com/devkitPro/deko3d)**、**[`libnx`](https://github.com/switchbrew/libnx)**、**`switch-ffmpeg`（`NVTEGRA`）**、**[`protobuf-c`](https://github.com/protobuf-c/protobuf-c)** 与 **[`nx-hbloader`](https://github.com/switchbrew/nx-hbloader)**。

---

<a id="ai-reference"></a>

<details>
<summary><b>技术参考（供 AI 助手与开发者阅读）</b> — 点击展开</summary>

### 给 AI 助手的上下文说明
- 项目：**SwitchLink v1.7.0-alpha**（`CMakeLists.txt` 中 `project(switchlink VERSION 1.7.0 LANGUAGES C CXX)`）。
- 开发方式：在 AI 协助下开发（vibecoded），在真实 Nintendo Switch 主机上手动测试，并包含 `tests/run_tests.sh` 中的 **自动化主机测试**。
- **重要提示：** 请**不要**为 SwitchLink 编造或引用任何延迟、解码耗时或渲染耗时数据；目前尚未进行正式延迟测量。
- 定位：原生 Nintendo Switch 自制客户端，用于 **Steam Remote Play**（及兼容的 **AnySteamLink** 主机），基于 C++20/C11、`deko3d` 直接渲染与 Tegra NVDEC 硬件解码。

### 技术栈与依赖
- 语言与构建：C++20（`-Wall -Wextra -Werror -Wno-unknown-pragmas`）、C11、CMake >= 3.22、Ninja、devkitA64 / `Switch.cmake`、`uam` GLSL 着色器编译器。
- 主机库：`libnx`、`deko3d`、`switch-ffmpeg`（`libavcodec`、`libavutil`、`libswscale`、`AV_PIX_FMT_NVTEGRA`）、`switch-sdl2`、`switch-sdl2_ttf`、`switch-libopus`、`switch-curl`、`switch-libjpeg-turbo`、`switch-libpng`、`switch-mbedtls`、`switch-zlib`。
- 第三方与补丁：`third_party/protobuf-c`、`third_party/ihslib`（CMake 配置时自动应用：`ihslib-high-fps-upgrade.patch`、`ihslib-stability-upgrade.patch`、`ihslib-security-upgrade.patch`、`ihslib-game-icon-upgrade.patch`、`ihslib-pin-retry-upgrade.patch`、`ihslib-bridge-upgrade.patch`、`ihslib-rumble-upgrade.patch`、`ihslib-switchlink.patch`、`ihslib-asl.patch`）。

### 仓库结构
- `src/main.cpp` — 程序入口。
- `src/core/`：
  - `config.hpp` / `config.cpp` — `AppConfig`、`StreamProfile`、`GameProfile`、`SavedHost`、`RecentGame`、`GameShortcut`、配置持久化、校验、MAC 解析与摇杆死区。
  - `i18n.hpp` / `i18n.cpp` / `i18n_defaults.inc` / `i18n_legacy.inc` — 8 种界面语言（EN、RU、ES、DE、PT、ZH-CN、JA、KO）。
  - `logger.hpp` / `logger.cpp` — 文件日志。
  - `platform.hpp` / `platform.cpp` — Horizon OS 辅助接口。
  - `release_updater.hpp` / `release_updater.cpp` / `github_releases.hpp` — 应用内 `.nro` 更新器。
  - `ui_sounds.hpp` / `ui_sounds.cpp` — 程序化 48 kHz 立体声界面音效合成器（9 种音效：`paid`、`landed`、`drift`、`hail`、`purr`、`perk`、`glide`、`latch`、`boot`；正弦/三角/方波、biquad 滤波、`std::tanh` 软限幅；无外部音频文件）。
  - `cover_loader.hpp` / `cover_loader.cpp` — 游戏封面加载（616×353 比例）。
  - `game_icon.hpp` / `game_icon.cpp` / `icon_source.cpp` — 图标获取（`https://api.steamcmd.net/v1/info/<appid>`、串流图标、本地 PNG/JPEG/ICO）。
  - `shortcut_options.hpp` / `shortcut_options.cpp` — 名称上限（`35` 字符）、HEX 解析、图片路径校验。
  - `shortcut_package.hpp` / `shortcut_package.cpp` / `shortcut_template.c` — `NSLFWD01` 三 NCA 转发器构建器。
  - `shortcut_installer.hpp` / `shortcut_installer.cpp` / `game_shortcuts.hpp` / `game_shortcuts.cpp` — 机上封包签名与注册。
  - `host_keys.hpp`、`telemetry.hpp`。
- `src/stream/`：
  - `steam_client.hpp` / `steam_client.cpp` — `ihslib` 会话生命周期、发现、配对、Wake-on-LAN、直连 IP / ASL、`NetworkTest`、遥测与串流循环。
  - `stream_governor.hpp` — 实时 capped-VBR 码率与动态分辨率控制器（`StreamGovernor`）。
  - `audio_pacer.hpp` — 抖动缓冲与时钟漂移重采样器（`AudioPacer`）。
- `src/video/`：
  - `video_decoder.hpp` / `video_decoder.cpp` — `switch-ffmpeg` NVDEC 解码器，输出 `AV_PIX_FMT_NVTEGRA`。
  - `decode_queue_policy.hpp` — 压缩包队列深度/时效限制（`DecodeQueuePolicy`）与关键帧恢复。
  - `nal_inspector.hpp` / `nal_inspector.cpp` — NAL 单元检查。
- `src/ui/`：
  - `deko_renderer.hpp` / `deko_renderer.cpp` — `deko3d` 交换链、NVDEC 表面导入、GPU 时间戳与四边形渲染。
  - `shaders/quad.vert` 与 `shaders/quad.frag` — GLSL 460，经 `uam` 编译为 `.dksh` 并嵌入为 `sl_quad_vert` / `sl_quad_frag`。
  - `app_ui.hpp` / `app_ui.cpp` / `settings_layout.hpp` / `theme.hpp` — 主界面、设置页、串流侧边菜单、叠层及焦点管理。
  - `shortcut_editor.hpp` / `shortcut_editor.cpp` — 三标签页快捷方式编辑器（`Icon`、`Name`、`Background`）。
- `cmake/` — `prepare_assets.py`（RomFS `.rgba` 资源与 `icon_256.jpg`）、`shortcut_characters.py`（`shortcut_characters.inc`）、`EmbedBinary.cmake`。
- `installer/` — `linux_installer.cpp` + `linux_mtp.hpp`、`win_installer.cpp` + `win_mtp.hpp` + `win_strings.hpp`、`build_installers.sh`。
- `tests/` — `run_tests.sh`、`test_framework.hpp`、`main.cpp`、`test_client.cpp`、`test_config.cpp`、`test_i18n_logger.cpp`、`test_video_fec.cpp`、`test_shortcuts.cpp`、`test_artifacts_contracts.cpp`、`test_stability.cpp`、`test_bridge.cpp`、`test_release.cpp`、`test_settings.py`。
- `docs/images/` — `main_menu.jpg`、`edit_shortcut_menu.jpg`、`settings_application_page.jpg`、`connecting_to_pc.jpg`。

### 构建流水线（`CMakeLists.txt`）
1. 校验 `third_party/ihslib` 与 `third_party/protobuf-c` 子模块存在。
2. 对 `ihslib` 应用升级补丁及 SwitchLink/ASL 完整补丁。
3. 通过 Python 生成 `shortcut_characters.inc`、RomFS 资源与 `icon_256.jpg`。
4. 使用 `uam` 将 `src/ui/shaders/quad.{vert,frag}` 编译为 `.dksh` 并嵌入为 C 数组。
5. 链接 `protobuf-c-static`、`ihslib`、`ihslib-hid-sdl`、`switchlink_core` 与 `switchlink`（`nx_generate_nacp`，作者 `ixenet`，`nx_create_nro`）。
6. `switchlink_tests` 目标（`ALL`）：运行 `tests/run_tests.sh`（`-std=c++20 -O2 -Wall -Wextra -Werror`）。
7. `switchlink_installers` 目标（`ALL`）：运行 `installer/build_installers.sh` 打包 `dist/SwitchLink-Installer-Linux-x86_64.AppImage` 和 `dist/SwitchLink-Installer-Windows-x64.exe`。

### 线程模型与 Horizon OS 集成
- 通过 `svcSetThreadCoreMask` 绑定核心（如 `src/stream/steam_client.cpp` 中调用 `svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 0x7)`）：
  - **Core 0：** UI 主循环、`deko3d` 提交、VSync 等待、手柄/IMU/触屏轮询及程序化 UI 音效。
  - **Core 1：** `IHSVideo` 组包、Cauchy RS FEC 恢复、`VideoDecoder`（NVDEC）、20 秒 `NetworkTest`。
  - **Core 2：** `IHSSession` UDP I/O、Opus 48 kHz 立体声解码与独立 HD 震动工作线程。
- UDP 接收缓冲（`third_party/ihslib/src/platforms/ihs_udp_posix.c`）：广播发现套接字使用 `SO_RCVBUF = 32 KB`（节省 `bsd:u` 内存）；Switch 媒体套接字尝试 `1 MB`，回退 `512 KB` / `256 KB`。
- 单流 `audout` 交接：进入串流前暂停 UI 音频，退出后恢复，避免与游戏 Opus 音频冲突。
- Applet 焦点管理（`src/ui/app_ui.cpp`）：轮询 `appletGetFocusState() == AppletFocusState_InFocus`，失焦时（如按下 HOME）重置按键、摇杆、震动与触点。

### 视频管线与着色器
- 解码器（`src/video/video_decoder.cpp`）：通过 `switch-ffmpeg` 解码 H.264/HEVC 到 `AV_PIX_FMT_NVTEGRA`。锁定 `ctx->framerate = AVRational{1000, 1}` 以防止 Tegra NVDEC 动态降频至最低频率。
- Zero-copy 导入（`src/ui/deko_renderer.cpp`）：将 NVDEC block-linear 表面（`DkTileSize_TwoGobs`）直接作为 `DkImageFormat_R8_Unorm`（亮度）与 `DkImageFormat_RG8_Unorm`（色度）导入 `deko3d`，无需 CPU 回读或 OpenGL/Mesa。
- 片段着色器模式（`src/ui/shaders/quad.frag`，GLSL 460）：
  - `VideoFilter::Bilinear`：硬件双线性采样 + TPDF 抖动（`(n1 - n2) * (0.75 / 255.0)`）抑制 8-bit 色带。
  - `VideoFilter::Lanczos2`：16-tap（4×4）加窗 sinc 亮度重建 + TPDF 抖动。
  - `VideoFilter::Lanczos2Sharp`：16-tap Lanczos2 + AMD FidelityFX 风格对比度自适应锐化（`wCas = -0.185 * amp`，钳制在邻域 `[mn, mx]`）+ TPDF 抖动。
- 解码队列策略（`src/video/decode_queue_policy.hpp`）：
  - `requested_fps <= 60`：容量 `3`（低延迟）或 `8`；时效上限 `(low_latency ? 2 : 4) * (34 ms @ 30 FPS | 17 ms @ 60 FPS)`。
  - `requested_fps > 60`（`90`/`120 FPS`）：容量 `2`（低延迟）或 `4`；预算 `ceil(periods * 1e9 / clamp(target_fps, 60, 120))`。
  - 恢复逻辑（`recovery_start`）：仅保留剩余容量内最新未过期的关键帧及连续依赖帧。
  - 主动跳帧与解码丢帧分开统计；渲染器始终取最新解码帧。

### [SwitchLink Bridge · SLB1](README.md#switchlink-bridge)

SwitchLink Bridge 支持实验性互联网直连。电脑端单独开发。

### 串流协议、FEC、StreamGovernor 与 AudioPacer
- 发现与认证：Steam Remote Play（`UDP 27036`）及 **AnySteamLink (ASL)**（`UDP 27047`）探测。支持可选 4–8 位连接 PIN 与 Wake-on-LAN（`SavedHost::wake_mac`）。
- Cauchy Reed-Solomon FEC（`third_party/ihslib/src/session/channels/fec_decoder.c`）：`UnreliableFEC`（`type = 11`），基于本原多项式 `0x11d` 的 `GF(256)` 运算。
- 20 秒原生 `NetworkTest`：逐步拉升码率并推荐掌机/底座配置（上限 `35000 kbps`）。
- 遥测：1 Hz `CFrameStatsListMsg`，上报解码/上传/显示/丢帧统计用于 Steam 主机自适应码率。
- `StreamGovernor`（`src/stream/stream_governor.hpp`）：
  - 显式 capped-VBR 模式（`kMinBitrateKbps = 3500`）。
  - 仅对真实网络丢包（`video_missing_packets` / 网络音频丢弃）做出反应，忽略 0% 丢包时的 VBR 低谷（视觉小说、菜单、2D 游戏）和本地 SDL 消耗。
  - 开启 `dynamic_resolution` 时沿 7 级 16:9 阶梯逐级调节：`2560×1440` → `1920×1080` → `1600×900` → `1408×792` → `1280×720` → `1152×648` → `960×540`（冷却 2500 ms），丢包恢复后逐步升回。
  - 关闭 `dynamic_resolution` 时维持干净码率下限并保留主机画质预设。
- `AudioPacer`（`src/stream/audio_pacer.hpp`）：
  - 播放初期保持暂停直至建立初始缓冲垫。
  - 在宽死区外以 `±0.35%`（`±3500 ppm`）上限平滑重采样（死区内精确 `1.0`），吸收 PC 与 Switch 时钟漂移且无明显变调。
  - 区分正常 SDL `audren` 拉取（`<= 50 ms`）、DTX 静音（`>= 130 ms`）与真实网络饥饿（`51..129 ms` 且队列为空）。
  - 严重溢出（`>= cap_ms`）时执行 64 采样交叉淡化而非硬裁切。

### 输入、HD 震动与配置模型
- 手柄模拟（`third_party/ihslib/src/hid/sdl/`）：**Nintendo Switch Pro Controller（`0x057e:0x2009`）**，含 6 轴 IMU。
- HD 震动线程（`sdl_hid_write.c`）：独立 `"hid"` 服务会话与 IPC `206`，丢弃超过 `250 ms`（`250000000 ns`）的旧指令，支持配对 Joy-Con 高低频拆分及 47 字节 DualSense 报告解析。
- 配置项（`src/core/config.hpp`）：
  - `handheld` 与 `docked` 独立 `StreamProfile`，以及按游戏覆盖的 `GameProfile`（`game_profiles`）。
  - `ProfilePreset`：`Low`、`Medium`、`High`、`VeryHigh`、`Custom`。
  - `StreamResolution`：`720p`（1280×720）、`900p`（1600×900）、`1080p`（1920×1080）、`1440p`（2560×1440；上限 60 FPS）。
  - `fps`：`30`、`60`、`90`、`120`（≤ 1080p）。
  - `bitrate_kbps`：`-1`（Auto）、`0`（Unlimited / 100M）、手动 `2000..50000`（`kRecommendedMaxBitrateKbps = 35000`）。
  - `CodecPreference`：`Auto`、`H264`、`HEVC`（默认 `HEVC`）。
  - `StreamLaunchMode`：`BigPicture`、`Desktop`。
  - 其他选项：`fec_enabled`、`low_latency_video`、`low_latency_audio`、`fast_vsync_input`、`touch_input_enabled`、`auto_reconnect`、`left_stick_deadzone`、`right_stick_deadzone`、`ui_sound_volume`、`stream_volume`、`overlay_enabled`、`language_index`（`kLanguageCount = 8`）。

### 主界面快捷方式、应用内更新与 PC 安装器
- 主应用 Title ID：`0x010053574c4b2000`（`src/core/shortcut_installer.hpp`）。
- 游戏快捷方式前缀：`0x0100580000000000`（掩码 `0x000000ffffffe000`，从近期列表移除后仍保留）。
- 包格式：内嵌 `NSLFWD01` 三 NCA 明文模板（基于 `nx-hbloader`），机上通过 `splCrypto` 封包签名并经 `ncm` / `ns` 注册。
- 自定义项：`Icon`（`https://api.steamcmd.net/v1/info/<appid>`、串流图标或 `/switch/switchlink/icons/` 起浏览的本地 PNG/JPEG/ICO，上限 16 MiB；可选 SwitchLink 徽章）、`Name`（1–35 字符，需含字母或数字）、`Background`（最多 6 个采样色、预设、`#RRGGBB` 或自动 `Accent`）。
- 更新器（`src/core/release_updater.hpp`）：比较版本号与发布渠道、进度计算（`compute_download_percent`）、校验 `NRO0` / `ASET` / `NACP`（名称 `"SwitchLink"` 及 `NACP + 0x3060` 处版本匹配）、备份至 `.previous`、原子替换及失败回滚。
- PC 安装器（`installer/`）：
  - Linux：`SwitchLink-Installer-Linux-x86_64.AppImage`（Type 2 AppImage，内置 `SDL2` 与 `libmtp`）。
  - Windows：`SwitchLink-Installer-Windows-x64.exe`（原生独立 Win32/WPD，无需管理员权限）。
  - 已验证系统：Windows 10 22H2、Windows 11 26H2、Debian 13、CachyOS 261122、Fedora 45。

### 已知问题诊断
1. **Linux 第三方启动器（Rockstar / EA / Ubisoft）、Steam 侧边叠层（`L+R+-`）与桌面模式：**
   - 日志：`streaming_log.txt` 中出现 `Unable to capture video: k_ECaptureFailedReasonPipewireRequired`。
   - 原因：直启 Steam 游戏使用 `GameOverlay_MovieStream`（Vulkan/OpenGL 钩子），而外部启动器子进程、侧边叠层和桌面模式依赖 `Desktop_MovieStream`（PipeWire）。
   - 解决：使用 `steam -pipewire` 启动，在共享弹窗选择显示器，勾选 **Remember / Restore on future sessions** 并分享。
2. **陀螺仪（6 轴 IMU）在 PC 游戏中默认未启用：**
   - 原因：Steam Input 默认模拟无陀螺仪的 Xbox 360（XInput），保持 `COMMAND_SET_SENSOR_ENABLED=0`。
   - 解决：在 **Controller Settings** → **Gyro / Gyro Behavior** 中设为 **As Mouse** 或 **As Joystick**（切换为 `COMMAND_SET_SENSOR_ENABLED=1`）。

### 主机自动化测试套件
- 脚本：`tests/run_tests.sh`（随 `cmake --build build-switch` 自动执行）。
- 模块：`test_client.cpp`、`test_config.cpp`、`test_i18n_logger.cpp`、`test_video_fec.cpp`、`test_shortcuts.cpp`、`test_artifacts_contracts.cpp`、`test_stability.cpp`、`test_bridge.cpp`、`test_release.cpp`、`test_settings.py`。

### 致谢与自 `nsteamlink` 借鉴的内容
尽管 SwitchLink 采用独立的 C++20/`deko3d` 架构、HEVC 管线、自定义着色器、`StreamGovernor`、`AudioPacer`、快捷方式编辑器和界面，以下协议与 Horizon OS 设计借鉴自 [`nsteamlink`](https://github.com/kxn/nsteamlink) 及其 `STEAMLINK_PROTOCOL_RE.md`：
1. 原生 Steam `NetworkTest` 协议（`network_test = true`、无 `steamid` 的 `AuthenticationRequest`、3× `KeepAlive` + `Heartbeat`、`StartNetworkTest` 参数 `frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`、`SetTargetBitrate` 爬升、通道 3 测试包、通道 2 `CFrameStatsListMsg`）。
2. `UnreliableFEC`（`type = 11`）8 字节包头（`L`、`S`、`m`）及 `GF(256)`（`0x11d`）上 Cauchy 矩阵求逆 `inv[(m + j) ^ i]`。
3. 1 Hz `CFrameStatsListMsg` 帧遥测，驱动主机端自适应码率。
4. 200 Hz HD 震动架构（独立 `"hid"` 会话、IPC `206`、丢弃 > 250 ms 旧帧、Joy-Con 拆分与 47 字节 DualSense 报告解析）。
5. 主界面转发器模板（基于 `nx-hbloader` 的 `NSLFWD01` 三 NCA、`splCrypto` AES-XTS 封包与 `ncm`/`ns` 注册）。
6. Applet 焦点生命周期及失去 `AppletFocusState` 时的多点触控与输入重置。

其他核心库：[`ihslib`](https://github.com/mariotaku/ihslib)（Mariotaku）、[`deko3d`](https://github.com/devkitPro/deko3d)（fincs）、[`libnx`](https://github.com/switchbrew/libnx) 与 `switch-ffmpeg`（`NVTEGRA`）（devkitPro 与 averne）、[`protobuf-c`](https://github.com/protobuf-c/protobuf-c)、[`nx-hbloader`](https://github.com/switchbrew/nx-hbloader)。

</details>
