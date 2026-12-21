<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="120" height="120">
</p>

<h1 align="center">SwitchLink</h1>

<p align="center">
  <b>English</b> ·
  <a href="README.ru.md">Русский</a> ·
  <a href="README.es.md">Español</a> ·
  <a href="README.de.md">Deutsch</a> ·
  <a href="README.pt.md">Português</a> ·
  <a href="README.cn.md">中文 (简体)</a> ·
  <a href="README.jp.md">日本語</a> ·
  <a href="README.kr.md">한국어</a>
</p>

# SwitchLink

**SwitchLink** is a high-performance, native Nintendo Switch homebrew client (`.nro`) for **Steam Remote Play (In-Home Streaming)** built from the ground up around hardware-accelerated **HEVC (H.265)** decoding, direct **zero-copy `deko3d`** GPU rendering, **Late Latching**, **16-tap Lanczos2 + AMD FidelityFX CAS** upscaling, **Cauchy Reed-Solomon FEC**, and a modern console-grade dashboard UI. With [AnySteamLink](https://github.com/Onizuk0/anysteamlink), it can also stream non-Steam games and applications.

> **Note on Development (AI / Vibe-Coded Project):**
> SwitchLink is a vibe-coded project engineered iteratively with the assistance of AI, paired with real-hardware profiling on the Nintendo Switch (Tegra X1) and guarded by an automated host test suite of **223 strict unit and binary-contract tests** executed on every build.

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink Main Menu" width="860">
</p>

---

## Highlights & Real-Hardware Performance

Measured on retail Nintendo Switch hardware (Horizon OS, Tegra X1 + BCM4356 5 GHz Wi-Fi, streaming from an NVIDIA RTX 2080 host):

- **1080p @ 60 FPS (HEVC, 30–40 Mbps):** NVDEC hardware decode in **2.4–3.7 ms**, `deko3d` GPU render (16-tap Lanczos2 + AMD CAS + dithering) in **~1.3–1.4 ms**, locked **60.0 FPS** with zero frame drops.
- **720p @ 60 FPS (HEVC):** NVDEC hardware decode in **0.7–1.7 ms**, locked **60.0 FPS**.
- **Supersampling Support:** **900p / 1080p** supersampling in Handheld mode (downsampled to 720p via 16-tap Lanczos2) and **1440p** supersampling in Docked mode (downsampled to 1080p; up to 60 FPS; not recommended for everyday streaming).
- Game tiles preserve the original **616 × 353** cover aspect ratio; computer tiles retain their original size.

### High frame rate streaming (v1.5.0)

SwitchLink supports **30, 60, 90 and 120 FPS** stream requests (up to 1080p; 1440p is limited to 30/60 FPS). The Switch still displays at 60 Hz: a higher stream frame rate can deliver a more recent frame at each refresh and reduce latency. At 90/120 FPS, the decoder queue is limited to four waiting packets (two in low-latency mode), with an age limit based on the host's target frame rate. The renderer uses the latest decoded frame and counts intentionally skipped frames separately from actual drops.

In a preliminary side-by-side timer test filmed with a Google Pixel 8 in 1/8-speed slow motion, the following display delays relative to the PC monitor were observed (three readings per mode):

| Stream mode | Average display delay |
| :--- | ---: |
| 1080p @ 60 FPS | 53.7 ms |
| 1080p @ 120 FPS | 38.7 ms |
| 720p @ 120 FPS | 40.3 ms |

These are estimates of the difference between the two displays, not measurements of total input-to-photon latency. Results depend on the host, network and decoding load.

### Recommended streaming settings

- **1080p @ 60 FPS, 30–35 Mbps or Auto bitrate** is the recommended starting point for both handheld and docked play.
- **90/120 FPS:** optional latency-focused modes with greater decoding and network demands. If the stream stutters or latency builds up, lower the bitrate or return to 60 FPS. Testing at 1080p/120 FPS showed substantially better stability at 35 Mbps than at higher bitrates.
- **Above 35 Mbps:** not recommended on stock hardware; higher values remain available for overclocked consoles but may cause frame drops even on a fast network.
- **1440p:** optional docked supersampling, not recommended for everyday use due to the higher load. The **Very High** preset now uses 1080p/60 FPS at 35 Mbps in both modes; no built-in preset requires these demanding settings.
- Settings show specific warnings for demanding selections, full descriptions and a current profile summary in the footer. The network benchmark reports average ping and limits recommended profiles to 35 Mbps.

---

## Key Engineering Solutions

1. **Zero-Copy NVDEC -> `deko3d` Video Pipeline (No OpenGL / No Mesa / No CPU Copies):**
   - Decodes H.265 (HEVC) and H.264 (AVC) directly into `AV_PIX_FMT_NVTEGRA` hardware surfaces via `switch-ffmpeg`.
   - Prevents Tegra NVDEC dynamic frequency scaling from downclocking to 180 MHz by locking `ctx->framerate = {1000, 1}`.
   - Imports NVDEC block-linear surfaces (`DkTileSize_TwoGobs`) directly into `deko3d` (`DkImage` luma `R8_Unorm` + chroma `RG8_Unorm`) without CPU readback or VIC DMA copies.
2. **3 Custom `deko3d` GLSL Scaling & Reconstruction Modes (`quad.frag`):**
   - **Bilinear:** Hardware bilinear sampling with anti-banding dithering.
   - **Lanczos2:** True 16-tap ($4 \times 4$ kernel) windowed-sinc luma reconstruction.
   - **Lanczos2 + Sharp (AMD FidelityFX CAS):** Combines 16-tap Lanczos2 with Contrast-Adaptive Sharpening (dynamically boosting mid-contrast textures while protecting high-contrast text/edges from ringing) plus **triangular (TPDF) dithering** to eliminate 8-bit color banding in dark gradients.
3. **VSync Late Latching & 125–200 Hz Full Input Polling:**
   - Instead of rendering immediately after VSync and letting frames sit idle in the swapchain queue for ~15 ms, Core 0 waits up to **10 ms** on a condition variable for the freshest NVDEC frame right before submitting the 1.4 ms `deko3d` GPU pass — shaving **7–12 ms** off motion-to-photon latency.
   - During the Late Latching window, SwitchLink polls buttons, analog sticks, and the **6-axis IMU (gyroscope + accelerometer)** at **125–200 Hz**, cutting controller input latency in half.
4. **Strict 3-Core Thread Affinity on Horizon OS (`svcSetThreadCoreMask`):**
   - **Core 0:** Main UI loop, `deko3d` command buffer submission, VSync Late Latching, 125–200 Hz controller/IMU/touch polling, and procedural UI audio.
   - **Core 1:** `IHSVideo` packet reassembly, Cauchy Reed-Solomon FEC recovery, `VideoDecoder` (NVDEC worker), and the 20-second Network Benchmark worker.
   - **Core 2:** `IHSSession` UDP socket I/O (`SO_RCVBUF = 1 MB`), Opus 48 kHz stereo audio decoding, and a dedicated **200 Hz (5 ms) HD Rumble worker**.
5. **Cauchy Reed-Solomon FEC (`type = 11`) & Native 20-Second Network Benchmark:**
   - Full `GF(256)` (polynomial `0x11d`) Cauchy matrix decoder recovers lost UDP video shards on the fly without waiting for network retransmission.
   - Built-in 20-second native Steam `NetworkTest` ramps host bitrate up to the physical ceiling of the Switch Wi-Fi chip (~48–61 Mbps), samples RTT/jitter strictly during non-bufferbloated phases, and automatically recommends optimal **Handheld** and **Docked** profiles.
   - Reports real-time frame telemetry (`DecodeBegin/End`, `UploadBegin/End`, `Displayed/Dropped`) via `CFrameStatsListMsg` so Steam's **Auto Bitrate** mode adapts dynamically.
6. **Procedural PolyBLEP UI Synthesizer & Single-Stream `audout` Handover:**
   - Synthesizes 9 stereo 48 kHz UI sound effects in pure C++ at startup using PolyBLEP oscillators, biquad low-pass filters, exponential envelopes, and soft `tanh` limiting — zero external `.wav`/`.ogg` files needed.
   - Automatically suspends the UI audio device before entering a stream and resumes it on exit, avoiding Horizon OS `audout` single-stream conflicts with 20 ms (960-sample) Opus game audio.
7. **1-Click Switch HOME Menu Forwarder Installer:**
   - Pressing `[-]` on the main screen materializes an `NSLFWD01` 3-NCA package (`0x010053574c4b2000`), seals NCA headers on-device using console keys via `splCrypto`, and registers the shortcut directly into the Nintendo Switch HOME Menu via `ncm` and `ns`.

<p align="center">
  <img src="docs/images/settings_handled_page.jpg" alt="SwitchLink Handheld Settings" width="860">
</p>

---

## Comparison: SwitchLink vs. nsteamlink vs. Moonlight-NX

| Feature | **SwitchLink** | **nsteamlink** | **Moonlight-NX** |
| :--- | :--- | :--- | :--- |
| **Streaming Protocol** | **Native Steam Remote Play** (No extra host software) | **Native Steam Remote Play** (No extra host software) | **GameStream / Sunshine** (Requires installing Sunshine/Apollo on PC) |
| **Non-Steam Games** | **Yes, through [AnySteamLink](https://github.com/Onizuk0/anysteamlink)** | No native support | Yes, through Sunshine/Apollo |
| **Host Compatibility** | Steam, plus **AnySteamLink** for non-Steam games and apps | Steam | Sunshine/Apollo |
| **Host Pairing Management** | Forget a paired PC and pair it again with a PIN; enter the host's Connection PIN (4–8 digits) when required | Pairing management varies by version | Pairing managed by Sunshine/Apollo |
| **Video Codecs** | **HEVC (H.265)** & **H.264 (AVC)** via Tegra NVDEC | H.264 (AVC) only | HEVC (H.265) & H.264 (AVC) via Tegra NVDEC |
| **GPU Renderer** | **Direct Zero-Copy `deko3d`** (`AV_PIX_FMT_NVTEGRA`) | Zero-Copy `deko3d` | OpenGL / `deko3d` (branch-dependent) |
| **Upscaling / Downsampling Shaders** | **3 Modes:** Bilinear, **16-tap Lanczos2**, **Lanczos2 + AMD CAS + TPDF Dithering** | Bilinear only | Bilinear |
| **Supersampling Resolutions** | **720p, 900p, 1080p, 1440p** | 720p, 1080p | 720p, 1080p, 1440p |
| **Separate Handheld / Docked Profiles** | **Yes** (Auto-switches on dock/undock with 5 presets each) | No (Single global profile) | No (Single active profile) |
| **VSync Late Latching & 125–200 Hz Input** | **Yes** (Up to 10 ms Late Latching + 125–200 Hz IMU/buttons) | Standard 60 Hz frame loop | Standard frame pacing |
| **In-Stream Live Side Menu (`L+R++`)** | **Yes** (Live filter switch, overlay, audio buffer, 125 Hz input, quit game) | No | Overlay stats only |
| **20s Visual Network Benchmark** | **Yes** (Live spectrum chart + auto Handheld/Docked recommendations) | Basic network test | No built-in visual benchmark |
| **1-Click HOME Menu Shortcut (`[-]`)** | **Yes** (On-device `splCrypto` + `ncm`/`ns` installer) | Yes | Requires external NSP forwarder tool |
| **1-Click PC GUI Installer** | **Yes** (Portable `.AppImage`, `.exe`, `.app` with DBI MTP support) | No | No |

---

## Credits & What Was Taken From Other Projects

SwitchLink stands on the shoulders of the Nintendo Switch homebrew community and open-source reverse-engineering efforts:

### What Was Taken & Adapted from [`nsteamlink`](https://github.com/kxn/nsteamlink)
While SwitchLink was written from scratch with a new C++20/deko3d architecture, HEVC pipeline, custom shaders, and UI, several critical protocol and system-integration solutions were studied and adapted directly from **`nsteamlink`** and its protocol reverse-engineering documentation (`STEAMLINK_PROTOCOL_RE.md`):
1. **Native Steam `NetworkTest` Protocol Specification:** Handshake with `network_test = true`, `AuthenticationRequest` without `steamid`, $3\times$ `KeepAlive` + `Heartbeat` startup, `StartNetworkTest` (`frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`), handling `SetTargetBitrate` ramp-up, receiving test packets on channel 3, and reporting `CFrameStatsListMsg` on channel 2.
2. **`UnreliableFEC` (`type = 11`) Wire Format & Cauchy RS Math:** The 8-byte FEC header layout (`L`, `S`, `m`) and Cauchy matrix inversion `inv[(m + j) ^ i]` over `GF(256)` with primitive polynomial `0x11d`.
3. **1 Hz `CFrameStatsListMsg` Telemetry:** Reporting video frame stages to drive Steam's host-side automatic bitrate adaptation.
4. **200 Hz HD Rumble Architecture:** Using an isolated `"hid"` service session with IPC command `206`, dropping stale vibration frames older than `250 ms`, splitting low/high frequencies across paired Joy-Cons, and parsing 47-byte Sony DualSense rumble reports.
5. **On-Device HOME Menu Shortcut Installer:** The `NSLFWD01` plaintext 3-NCA template structure (built around `nx-hbloader`), runtime AES-XTS header sealing via `splCrypto`, and registration via `ncm` and `ns` (IPC `16`).
6. **Applet Focus Lifecycle & Multi-Touch:** Resetting controller buttons, sticks, rumble motors, and active touch points when losing focus (`AppletFocusState`) on pressing the Switch `HOME` button.

### Other Core Libraries & Tools
- **[`ihslib`](https://github.com/mariotaku/ihslib) by Mariotaku:** Foundational C library for Steam In-Home Streaming (heavily extended in SwitchLink with FEC `type = 11`, `NetworkTest`, direct IP discovery ping, `CQuitRequest`, and Switch 6-axis IMU/HD Rumble).
- **[`deko3d`](https://github.com/devkitPro/deko3d) by fincs:** Low-level Maxwell GPU graphics API for Nintendo Switch.
- **[`libnx`](https://github.com/switchbrew/libnx) & `switch-ffmpeg` (`NVTEGRA`) by devkitPro & averne:** Horizon OS system libraries and hardware-accelerated NVDEC decoding.
- **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c) & [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).**

---

## Installation Guide

<p align="center">
  <img src="docs/images/connecting_to_pc.jpg" alt="Connecting to PC" width="860">
</p>

### Method 1: 1-Click Portable PC GUI Installer (Recommended for Linux & Windows)

Download the portable installer for your operating system from the [**Releases**](../../releases) page:
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` (true Type 2 AppImage with bundled `SDL2` & `libmtp` — works across GNOME, KDE, Hyprland, Cosmic, XFCE, etc. with no extra packages required)
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` (native standalone Win32/WPD binary — no PowerShell, no `.NET`, no admin rights required)
- **macOS:** `SwitchLink-Installer-macOS.app` *(Universal Binary; **note:** this installer has not been tested on real macOS hardware, and macOS lacks native MTP support — **Method 2 (Manual `.nro` Installation)** is strongly preferred on macOS)*

> **Tested & Verified Installer Platforms:**
> Windows 10 22H2 · Windows 11 26H2 · Debian 13 · CachyOS 261122 · Fedora 45

**Steps:**
1. **Launch the installer:**
   - **Linux:** Run `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage` (with lowercase `+x`, **without `sudo`**) and launch it via double-click or `./SwitchLink-Installer-Linux-x86_64.AppImage`.
   - **Windows:** Simply double-click `SwitchLink-Installer-Windows-x64.exe` (administrator privileges are not required).
   - **macOS:** Manual installation (**Method 2**) is recommended instead. If you still wish to try the `.app`, right-click -> **Open** (or run `xattr -cr SwitchLink-Installer-macOS.app`) and mount your Switch SD card via Hekate USB Mass Storage or an SD card reader.
2. Select your preferred language in the installer window and click **Next**.
3. Connect your Nintendo Switch to your PC via USB cable, open **hbmenu** on the Switch (even Album / Applet mode works), launch **DBI**, and select **`Run MTP responder`** (or mount your SD card via Hekate USB Mass Storage / SD card reader).
4. Once the green indicator confirms **Nintendo Switch detected!**, click **Install** — the installer automatically creates `SD:/switch/switchlink/switchlink.nro`.
5. Launch **SwitchLink** on your console and press **`[-]`** on the main screen to add the **SwitchLink** icon directly to your Nintendo Switch HOME Menu!

---

### Method 2: Manual `.nro` Installation

1. Download `switchlink.nro` from the [**Releases**](../../releases) page.
2. Copy `switchlink.nro` to your Nintendo Switch SD card at:
   ```text
   sdmc:/switch/switchlink/switchlink.nro
   ```
3. On your Nintendo Switch, hold **`[R]`** while launching any installed game to open **Homebrew Menu** in full-memory (Title Override) mode, and launch **SwitchLink**.
4. *(Optional)* Press **`[-]`** on the SwitchLink main screen to install a native shortcut directly onto the Switch HOME Menu.

---

### Method 3: Building from Source

#### Prerequisites
Install **devkitPro** (`devkitA64`) with the following Switch packages, plus host build tools (`cmake`, `ninja`, `gcc`, `g++`, `go`, `imagemagick`, `squashfs-tools`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`):
```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-mbedtls switch-libopus switch-zlib
```

#### Build Command
```bash
git clone --recurse-submodules https://github.com/ixenet/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

During `cmake --build build-switch`, CMake automatically:
1. Generates RomFS `.rgba` assets and the Switch-compliant `icon_256.jpg` from `assets/`.
2. Compiles GLSL shaders (`quad.vert`, `quad.frag`) via `uam` and builds **`build-switch/switchlink.nro`**.
3. Compiles and runs the **223-test automated host verification suite** (`tests/run_tests.sh`).
4. Packages the portable Linux, Windows, and macOS installers into **`dist/`** with the freshly built `switchlink.nro` embedded inside.

---

## Controls & In-Stream Hotkeys

- **`[L] + [R] + [-]` (during stream):** Opens / closes the **Steam Big Picture overlay** on the host PC.
- **`[L] + [R] + [+]` (during stream):** Opens the **SwitchLink in-stream side menu** (toggle performance overlay, switch scaling filter between Bilinear / Lanczos2 / Lanczos2 + Sharp, toggle 60 ms / 125 ms audio buffer, toggle 125 Hz input polling, toggle touchscreen, quit the running PC game, or disconnect).
- **`[-]` (on SwitchLink main screen):** Installs / updates the SwitchLink shortcut on the Nintendo Switch HOME Menu.

---

## Known Issues & Workarounds

1. **Third-Party Game Launchers (e.g., GTA V / Rockstar Launcher), Steam Side Overlay (`[L] + [R] + [-]`), and Desktop Mode on Linux Hosts:**
   - **Symptom:** On Linux hosts, games launched through external launchers (such as *GTA V Enhanced Edition* via Rockstar Games Launcher, EA App, or Ubisoft Connect) may not display video on the Switch even after the game window opens (`Unable to capture video: k_ECaptureFailedReasonPipewireRequired` in Steam's `streaming_log.txt`). Similarly, pressing `[L] + [R] + [-]` may not show the Steam Big Picture quick-access side menu, and connecting in **Desktop** launch mode may fail to start the video stream.
   - **Cause:** Direct Steam games use Vulkan/OpenGL game-overlay hooks (`GameOverlay_MovieStream`), which work without desktop capture. However, games spawned as child processes of third-party launchers, the composited Steam side overlay, and Desktop mode all rely on Steam's desktop/window capture pipeline (`Desktop_MovieStream`), which requires PipeWire on modern Linux / Wayland sessions.
   - **Solution:** Launch Steam on your Linux PC with the `-pipewire` flag:
     ```bash
     steam -pipewire
     ```
     Select your monitor in the system screen-cast portal dialog, check **Remember / Restore on future sessions**, and click **Share**. This immediately fixes third-party launcher games, the `[L] + [R] + [-]` Steam side overlay, and Desktop mode.

2. **Gyroscope (6-Axis IMU) Not Responding in PC Games by Default:**
   - **Symptom:** Although SwitchLink streams full 6-axis gyroscope and accelerometer data as a native **Nintendo Switch Pro Controller (`0x057e:0x2009`)**, most PC games do not react to tilting the console out of the box.
   - **Cause:** By default, **Steam Input** on the host PC emulates a standard **Xbox 360 Controller (XInput)** for PC games. Because the Xbox 360 controller specification has no gyroscope axes, Steam leaves the sensor disabled (`COMMAND_SET_SENSOR_ENABLED=0`) unless gyro mapping is enabled in the game's Steam Input profile.
   - **Solution:** In Steam on your PC, open **Controller Settings** for the game -> **Gyro / Gyro Behavior**, and set the gyroscope to **As Mouse (Gyro to Mouse)** or **As Joystick**. Once mapped to Mouse or Joystick in Steam Input, Steam immediately enables the sensor stream (`COMMAND_SET_SENSOR_ENABLED=1`) and translates console motion into smooth aiming.
