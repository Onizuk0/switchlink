<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="120" height="120">
</p>

<h1 align="center">SwitchLink</h1>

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

# SwitchLink

**SwitchLink** 是一个高性能的原生 Nintendo Switch 自制程序客户端（`.nro`），面向 **Steam Remote Play（家庭内串流）** 从头构建，围绕硬件加速的 **HEVC (H.265)** 解码、直接的 **零拷贝 `deko3d`** GPU 渲染、**Late Latching**、**16 抽头 Lanczos2 + AMD FidelityFX CAS** 超分辨率、**Cauchy Reed-Solomon FEC** 以及面向主机的现代仪表盘界面。借助 [AnySteamLink](https://github.com/Onizuk0/anysteamlink)，还可以串流非 Steam 游戏和应用。

> **关于开发的说明（AI / Vibe-Coded 项目）：**
> SwitchLink 是一个 vibe-coded 项目，借助 AI 迭代式开发，并结合 Nintendo Switch（Tegra X1）上的实机性能分析，同时由每次构建都会运行的、包含 **223 项严格单元测试与二进制契约测试** 的自动化主机测试套件把关。

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink Main Menu" width="860">
</p>

---

## 亮点与实机性能

以下数据在零售版 Nintendo Switch 硬件上测得（Horizon OS，Tegra X1 + BCM4356 5 GHz Wi-Fi，从搭载 NVIDIA RTX 2080 的主机端串流）：

- **1080p @ 60 FPS（HEVC，30–40 Mbps）：** NVDEC 硬件解码耗时 **2.4–3.7 ms**，`deko3d` GPU 渲染（16 抽头 Lanczos2 + AMD CAS + 抖动）耗时 **约 1.3–1.4 ms**，稳定锁定 **60.0 FPS**，零丢帧。
- **720p @ 60 FPS（HEVC）：** NVDEC 硬件解码耗时 **0.7–1.7 ms**，稳定锁定 **60.0 FPS**。
- **超采样支持：** 掌机模式下支持 **900p / 1080p** 超采样（经 16 抽头 Lanczos2 降采样至 720p），底座模式下支持 **1440p** 超采样（降采样至 1080p；最高 60 FPS，不推荐日常使用）。
- 游戏磁贴保留 **616 × 353** 封面的原始宽高比；电脑磁贴的尺寸保持不变。

### 高帧率串流（v1.5.0）

SwitchLink 支持请求 **30、60、90 和 120 FPS** 的串流（最高 1080p；1440p 仅支持 30/60 FPS）。Switch 屏幕仍以 60 Hz 刷新：提高串流帧率可以在每次刷新时提供更新的画面，从而降低延迟。90/120 FPS 模式下，解码队列最多容纳四个等待处理的数据包（低延迟模式下为两个），并根据主机的目标帧率限制数据包的等待时间。渲染器使用最新解码的画面，并将主动跳过的帧与实际丢帧分别统计。

初步测试中，两块屏幕同时显示计时器，并使用 Google Pixel 8 以 1/8 速度的慢动作模式拍摄。测得 Switch 相对于 PC 显示器的画面延迟如下（每种模式测量三次）：

| 串流模式 | 平均画面延迟 |
| :--- | ---: |
| 1080p @ 60 FPS | 53.7 ms |
| 1080p @ 120 FPS | 38.7 ms |
| 720p @ 120 FPS | 40.3 ms |

这些数据是两块屏幕之间的估算时间差，并非完整的输入到画面显示延迟。实际结果取决于主机、网络及解码负载。

### 推荐串流设置

- **1080p @ 60 FPS，30–35 Mbps 或自动码率**是掌机和底座模式的推荐起始设置。
- **90/120 FPS：** 可选的低延迟模式，会增加解码和网络负担。如果出现卡顿或延迟累积，请降低码率或切回 60 FPS。1080p/120 FPS 测试中，35 Mbps 比更高码率明显稳定。
- **超过 35 Mbps：** 不推荐未超频的主机使用。更高码率仍可供超频主机选择，但即使网络速度很快也可能出现丢帧。
- **1440p：** 底座模式下的可选超采样设置，因负载较高，不推荐日常使用。**极高**预设现已在两种模式下统一采用 1080p/60 FPS、35 Mbps；内置预设均不要求启用上述高负载设置。
- 设置界面提供针对高负载选项的警告、完整说明及底部的当前配置摘要。网络测试显示平均延迟，并将推荐配置的码率限制在 35 Mbps。

---

## 核心工程方案

1. **零拷贝 NVDEC -> `deko3d` 视频管线（不使用 OpenGL / 不使用 Mesa / 不做 CPU 拷贝）：**
   - 通过 `switch-ffmpeg` 将 H.265 (HEVC) 与 H.264 (AVC) 直接解码到 `AV_PIX_FMT_NVTEGRA` 硬件表面。
   - 通过锁定 `ctx->framerate = {1000, 1}`，避免 Tegra NVDEC 动态调频将频率降至 180 MHz。
   - 将 NVDEC block-linear 表面（`DkTileSize_TwoGobs`）直接导入 `deko3d`（`DkImage` 亮度 `R8_Unorm` + 色度 `RG8_Unorm`），无需 CPU 回读或 VIC DMA 拷贝。
2. **3 种自定义 `deko3d` GLSL 缩放与重建模式（`quad.frag`）：**
   - **Bilinear：** 硬件双线性采样，配合抗色带抖动。
   - **Lanczos2：** 真正的 16 抽头（$4 \times 4$ 核）窗函数 sinc 亮度重建。
   - **Lanczos2 + Sharp（AMD FidelityFX CAS）：** 将 16 抽头 Lanczos2 与对比度自适应锐化（动态增强中等对比度纹理，同时保护高对比度文字与边缘免受振铃）以及**三角（TPDF）抖动**相结合，消除暗部渐变中的 8 位色带。
3. **VSync Late Latching 与 125–200 Hz 全量输入轮询：**
   - 不再在 VSync 之后立即渲染、让帧在交换链队列中闲置约 15 ms，而是由核心 0 在提交耗时 1.4 ms 的 `deko3d` GPU pass 之前，在条件变量上最多等待 **10 ms** 以取得最新的 NVDEC 帧 —— 从而将运动到光子延迟削减 **7–12 ms**。
   - 在 Late Latching 窗口期内，SwitchLink 以 **125–200 Hz** 轮询按键、摇杆与**六轴 IMU（陀螺仪 + 加速度计）**，将手柄输入延迟减半。
4. **Horizon OS 上严格的 3 核线程亲和性（`svcSetThreadCoreMask`）：**
   - **核心 0：** 主 UI 循环、`deko3d` 命令缓冲区提交、VSync Late Latching、125–200 Hz 手柄/IMU/触摸轮询，以及程序化 UI 音效。
   - **核心 1：** `IHSVideo` 数据包重组、Cauchy Reed-Solomon FEC 恢复、`VideoDecoder`（NVDEC 工作线程），以及 20 秒网络基准测试工作线程。
   - **核心 2：** `IHSSession` UDP 套接字 I/O（`SO_RCVBUF = 1 MB`）、Opus 48 kHz 立体声音频解码，以及专用的 **200 Hz（5 ms）HD Rumble 工作线程**。
5. **Cauchy Reed-Solomon FEC（`type = 11`）与原生 20 秒网络基准测试：**
   - 完整的 `GF(256)`（本原多项式 `0x11d`）Cauchy 矩阵解码器可即时恢复丢失的 UDP 视频分片，无需等待网络重传。
   - 内置的 20 秒原生 Steam `NetworkTest` 会将主机码率逐步提升至 Switch Wi-Fi 芯片的物理上限（约 48–61 Mbps），严格在非缓冲膨胀阶段采样 RTT/抖动，并自动推荐最佳的**掌机**与**底座**配置档。
   - 通过 `CFrameStatsListMsg` 上报实时帧遥测（`DecodeBegin/End`、`UploadBegin/End`、`Displayed/Dropped`），使 Steam 的 **Auto Bitrate** 模式能够动态适配。
6. **程序化 PolyBLEP UI 合成器与单流 `audout` 交接：**
   - 启动时用纯 C++ 合成 9 个立体声 48 kHz UI 音效，使用 PolyBLEP 振荡器、双二阶低通滤波器、指数包络与软 `tanh` 限幅 —— 无需任何外部 `.wav`/`.ogg` 文件。
   - 进入串流前自动挂起 UI 音频设备，退出时恢复，避免 Horizon OS `audout` 与 20 ms（960 采样）Opus 游戏音频之间的单流冲突。
7. **一键 Switch HOME 菜单转发器安装器：**
   - 在主界面按下 `[-]` 会生成 `NSLFWD01` 三 NCA 包（`0x010053574c4b2000`），使用主机密钥在设备端通过 `splCrypto` 封装 NCA 头，并通过 `ncm` 与 `ns` 将快捷方式直接注册到 Nintendo Switch HOME 菜单。

<p align="center">
  <img src="docs/images/settings_handled_page.jpg" alt="SwitchLink Handheld Settings" width="860">
</p>

---

## 对比：SwitchLink vs. nsteamlink vs. Moonlight-NX

| 功能 | **SwitchLink** | **nsteamlink** | **Moonlight-NX** |
| :--- | :--- | :--- | :--- |
| **串流协议** | **原生 Steam Remote Play**（无需额外主机端软件） | **原生 Steam Remote Play**（无需额外主机端软件） | **GameStream / Sunshine**（需在 PC 上安装 Sunshine/Apollo） |
| **非 Steam 游戏** | **支持，通过 [AnySteamLink](https://github.com/Onizuk0/anysteamlink)** | 无内置支持 | 支持，通过 Sunshine/Apollo |
| **主机兼容性** | Steam，以及用于非 Steam 游戏和应用的 **AnySteamLink** | Steam | Sunshine/Apollo |
| **主机配对管理** | 可忘记已配对的电脑，并通过 PIN 重新配对；主机要求时可输入连接 PIN（4–8 位） | 视版本而定 | 在 Sunshine/Apollo 中管理配对 |
| **视频编解码器** | 通过 Tegra NVDEC 支持 **HEVC (H.265)** 与 **H.264 (AVC)** | 仅 H.264 (AVC) | 通过 Tegra NVDEC 支持 HEVC (H.265) 与 H.264 (AVC) |
| **GPU 渲染器** | **直接零拷贝 `deko3d`**（`AV_PIX_FMT_NVTEGRA`） | 零拷贝 `deko3d` | OpenGL / `deko3d`（取决于分支） |
| **放大 / 缩小着色器** | **3 种模式：** Bilinear、**16 抽头 Lanczos2**、**Lanczos2 + AMD CAS + TPDF 抖动** | 仅 Bilinear | Bilinear |
| **超采样分辨率** | **720p、900p、1080p、1440p** | 720p、1080p | 720p、1080p、1440p |
| **独立的掌机 / 底座配置档** | **是**（插拔底座时自动切换，各含 5 个预设） | 否（单一全局配置档） | 否（单一活动配置档） |
| **VSync Late Latching 与 125–200 Hz 输入** | **是**（最高 10 ms Late Latching + 125–200 Hz IMU/按键） | 标准 60 Hz 帧循环 | 标准帧节奏 |
| **串流内实时侧边菜单（`L+R++`）** | **是**（实时切换滤镜、叠加层、音频缓冲、125 Hz 输入、退出游戏） | 否 | 仅叠加统计信息 |
| **20 秒可视化网络基准测试** | **是**（实时频谱图 + 自动掌机/底座推荐） | 基础网络测试 | 无内置可视化基准测试 |
| **一键 HOME 菜单快捷方式（`[-]`）** | **是**（设备端 `splCrypto` + `ncm`/`ns` 安装器） | 是 | 需外部 NSP 转发工具 |
| **一键 PC 图形安装器** | **是**（便携式 `.AppImage`、`.exe`、`.app`，支持 DBI MTP） | 否 | 否 |

---

## 致谢与借鉴自其他项目的内容

SwitchLink 建立在 Nintendo Switch 自制程序社区与开源逆向工程工作的基础之上：

### 借鉴并改编自 [`nsteamlink`](https://github.com/kxn/nsteamlink) 的内容
尽管 SwitchLink 采用全新的 C++20/deko3d 架构、HEVC 管线、自定义着色器与 UI 从零编写，但若干关键协议与系统集成方案是直接研究并改编自 **`nsteamlink`** 及其协议逆向工程文档（`STEAMLINK_PROTOCOL_RE.md`）的：
1. **原生 Steam `NetworkTest` 协议规范：** 以 `network_test = true` 握手、不带 `steamid` 的 `AuthenticationRequest`、$3\times$ 次 `KeepAlive` + `Heartbeat` 启动、`StartNetworkTest`（`frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`）、处理 `SetTargetBitrate` 爬升、在通道 3 接收测试数据包，以及在通道 2 上报 `CFrameStatsListMsg`。
2. **`UnreliableFEC`（`type = 11`）线上格式与 Cauchy RS 数学：** 8 字节 FEC 头布局（`L`、`S`、`m`），以及基于本原多项式 `0x11d` 的 `GF(256)` 上 Cauchy 矩阵求逆 `inv[(m + j) ^ i]`。
3. **1 Hz `CFrameStatsListMsg` 遥测：** 上报视频帧各阶段，以驱动 Steam 主机端的自动码率适配。
4. **200 Hz HD Rumble 架构：** 使用隔离的 `"hid"` 服务会话与 IPC 命令 `206`，丢弃超过 `250 ms` 的陈旧振动帧，在成对的 Joy-Con 上拆分低频与高频，并解析 47 字节的 Sony DualSense 振动报告。
5. **设备端 HOME 菜单快捷方式安装器：** `NSLFWD01` 明文三 NCA 模板结构（围绕 `nx-hbloader` 构建）、通过 `splCrypto` 在运行时封装 AES-XTS 头，以及通过 `ncm` 与 `ns`（IPC `16`）注册。
6. **Applet 焦点生命周期与多点触控：** 在按下 Switch `HOME` 键而失去焦点（`AppletFocusState`）时，重置手柄按键、摇杆、振动马达与活动触控点。

### 其他核心库与工具
- **[`ihslib`](https://github.com/mariotaku/ihslib)，作者 Mariotaku：** Steam 家庭内串流的基础 C 库（SwitchLink 对其做了大量扩展，加入了 FEC `type = 11`、`NetworkTest`、直接 IP 发现 ping、`CQuitRequest` 以及 Switch 六轴 IMU/HD Rumble）。
- **[`deko3d`](https://github.com/devkitPro/deko3d)，作者 fincs：** 面向 Nintendo Switch 的底层 Maxwell GPU 图形 API。
- **[`libnx`](https://github.com/switchbrew/libnx) 与 `switch-ffmpeg`（`NVTEGRA`），由 devkitPro 与 averne 提供：** Horizon OS 系统库与硬件加速 NVDEC 解码。
- **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c) 与 [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader)。**

---

## 安装指南

<p align="center">
  <img src="docs/images/connecting_to_pc.jpg" alt="Connecting to PC" width="860">
</p>

### 方法 1：一键便携式 PC 图形安装器（推荐用于 Linux 与 Windows）

从 [**Releases**](../../releases) 页面下载适用于你的操作系统的便携式安装器：
- **Linux：** `SwitchLink-Installer-Linux-x86_64.AppImage`（真正的 Type 2 AppImage，内置 `SDL2` 与 `libmtp` —— 可在 GNOME、KDE、Hyprland、Cosmic、XFCE 等桌面环境中使用，无需额外安装任何软件包）
- **Windows：** `SwitchLink-Installer-Windows-x64.exe`（原生独立的 Win32/WPD 二进制文件 —— 无需 PowerShell、无需 `.NET`、无需管理员权限）
- **macOS：** `SwitchLink-Installer-macOS.app` *（通用二进制；**注意：** 此安装器尚未在真实 macOS 硬件上测试，且 macOS 不原生支持 MTP —— 在 macOS 上强烈建议使用 **方法 2（手动安装 `.nro`）**）*

> **已测试并验证的安装器平台：**
> Windows 10 22H2 · Windows 11 26H2 · Debian 13 · CachyOS 261122 · Fedora 45

**步骤：**
1. **启动安装器：**
   - **Linux：** 运行 `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage`（使用小写 `+x`，**不要使用 `sudo`**），然后双击启动，或通过 `./SwitchLink-Installer-Linux-x86_64.AppImage` 启动。
   - **Windows：** 直接双击 `SwitchLink-Installer-Windows-x64.exe`（无需管理员权限）。
   - **macOS：** 建议改用手动安装（**方法 2**）。如果仍想尝试 `.app`，请右键点击 -> **打开**（或运行 `xattr -cr SwitchLink-Installer-macOS.app`），并通过 Hekate USB 大容量存储或 SD 卡读卡器挂载你的 Switch SD 卡。
2. 在安装器窗口中选择所需语言，然后点击 **Next**。
3. 用 USB 线将 Nintendo Switch 连接到 PC，在 Switch 上打开 **hbmenu**（相册 / Applet 模式亦可），启动 **DBI**，并选择 **`Run MTP responder`**（也可通过 Hekate USB 大容量存储或 SD 卡读卡器挂载 SD 卡）。
4. 当绿色指示灯确认 **Nintendo Switch detected!** 后，点击 **Install** —— 安装器会自动创建 `SD:/switch/switchlink/switchlink.nro`。
5. 在主机上启动 **SwitchLink**，并在主界面按下 **`[-]`**，即可将 **SwitchLink** 图标直接添加到 Nintendo Switch HOME 菜单！

---

### 方法 2：手动安装 `.nro`

1. 从 [**Releases**](../../releases) 页面下载 `switchlink.nro`。
2. 将 `switchlink.nro` 复制到 Nintendo Switch SD 卡的以下路径：
   ```text
   sdmc:/switch/switchlink/switchlink.nro
   ```
3. 在 Nintendo Switch 上，启动任意已安装游戏时按住 **`[R]`**，即可在全内存（Title Override）模式下打开 **Homebrew Menu**，然后启动 **SwitchLink**。
4. *（可选）* 在 SwitchLink 主界面按下 **`[-]`**，可将原生快捷方式直接安装到 Switch HOME 菜单。

---

### 方法 3：从源码构建

#### 前置要求
安装 **devkitPro**（`devkitA64`）及以下 Switch 软件包，并准备主机端构建工具（`cmake`、`ninja`、`gcc`、`g++`、`go`、`imagemagick`、`squashfs-tools`、`libsdl2-dev`、`libsdl2-ttf-dev`、`libmtp-dev`、`g++-mingw-w64-x86-64`）：
```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-mbedtls switch-libopus switch-zlib
```

#### 构建命令
```bash
git clone --recurse-submodules https://github.com/ixenet/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

在 `cmake --build build-switch` 期间，CMake 会自动：
1. 从 `assets/` 生成 RomFS `.rgba` 资源与符合 Switch 规范的 `icon_256.jpg`。
2. 通过 `uam` 编译 GLSL 着色器（`quad.vert`、`quad.frag`），并构建 **`build-switch/switchlink.nro`**。
3. 编译并运行 **含 223 项测试的自动化主机验证套件**（`tests/run_tests.sh`）。
4. 将便携式 Linux、Windows 与 macOS 安装器打包到 **`dist/`**，并把刚构建好的 `switchlink.nro` 嵌入其中。

---

## 按键与串流内热键

- **`[L] + [R] + [-]`（串流过程中）：** 在主机 PC 上打开 / 关闭 **Steam Big Picture 叠加层**。
- **`[L] + [R] + [+]`（串流过程中）：** 打开 **SwitchLink 串流内侧边菜单**（切换性能叠加层、在 Bilinear / Lanczos2 / Lanczos2 + Sharp 之间切换缩放滤镜、切换 60 ms / 125 ms 音频缓冲、切换 125 Hz 输入轮询、切换触摸屏、退出正在运行的 PC 游戏，或断开连接）。
- **`[-]`（SwitchLink 主界面）：** 安装 / 更新 Nintendo Switch HOME 菜单上的 SwitchLink 快捷方式。

---

## 已知问题与解决方案

1. **第三方游戏启动器（例如 GTA V / Rockstar Launcher）、Steam 侧边叠加层（`[L] + [R] + [-]`）以及 Linux 主机上的桌面模式：**
   - **症状：** 在 Linux 主机上，通过外部启动器启动的游戏（例如经由 Rockstar Games Launcher 启动的 *GTA V Enhanced Edition*、EA App 或 Ubisoft Connect）即使游戏窗口已经打开，也可能在 Switch 上不显示画面（Steam 的 `streaming_log.txt` 中出现 `Unable to capture video: k_ECaptureFailedReasonPipewireRequired`）。同样，按下 `[L] + [R] + [-]` 可能不显示 Steam Big Picture 快捷访问侧边菜单，而以 **Desktop** 启动模式连接时也可能无法启动视频串流。
   - **原因：** 直接从 Steam 启动的游戏使用 Vulkan/OpenGL 游戏叠加钩子（`GameOverlay_MovieStream`），无需桌面捕获即可工作。然而，作为第三方启动器子进程生成的游戏、合成后的 Steam 侧边叠加层以及桌面模式都依赖 Steam 的桌面/窗口捕获管线（`Desktop_MovieStream`），而这在现代 Linux / Wayland 会话中需要 PipeWire。
   - **解决方案：** 在 Linux PC 上以 `-pipewire` 参数启动 Steam：
     ```bash
     steam -pipewire
     ```
     在系统屏幕投射（screen-cast）门户对话框中选择显示器，勾选 **Remember / Restore on future sessions**，然后点击 **Share**。此操作可立即修复第三方启动器游戏、`[L] + [R] + [-]` Steam 侧边叠加层以及桌面模式的问题。

2. **陀螺仪（六轴 IMU）在 PC 游戏中默认无响应：**
   - **症状：** 尽管 SwitchLink 以原生 **Nintendo Switch Pro Controller（`0x057e:0x2009`）** 的身份串流完整的六轴陀螺仪与加速度计数据，但大多数 PC 游戏默认不会对倾斜主机作出反应。
   - **原因：** 默认情况下，主机 PC 上的 **Steam Input** 会为 PC 游戏模拟标准的 **Xbox 360 Controller（XInput）**。由于 Xbox 360 手柄规范不包含陀螺仪轴，除非在游戏的 Steam Input 配置档中启用陀螺仪映射，否则 Steam 会让传感器保持禁用（`COMMAND_SET_SENSOR_ENABLED=0`）。
   - **解决方案：** 在 PC 上的 Steam 中打开该游戏的 **Controller Settings** -> **Gyro / Gyro Behavior**，将陀螺仪设置为 **As Mouse (Gyro to Mouse)** 或 **As Joystick**。一旦在 Steam Input 中映射为鼠标或摇杆，Steam 会立即启用传感器串流（`COMMAND_SET_SENSOR_ENABLED=1`），并将主机动作转换为平滑的瞄准。
