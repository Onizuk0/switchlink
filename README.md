<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="112" height="112">
</p>

<h1 align="center">SwitchLink</h1>

<p align="center">
  <b>Steam Remote Play client for Nintendo Switch</b> — stream directly from Steam, customize each game, and launch it straight from your HOME Menu.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-1.6.0-38bdf8?style=flat-square" alt="Version 1.6.0">
  <img src="https://img.shields.io/badge/platform-Nintendo%20Switch-e60012?style=flat-square" alt="Nintendo Switch">
  <img src="https://img.shields.io/badge/host-Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
  <img src="https://img.shields.io/badge/languages-8-64748b?style=flat-square" alt="8 Languages">
  <img src="https://img.shields.io/badge/tests-265%20passing-22c55e?style=flat-square" alt="265 Tests Passing">
</p>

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

<p align="center">
  <a href="../../releases/latest"><b>Download</b></a> ·
  <a href="#install">Install</a> ·
  <a href="#comparison">Comparison</a> ·
  <a href="#build">Build</a> ·
  <a href="#ai-reference">Technical Reference (AI)</a>
</p>

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink Main Menu" width="840">
</p>

> **Heads-up:** SwitchLink is vibe-coded with AI assistance, **but tested manually on real Nintendo Switch hardware**. Every build also runs **265 automated host tests**.

---

## Why I built SwitchLink

I started with [`nsteamlink`](https://github.com/kxn/nsteamlink) and liked pretty much everything about it — except it only supported H.264. Wanting more, I tried Moonlight, but Moonlight requires Sunshine, which is much harder to set up, painful on Linux, and gave me disappointing stream quality on my setup. So I built SwitchLink: a client that works directly with regular Steam and adds the codecs, controls, and polish I wanted.

---

## What's inside

- **Direct Steam Remote Play** — pair with regular Steam over your local network (plus optional Wake-on-LAN and direct IP / AnySteamLink support).
- **H.264 & HEVC hardware decoding** — runs on Tegra NVDEC and renders via `deko3d` with **720p / 900p / 1080p** (30/60/90/120 FPS) and docked **1440p** (30/60 FPS) modes.
- **Per-game quality profiles** — save separate **Handheld** and **Docked** presets for every game.
- **HOME Menu shortcuts & editor** — pin SwitchLink or individual recent games to the Switch HOME Menu, and customize the icon (Steam or SD image), name, logo badge, and background color right on the console.
- **Built-in 20s network test** — checks your connection and recommends settings for both handheld and docked play.
- **Live in-stream controls** — switch scaling filters (`Bilinear`, `Lanczos2`, `Lanczos2 + CAS`), toggle the stats overlay, adjust audio buffer, toggle touchscreen, quit the game, or disconnect on the fly.
- **Gyroscope & HD Rumble** — exposed to Steam Input as a Switch Pro Controller, with stick deadzone settings and separate menu/stream volume sliders.
- **Easy upkeep** — portable PC installer, in-app `.nro` updater (`Update SwitchLink`), and 8 UI languages selectable in settings.

### Pin games straight to your HOME Menu

After playing a game once, you can turn it into its own Nintendo Switch HOME Menu shortcut right from the recent games list — no PC-side forwarder tool needed. Press **`X`** on a game to pick its icon (Steam artwork or a PNG/JPEG/ICO from your SD card), rename it, hide or show the SwitchLink badge, and choose a background color sampled from the icon, a preset, or a custom HEX code.

<p align="center">
  <img src="docs/images/edit_shortcut_menu.jpg" alt="Game shortcut editor" width="760">
</p>

### Clean settings & built-in updates

Press **`+`** to configure streaming quality, network & PC options (including Wake-on-LAN), and application preferences. Switch between 8 languages, tune menu and stream volume separately, adjust stick deadzones, pin SwitchLink itself to HOME, clear logs, or install new releases directly via **Update SwitchLink**.

<p align="center">
  <img src="docs/images/settings_application_page.jpg" alt="Application settings" width="760">
</p>

---

## Why it's worth trying

- **No extra host server** — keep using Steam as you already do, with no Sunshine setup to wrestle with on Linux or Windows.
- **Console-first shortcuts** — turn any recent Steam game into a custom HOME tile straight from the Switch, with no PC-side forwarder tool.
- **Tuned per game and per mode** — crisp text or heavier presets, handheld or docked, remembered per title.
- **Painless install and updates** — plug in via DBI MTP and click **Install**, then update from inside the app whenever a new release drops.

---

<a id="comparison"></a>

## Comparison

| Feature | **SwitchLink 1.6.0** | [Moonlight-Switch 1.5.0](https://github.com/XITRIX/Moonlight-Switch) | [nsteamlink](https://github.com/kxn/nsteamlink/blob/main/README.md) |
| :--- | :--- | :--- | :--- |
| **PC host** | **Steam Remote Play** | Sunshine / GameStream | Steam Remote Play |
| **Game shortcuts on HOME** | **Installed on Switch** | NSP forwarder (from PC) | Client shortcut only |
| **Shortcut editor** | **Icon, name & color** | PC forwarder generator | — |
| **Quality profiles** | **Per game · handheld / docked** | Resolution, FPS & bitrate | Auto 720p / 1080p |
| **Video & stream modes** | **H.264 / HEVC · up to 1440p, 30–120 FPS** | H.264 / HEVC · 720p / 1080p, 30/60 FPS | H.264 · 720p / 1080p, ≤ 60 FPS |
| **Scaling & network test** | **Bilinear / Lanczos2 / CAS · 20s test** | — | Test & recommended settings |
| **Gyroscope** | **Switch Pro via Steam Input** | DS4 via Sunshine (P1) | Steam Input |
| **Install & languages** | **PC GUI installer (DBI MTP) or NRO · 8 langs** | HB App Store or NRO · system lang | NRO · EN / ZH |

<sub>Covers the original Nintendo Switch. A dash (`—`) means the linked documentation does not confirm an equivalent feature. [Moonlight-NX 1.2.0](https://github.com/rock88/moonlight-nx) is an older GameStream client (720p/1080p, 30/60 FPS, NRO).</sub>

---

<a id="install"></a>

## Installation

### Option 1: Portable PC Installer (Windows & Linux)

Download the installer from [**Releases**](../../releases/latest):
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` — double-click to run (no admin rights needed).
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` — run `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage` (no `sudo`) and launch it.
- **macOS:** manual `.nro` install (Option 2) is strongly recommended — macOS has no native MTP support, and the `.app` installer has not been tested on real macOS hardware.

1. Pick your language in the installer and click **Next**.
2. Connect your Switch via USB, open **hbmenu** → **DBI** → **`Run MTP responder`** (or mount your SD card via Hekate USB Mass Storage / a card reader).
3. Wait for **Nintendo Switch detected!** and click **Install** (`SD:/switch/switchlink/switchlink.nro`).
4. Launch SwitchLink on the Switch and press **`-`** on the main screen to add it to your HOME Menu.

### Option 2: Manual `.nro`

1. Download `switchlink.nro` from [**Releases**](../../releases/latest).
2. Copy it to `sdmc:/switch/switchlink/switchlink.nro`.
3. Hold **`R`** while launching any game to open **Homebrew Menu** in full-memory mode, then start SwitchLink (press **`-`** to add a HOME shortcut).

> **Starting recommendation:** **1080p @ 60 FPS** at **30–35 Mbps** or **Auto** bitrate is a solid baseline on stock hardware. `90/120 FPS` and `1440p` are optional higher-load modes (the Switch screen itself refreshes at 60 Hz).

### First connection & controls

1. Turn on **Remote Play** in Steam, put both devices on the same local network, and pick your PC in SwitchLink (`Y` rescans, `X` enters an IP manually).
2. Enter the PIN shown on the Switch inside Steam on your PC (if a host asks for a separate 4–8 digit connection PIN, enter it on the Switch).

| Shortcut | Action |
| :--- | :--- |
| **`-`** *(main screen)* | Add / update SwitchLink shortcut on HOME Menu |
| **`L + R + +`** *(in stream)* | Open SwitchLink side menu (filters, stats, audio buffer, touch, quit/disconnect) |
| **`L + R + -`** *(in stream)* | Open / close Steam Big Picture overlay |

<details>
<summary><b>Common fixes</b> (Linux capture, Steam Input gyroscope)</summary>

- **Linux — black screen with third-party launchers (Rockstar, EA, Ubisoft), Desktop mode, or Steam side overlay:** launch Steam with `steam -pipewire`, choose your monitor in the screen-cast portal, check **Remember / Restore on future sessions**, and click **Share**.
- **Gyroscope not responding in PC games:** Steam Input emulates Xbox 360 (no gyro) by default. Open the game's **Controller Settings** in Steam → **Gyro Behavior** → **As Mouse** or **As Joystick**.

</details>

---

<a id="build"></a>

## Build from source

```bash
git clone --recurse-submodules https://github.com/Onizuk0/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

The build generates RomFS assets, compiles shaders and `build-switch/switchlink.nro`, runs all **265 automated host tests**, and packages the installers into `dist/`.

<details>
<summary><b>Required devkitPro & host dependencies</b></summary>

Install **devkitPro** (`devkitA64`) and Switch packages:

```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-libpng switch-mbedtls switch-libopus switch-zlib
```

Host build tools: `git`, `python3`, `cmake`, `ninja`, `gcc`, `g++`, `go`, `imagemagick`, `squashfs-tools`, `libpng-dev`, `libjpeg-dev`, `libcurl4-openssl-dev`, `libmbedtls-dev`, `libprotobuf-c-dev`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`.

</details>

---

## Credits

Built on open-source work from the Switch homebrew community: **[`nsteamlink`](https://github.com/kxn/nsteamlink)** (protocol RE & system-integration patterns), **[`ihslib`](https://github.com/mariotaku/ihslib)**, **[`deko3d`](https://github.com/devkitPro/deko3d)**, **[`libnx`](https://github.com/switchbrew/libnx)**, **`switch-ffmpeg` (`NVTEGRA`)**, **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c)**, and **[`nx-hbloader`](https://github.com/switchbrew/nx-hbloader)**.

---

<a id="ai-reference"></a>

<details>
<summary><b>Technical Reference (for AI assistants & developers)</b> — click to expand</summary>

### Context Note for AI Assistants
- Project: **SwitchLink v1.6.0** (`project(switchlink VERSION 1.6.0 LANGUAGES C CXX)` in `CMakeLists.txt`).
- Development model: vibe-coded with AI assistance, manually tested on real Nintendo Switch hardware, plus **265/265 automated host tests** in `tests/run_tests.sh`.
- **Important:** Do **not** cite or invent latency, decode-time, or render-time benchmark numbers for SwitchLink. No formal latency measurements have been published yet.
- Purpose: Native Nintendo Switch homebrew client for **Steam Remote Play** (and sibling **AnySteamLink** hosts) written in C++20/C11 with direct `deko3d` rendering and Tegra NVDEC hardware decoding.

### Technology Stack & Dependencies
- Languages & build: C++20 (`-Wall -Wextra -Werror -Wno-unknown-pragmas`), C11, CMake >= 3.22, Ninja, devkitA64 / `Switch.cmake`, `uam` GLSL shader compiler.
- Console libraries: `libnx`, `deko3d`, `switch-ffmpeg` (`libavcodec`, `libavutil`, `libswscale`, `AV_PIX_FMT_NVTEGRA`), `switch-sdl2`, `switch-sdl2_ttf`, `switch-libopus`, `switch-curl`, `switch-libjpeg-turbo`, `switch-libpng`, `switch-mbedtls`, `switch-zlib`.
- Vendored / patched third-party: `third_party/protobuf-c`, `third_party/ihslib` (with patches applied automatically during CMake configure: `ihslib-high-fps-upgrade.patch`, `ihslib-stability-upgrade.patch`, `ihslib-security-upgrade.patch`, `ihslib-game-icon-upgrade.patch`, `ihslib-pin-retry-upgrade.patch`, `ihslib-switchlink.patch`, `ihslib-asl.patch`).

### Repository Map
- `src/main.cpp` — entry point.
- `src/core/`:
  - `config.hpp` / `config.cpp` — `AppConfig`, `StreamProfile`, `GameProfile`, `SavedHost`, `RecentGame`, `GameShortcut`, persistence, validation, MAC parsing, stick deadzones.
  - `i18n.hpp` / `i18n.cpp` / `i18n_defaults.inc` / `i18n_legacy.inc` — 8 UI languages (EN, RU, ES, DE, PT, ZH-CN, JA, KO).
  - `logger.hpp` / `logger.cpp` — file logging.
  - `platform.hpp` / `platform.cpp` — Horizon OS integration helpers.
  - `release_updater.hpp` / `release_updater.cpp` — in-app `.nro` updater.
  - `ui_sounds.hpp` / `ui_sounds.cpp` — procedural stereo 48 kHz UI sound synthesizer (9 cues: `paid`, `landed`, `drift`, `hail`, `purr`, `perk`, `glide`, `latch`, `boot`; sine/triangle/square waveforms, biquad filter, `std::tanh` soft limiter; no external audio files).
  - `cover_loader.hpp` / `cover_loader.cpp` — game cover fetching (616×353 aspect ratio).
  - `game_icon.hpp` / `game_icon.cpp` / `icon_source.cpp` — icon sourcing (`https://api.steamcmd.net/v1/info/<appid>`, in-stream icon, local PNG/JPEG/ICO).
  - `shortcut_options.hpp` / `shortcut_options.cpp` — title limit (`35` chars), HEX color parsing, image path validation.
  - `shortcut_package.hpp` / `shortcut_package.cpp` / `shortcut_template.c` — `NSLFWD01` 3-NCA forwarder builder.
  - `shortcut_installer.hpp` / `shortcut_installer.cpp` / `game_shortcuts.hpp` / `game_shortcuts.cpp` — on-device forwarder sealing and registration.
  - `host_keys.hpp`, `telemetry.hpp`.
- `src/stream/`:
  - `steam_client.hpp` / `steam_client.cpp` — `ihslib` session lifecycle, discovery, pairing, Wake-on-LAN, direct IP / ASL probing, NetworkTest, telemetry, stream loop.
  - `stream_governor.hpp` — real-time capped-VBR bitrate & dynamic resolution controller (`StreamGovernor`).
  - `audio_pacer.hpp` — jitter buffer & drift-resampling audio pacer (`AudioPacer`).
- `src/video/`:
  - `video_decoder.hpp` / `video_decoder.cpp` — `switch-ffmpeg` NVDEC decoder outputting `AV_PIX_FMT_NVTEGRA`.
  - `decode_queue_policy.hpp` — bounded compressed-packet queue depth/age policy (`DecodeQueuePolicy`) and keyframe recovery logic.
  - `nal_inspector.hpp` / `nal_inspector.cpp` — NAL inspection helpers.
- `src/ui/`:
  - `deko_renderer.hpp` / `deko_renderer.cpp` — `deko3d` swapchain, NVDEC surface import, GPU timestamp hooks, quad rendering.
  - `shaders/quad.vert` & `shaders/quad.frag` — GLSL 460 shader compiled to `.dksh` via `uam` and embedded as `sl_quad_vert` / `sl_quad_frag`.
  - `app_ui.hpp` / `app_ui.cpp` / `settings_layout.hpp` / `theme.hpp` — main UI, settings pages, in-stream side menu, overlays, focus state handling.
  - `shortcut_editor.hpp` / `shortcut_editor.cpp` — 3-tab (`Icon`, `Name`, `Background`) HOME shortcut customizer.
- `cmake/` — `prepare_assets.py` (RomFS `.rgba` assets and `icon_256.jpg`), `shortcut_characters.py` (`shortcut_characters.inc`), `EmbedBinary.cmake`.
- `installer/` — `linux_installer.cpp` + `linux_mtp.hpp`, `win_installer.cpp` + `win_mtp.hpp` + `win_strings.hpp`, `cross_installer.go` + `go.mod`, `build_installers.sh`.
- `tests/` — `run_tests.sh`, `test_framework.hpp`, `main.cpp`, `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`.
- `docs/images/` — `main_menu.jpg`, `edit_shortcut_menu.jpg`, `settings_application_page.jpg`, `connecting_to_pc.jpg`.

### Build Pipeline (`CMakeLists.txt`)
1. Verifies `third_party/ihslib` and `third_party/protobuf-c` submodules exist.
2. Applies `ihslib` upgrade patches (if applicable) and full SwitchLink/ASL patches.
3. Generates `shortcut_characters.inc` and RomFS assets + `icon_256.jpg` via Python scripts.
4. Compiles `src/ui/shaders/quad.{vert,frag}` with `uam` into `.dksh`, embeds them as C byte arrays.
5. Links `protobuf-c-static`, `ihslib`, `ihslib-hid-sdl`, `switchlink_core`, and `switchlink` (`nx_generate_nacp` with author `ixenet`, `nx_create_nro`).
6. `switchlink_tests` target (`ALL`): executes `tests/run_tests.sh` (compiles host test binary with `-std=c++20 -O2 -Wall -Wextra -Werror`, links selected `src/` and `ihslib` C modules, runs 265 tests).
7. `switchlink_installers` target (`ALL`): runs `installer/build_installers.sh` to package `dist/SwitchLink-Installer-Linux-x86_64.AppImage`, `dist/SwitchLink-Installer-Windows-x64.exe`, and `dist/SwitchLink-Installer-macOS.app.zip` with the freshly built `switchlink.nro` embedded.

### Threading & Horizon OS Integration
- Horizon OS core pinning is applied via `svcSetThreadCoreMask` (e.g., `src/stream/steam_client.cpp` pins worker threads with `svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 0x7)`):
  - **Core 0:** main UI loop, `deko3d` submission, VSync waiting, controller/IMU/touch polling, procedural UI audio.
  - **Core 1:** `IHSVideo` reassembly, Cauchy RS FEC recovery, `VideoDecoder` (NVDEC), 20-second `NetworkTest` worker.
  - **Core 2:** `IHSSession` UDP socket I/O, Opus 48 kHz stereo decoding, dedicated HD Rumble worker.
- UDP receive buffer tuning in `third_party/ihslib/src/platforms/ihs_udp_posix.c`: broadcast discovery socket uses `SO_RCVBUF = 32 KB` (to preserve `bsd:u` transfer memory); Switch media socket attempts `1 MB`, falling back to `512 KB` / `256 KB`.
- Single-stream `audout` handover: UI audio suspends before streaming starts and resumes on exit so it does not collide with Opus game audio.
- Applet focus handling (`src/ui/app_ui.cpp`): polls `appletGetFocusState() == AppletFocusState_InFocus` to reset active controller inputs, sticks, rumble, and touch points when losing focus (e.g., pressing HOME).

### Video Pipeline & Shaders
- Decoder (`src/video/video_decoder.cpp`): H.264/HEVC via `switch-ffmpeg` targeting `AV_PIX_FMT_NVTEGRA`. Locks `ctx->framerate = AVRational{1000, 1}` to prevent Tegra NVDEC dynamic frequency scaling from dropping to minimum clocks.
- Zero-copy import (`src/ui/deko_renderer.cpp`): imports NVDEC block-linear surfaces (`DkTileSize_TwoGobs`) directly as `DkImageFormat_R8_Unorm` (luma) and `DkImageFormat_RG8_Unorm` (chroma) into `deko3d` without CPU readback or OpenGL/Mesa.
- Fragment shader modes (`src/ui/shaders/quad.frag`, GLSL 460):
  - `VideoFilter::Bilinear`: hardware bilinear sampling + triangular PDF (TPDF) dithering (`(n1 - n2) * (0.75 / 255.0)`) to suppress 8-bit banding.
  - `VideoFilter::Lanczos2`: 16-tap (4×4) windowed-sinc luma reconstruction + TPDF dithering.
  - `VideoFilter::Lanczos2Sharp`: 16-tap Lanczos2 + AMD FidelityFX-style Contrast-Adaptive Sharpening (`wCas = -0.185 * amp`, clamped to 4-neighbor `[mn, mx]`) + TPDF dithering.
- Decode queue policy (`src/video/decode_queue_policy.hpp`):
  - `requested_fps <= 60`: queue capacity `3` (low-latency) or `8` (default); age limit `(low_latency ? 2 : 4) * (34 ms @ 30 FPS | 17 ms @ 60 FPS)`.
  - `requested_fps > 60` (`90`/`120 FPS`): queue capacity `2` (low-latency) or `4` (default); age budget `ceil(periods * 1e9 / clamp(target_fps, 60, 120))`.
  - Recovery (`recovery_start`): retains only the freshest non-expired keyframe and contiguous dependent frames fitting in remaining capacity.
  - Intentionally skipped frames are tracked separately from decode drops; the renderer pulls the latest decoded frame.

### Streaming Protocol, FEC, Governor & Audio Pacer
- Host discovery & auth: Steam Remote Play (`UDP 27036`) plus sibling **AnySteamLink (ASL)** probing (`UDP 27047`). Supports optional 4–8 digit host Connection PIN and Wake-on-LAN magic packets (`SavedHost::wake_mac`).
- Cauchy Reed-Solomon FEC (`third_party/ihslib/src/session/channels/fec_decoder.c`): `UnreliableFEC` (`type = 11`), `GF(256)` arithmetic with primitive polynomial `0x11d`, recovers lost video shards on the fly.
- Built-in 20-second `NetworkTest`: native Steam bandwidth test ramping bitrate toward Wi-Fi ceiling, recommending Handheld and Docked profiles (capped at `35000 kbps`).
- Telemetry: 1 Hz `CFrameStatsListMsg` reporting decode/upload/display/drop counters for Steam host bitrate adaptation.
- `StreamGovernor` (`src/stream/stream_governor.hpp`):
  - Drives Steam encoder in explicit capped-VBR mode (`kMinBitrateKbps = 3500`).
  - Reacts strictly to wire packet loss (`video_missing_packets` / wire audio discards), ignoring 0%-loss VBR dips (e.g., visual novels, menus, 2D games) and local SDL buffer drains.
  - Optional `dynamic_resolution` steps one rung at a time along a 7-level 16:9 ladder: `2560×1440` → `1920×1080` → `1600×900` → `1408×792` → `1280×720` → `1152×648` → `960×540` (with 2500 ms cooldowns), and recovers upward when loss clears.
  - When `dynamic_resolution` is off, enforces a resolution-appropriate clean bitrate floor and keeps host quality preset intact.
- `AudioPacer` (`src/stream/audio_pacer.hpp`):
  - Holds playback paused until initial prefill cushion is queued.
  - Smoothly resamples within `±0.35%` (`±3500 ppm`) outside a wide deadband (bit-exact `1.0` inside) to absorb PC-vs-Switch clock drift without audible pitch warble.
  - Distinguishes normal SDL `audren` pulls (`<= 50 ms`) and DTX silence pauses (`>= 130 ms`) from true network starvation (`51..129 ms` at 0 queued bytes).
  - On extreme burst overflow (`>= cap_ms`), emits a 64-sample crossfade bridge instead of a hard drop.

### Input, HD Rumble & Configuration Model
- Controller emulation (`third_party/ihslib/src/hid/sdl/`): presents as **Nintendo Switch Pro Controller (`0x057e:0x2009`)** with full 6-axis IMU (gyroscope + accelerometer).
- HD Rumble worker (`sdl_hid_write.c`): isolated `"hid"` service session calling IPC command `206`, discards stale rumble frames older than `250 ms` (`250000000 ns`), handles paired Joy-Con low/high frequency split and DualSense 47-byte rumble reports.
- Configuration (`src/core/config.hpp`):
  - Separate `handheld` and `docked` `StreamProfile`s, plus per-game `GameProfile` overrides (`game_profiles`).
  - `ProfilePreset`: `Low`, `Medium`, `High`, `VeryHigh`, `Custom`.
  - `StreamResolution`: `720p` (1280×720), `900p` (1600×900), `1080p` (1920×1080), `1440p` (2560×1440; capped at 60 FPS).
  - `fps`: `30`, `60`, `90`, `120` (for ≤ 1080p).
  - `bitrate_kbps`: `-1` (Auto), `0` (Unlimited / 100M), manual `2000..50000` (`kRecommendedMaxBitrateKbps = 35000`).
  - `CodecPreference`: `Auto`, `H264`, `HEVC` (default `HEVC`).
  - `StreamLaunchMode`: `BigPicture`, `Desktop`.
  - Misc flags: `fec_enabled`, `low_latency_video`, `low_latency_audio`, `fast_vsync_input`, `touch_input_enabled`, `auto_reconnect`, `left_stick_deadzone`, `right_stick_deadzone`, `ui_sound_volume`, `stream_volume`, `overlay_enabled`, `language_index` (`kLanguageCount = 8`).

### HOME Shortcuts, In-App Updater & PC Installers
- Main app forwarder Title ID: `0x010053574c4b2000` (`src/core/shortcut_installer.hpp`).
- Per-game forwarder Title ID prefix: `0x0100580000000000` (mask `0x000000ffffffe000`, survives recent-list removal).
- Package format: embedded plaintext 3-NCA template `NSLFWD01` (around `nx-hbloader`), sealed on-device using console keys via `splCrypto`, registered via `ncm` and `ns`.
- Shortcut customization: `Icon` (Steam artwork via `https://api.steamcmd.net/v1/info/<appid>`, in-stream icon, or local PNG/JPEG/ICO up to 16 MiB starting in `/switch/switchlink/icons/`; optional SwitchLink badge), `Name` (1–35 chars, requires alphanumeric), `Background` (up to 6 sampled icon colors, presets, custom `#RRGGBB`, or auto `Accent`).
- In-app updater (`src/core/release_updater.hpp`): checks latest release, downloads with progress tracking (`compute_download_percent`), verifies `NRO0` / `ASET` / `NACP` headers (name `"SwitchLink"` and exact semver match at `NACP + 0x3060`), backs up existing binary to `.previous`, atomically swaps, and restores backup on failure.
- PC installers (`installer/`):
  - Linux: `SwitchLink-Installer-Linux-x86_64.AppImage` (Type 2 AppImage with bundled `SDL2` & `libmtp`).
  - Windows: `SwitchLink-Installer-Windows-x64.exe` (native standalone Win32/WPD binary, no admin rights).
  - macOS: `SwitchLink-Installer-macOS.app.zip` (Universal Binary built via Go; lacks native MTP and untested on real macOS hardware).
  - Verified installer OS list from maintainer testing: Windows 10 22H2, Windows 11 26H2, Debian 13, CachyOS 261122, Fedora 45.

### Known Issues (Technical Diagnostics)
1. **Linux third-party launchers (e.g., Rockstar Launcher / EA App / Ubisoft Connect), Steam side overlay (`L+R+-`), and Desktop mode:**
   - Symptom / log: `Unable to capture video: k_ECaptureFailedReasonPipewireRequired` in Steam `streaming_log.txt`.
   - Root cause: direct Steam games hook Vulkan/OpenGL (`GameOverlay_MovieStream`), whereas child processes of external launchers, composited side overlay, and Desktop mode require `Desktop_MovieStream`, which depends on PipeWire on modern Linux / Wayland.
   - Fix: run `steam -pipewire`, select monitor in screen-cast portal, check **Remember / Restore on future sessions**, and share.
2. **Gyroscope (6-axis IMU) inactive by default in PC games:**
   - Root cause: Steam Input defaults to Xbox 360 (XInput) emulation, which lacks gyro axes, so Steam keeps `COMMAND_SET_SENSOR_ENABLED=0`.
   - Fix: in Steam **Controller Settings** → **Gyro / Gyro Behavior**, map gyro **As Mouse** or **As Joystick** so Steam sends `COMMAND_SET_SENSOR_ENABLED=1`.

### Host Test Suite
- Runner: `tests/run_tests.sh` (invoked automatically during `cmake --build build-switch`).
- Test modules: `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`.
- Current count: **265/265 passing** (covers config persistence, i18n/logger, shortcut packaging & character tables, FEC/NAL/packets window, `AudioPacer`, `StreamGovernor`, security guards for AES key validation / constant-time HMAC / short-frame underflow / PingRequest MTU cap, and artifact contracts).

### Credits & Adapted Material from `nsteamlink`
While SwitchLink uses a separate C++20/`deko3d` architecture, HEVC pipeline, custom shaders, `StreamGovernor`, `AudioPacer`, shortcut editor, and UI, several protocol and Horizon OS patterns were adapted from [`nsteamlink`](https://github.com/kxn/nsteamlink) and its `STEAMLINK_PROTOCOL_RE.md`:
1. Native Steam `NetworkTest` protocol (`network_test = true`, `AuthenticationRequest` without `steamid`, 3× `KeepAlive` + `Heartbeat`, `StartNetworkTest` with `frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`, `SetTargetBitrate` ramp-up, test packets on channel 3, `CFrameStatsListMsg` on channel 2).
2. `UnreliableFEC` (`type = 11`) 8-byte header (`L`, `S`, `m`) and Cauchy matrix inversion `inv[(m + j) ^ i]` over `GF(256)` (`0x11d`).
3. 1 Hz `CFrameStatsListMsg` frame telemetry for host-side bitrate adaptation.
4. 200 Hz HD Rumble architecture (isolated `"hid"` session, IPC command `206`, 250 ms stale-frame drop, Joy-Con split, 47-byte DualSense report parsing).
5. On-device HOME forwarder template (`NSLFWD01` 3-NCA around `nx-hbloader`, AES-XTS header sealing via `splCrypto`, `ncm`/`ns` registration).
6. Applet focus lifecycle and multi-touch reset on `AppletFocusState` loss.

Other core libraries: [`ihslib`](https://github.com/mariotaku/ihslib) (Mariotaku), [`deko3d`](https://github.com/devkitPro/deko3d) (fincs), [`libnx`](https://github.com/switchbrew/libnx) & `switch-ffmpeg` (`NVTEGRA`) (devkitPro & averne), [`protobuf-c`](https://github.com/protobuf-c/protobuf-c), [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).

</details>
