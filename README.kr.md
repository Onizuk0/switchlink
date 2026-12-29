<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="112" height="112">
</p>

<h1 align="center">SwitchLink</h1>

<p align="center">
  <b>Nintendo Switch용 Steam Remote Play 클라이언트</b> — Steam에서 바로 스트리밍하고, 게임별 설정을 저장해 홈 메뉴에서 즉시 실행하세요.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-v1.7.0--alpha-f59e0b?style=flat-square" alt="버전 v1.7.0-alpha">
  <img src="https://img.shields.io/badge/platform-Nintendo%20Switch-e60012?style=flat-square" alt="Nintendo Switch">
  <img src="https://img.shields.io/badge/host-Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
  <img src="https://img.shields.io/badge/languages-8-64748b?style=flat-square" alt="8개 언어">
</p>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="README.ru.md">Русский</a> ·
  <a href="README.es.md">Español</a> ·
  <a href="README.de.md">Deutsch</a> ·
  <a href="README.pt.md">Português</a> ·
  <a href="README.cn.md">中文 (简体)</a> ·
  <a href="README.jp.md">日本語</a> ·
  <b>한국어</b>
</p>

<p align="center">
  <a href="../../releases"><b>다운로드</b></a> ·
  <a href="#install">설치</a> ·
  <a href="#comparison">비교</a> ·
  <a href="#build">빌드</a> ·
  <a href="#ai-reference">기술 레퍼런스 (AI)</a>
</p>

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink 메인 메뉴" width="840">
</p>

> **안내:** SwitchLink는 AI의 도움으로 제작되었지만(vibecoded), **실제 Nintendo Switch 하드웨어에서 수동 테스트합니다**. 또한 매 빌드마다 **자동 테스트**가 실행됩니다.

---

## 집 밖에서 Bridge로 플레이하기

**Bridge는 알파 테스트 중입니다.** [Releases](../../releases)에서 `v1.7.0-alpha`를 설치하세요. 이전 버전의 업데이트 기능은 안정 버전만 찾습니다. 집 안의 로컬 네트워크에서는 Steam만 있으면 됩니다.

1. 집에서 먼저 Steam 스트리밍을 시작하세요. 같은 PC에서 [SwitchLink Bridge](https://github.com/Onizuk0/switchlink_bridge/releases)를 열고 페어링 코드를 받으세요.
2. Switch에서 **설정 → 네트워크 및 PC → Bridge → PC 연결**을 여세요. 안내를 읽고 **L/R**로 PC를 선택한 다음 **페어링**을 눌러 32자를 순서대로 공백 없이 입력하세요.
3. PC가 절전 모드에 들어가지 않도록 하고 Steam과 Bridge를 켜 두세요. 게임을 실행하면 먼저 LAN에서 PC를 찾고 이후 UDP 직접 연결을 시도합니다. NAT 제한이나 UDP 차단으로 연결이 실패할 수 있습니다.

Bridge 화면에는 페어링된 PC와 LAN에서 Steam이 감지되는지가 표시됩니다. **Bridge LAN 테스트**로 로컬 터널을 확인할 수 있습니다. 인터넷 연결은 다른 네트워크에서 **Internet · Bridge**가 표시되는지 확인하세요. **연결 해제**를 해도 Steam 페어링은 유지됩니다.

**설정 → 앱 정보**에서 버전, 커밋 해시, 저장소 링크와 [Telegram](https://t.me/truesigma15) 및 [GitHub Issues](https://github.com/Onizuk0/switchlink/issues) QR 코드를 확인할 수 있습니다. **SwitchLink 업데이트**는 버전 번호를 먼저 비교합니다. 번호가 같으면 `vX.Y.Z-alpha` < `vX.Y.Z-beta` < `vX.Y.Z` 순입니다. 테스트 버전을 다운로드하려면 **A**, 취소하려면 **B**를 누르세요.

---

## SwitchLink를 만든 이유

처음엔 [`nsteamlink`](https://github.com/kxn/nsteamlink)를 사용했고 거의 모든 점이 마음에 들었지만, H.264만 지원한다는 점이 아쉬웠습니다. 더 나은 환경을 원해 Moonlight도 시도해 봤지만, Sunshine 설치와 설정이 훨씬 복잡하고 Linux에서 다루기 끔찍했으며 제 환경에서는 스트리밍 화질도 만족스럽지 않았습니다. 그래서 일반 Steam과 바로 연결되면서 원하는 코덱, 제어 기능, 완성도를 갖춘 SwitchLink를 직접 만들었습니다.

---

## 주요 기능

- **Steam Remote Play 직접 연결** — 로컬 네트워크의 일반 Steam과 바로 페어링(선택적 Wake-on-LAN, IP 직접 입력, AnySteamLink 지원).
- **H.264 / HEVC 하드웨어 디코딩** — Tegra NVDEC 및 `deko3d` 렌더링으로 **720p / 900p / 1080p**(30/60/90/120 FPS)와 독 모드 **1440p**(30/60 FPS) 지원.
- **게임별 화질 프로필** — 각 게임마다 **휴대 모드**와 **독 모드** 설정을 따로 저장.
- **홈 메뉴 바로가기와 편집기** — SwitchLink나 최근 게임을 Switch 홈 메뉴에 고정하고 아이콘, 이름, 배지, 배경색을 기기에서 직접 꾸밀 수 있습니다.
- **내장 20초 네트워크 테스트** — 연결 상태를 점검해 두 모드의 권장 설정을 제안.
- **스트리밍 중 실시간 제어** — 스케일링 필터(`Bilinear`, `Lanczos2`, `Lanczos2 + CAS`), 통계 오버레이, 오디오 버퍼, 터치스크린, 게임 종료, 연결 해제를 즉시 전환.
- **자이로스코프 & HD 진동** — Steam Input에 Switch Pro 컨트롤러로 인식되며, 스틱 데드존과 메뉴/스트림 개별 음량 조절 지원.
- **간편한 유지보수** — 포터블 PC 설치 프로그램, 앱 내 `.nro` 업데이터(`Update SwitchLink`), 8개 UI 언어 선택 가능.

### 게임을 홈 메뉴에 바로 고정하기

한 번 실행한 게임은 PC용 별도 도구 없이도 최근 게임 목록에서 Nintendo Switch 홈 메뉴 전용 바로가기로 만들 수 있습니다. 게임에서 **`X`**를 누르면 아이콘(Steam 아트워크 또는 SD 카드의 PNG/JPEG/ICO), 이름, SwitchLink 배지 표시 여부, 그리고 아이콘에서 추출한 색상이나 프리셋·HEX 기반 배경색을 고를 수 있습니다.

<p align="center">
  <img src="docs/images/edit_shortcut_menu.jpg" alt="게임 바로가기 편집기" width="760">
</p>

### 깔끔한 설정과 내장 업데이트

**`+`**를 눌러 스트리밍 화질, 네트워크 및 PC(Wake-on-LAN 포함), 앱 설정을 구성하세요. 8개 언어 전환, 메뉴/스트림 개별 볼륨, 스틱 데드존, SwitchLink 홈 고정, 로그 삭제, 그리고 **Update SwitchLink**를 통한 새 버전 설치까지 한곳에서 끝낼 수 있습니다.

<p align="center">
  <img src="docs/images/settings_application_page.jpg" alt="앱 설정" width="760">
</p>

---

## 장점

- **별도 호스트 서버 불필요** — Linux나 Windows에서 Sunshine을 만질 필요 없이 쓰던 Steam을 그대로 사용합니다.
- **기기에서 끝내는 바로가기** — 외부 포워더 생성기 없이 최근 Steam 게임을 홈 타일로 추가합니다.
- **게임·모드별 자동 기억** — 휴대 모드든 독 모드든 게임마다 원하는 설정을 유지합니다.
- **쉬운 설치와 업데이트** — DBI MTP로 연결해 **Install**을 누르고, 이후엔 앱 안에서 바로 업데이트하세요.

---

<a id="comparison"></a>

## 비교

| 기능 | **SwitchLink v1.7.0-alpha** | [Moonlight-Switch 1.5.0](https://github.com/XITRIX/Moonlight-Switch) | [nsteamlink](https://github.com/kxn/nsteamlink/blob/main/README.md) |
| :--- | :--- | :--- | :--- |
| **PC 호스트** | **Steam Remote Play** | Sunshine / GameStream | Steam Remote Play |
| **홈 게임 바로가기** | **Switch에서 직접 설치** | NSP 포워더 (PC 제작) | 클라이언트 바로가기만 |
| **바로가기 편집기** | **아이콘, 이름, 색상** | PC 포워더 생성기 | — |
| **화질 프로필** | **게임별 · 휴대 / 독** | 해상도, FPS, 비트레이트 | 자동 720p / 1080p |
| **비디오 및 모드** | **H.264 / HEVC · 최대 1440p, 30–120 FPS** | H.264 / HEVC · 720p / 1080p, 30/60 FPS | H.264 · 720p / 1080p, ≤ 60 FPS |
| **필터 / 네트워크 테스트** | **Bilinear / Lanczos2 / CAS · 20초 테스트** | — | 테스트 및 권장 설정 |
| **자이로스코프** | **Steam Input 경유 Switch Pro** | Sunshine DS4 에뮬레이션 (1P) | Steam Input |
| **설치 및 언어** | **PC GUI 설치기 (DBI MTP) / NRO · 8개 언어** | HB App Store / NRO · 시스템 언어 | NRO · 영어 / 중국어 |

<sub>오리지널 Nintendo Switch 기준입니다. 대시(`—`)는 연결된 문서에서 동등 기능이 확인되지 않았음을 뜻합니다. [Moonlight-NX 1.2.0](https://github.com/rock88/moonlight-nx)은 구형 GameStream 클라이언트입니다(720p/1080p, 30/60 FPS, NRO).</sub>

---

<a id="install"></a>

## 설치

### 방법 1: 포터블 PC 설치기 (Windows & Linux)

[**Releases**](../../releases)에서 OS에 맞는 설치기를 내려받으세요:
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` — 더블 클릭 실행(관리자 권한 불필요).
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` — `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage`(`sudo` 제외) 실행 후 구동.

1. 설치기에서 언어를 선택하고 **Next**를 클릭합니다.
2. Switch를 USB로 연결한 뒤 **hbmenu** → **DBI** → **`Run MTP responder`**를 엽니다(또는 Hekate USB Mass Storage / 카드 리더기로 SD 마운트).
3. **Nintendo Switch detected!**가 뜨면 **Install**을 클릭합니다(`SD:/switch/switchlink/switchlink.nro`).
4. SwitchLink를 실행하고 메인 화면에서 **`-`**를 눌러 홈 메뉴에 추가합니다.

### 방법 2: 수동 `.nro` 설치

macOS에서는 아래 절차에 따라 수동으로 설치하세요. Hekate USB Mass Storage로 SD 카드를 USB에 연결하거나 카드 리더기를 사용할 수 있습니다.

1. [**Releases**](../../releases)에서 `switchlink.nro`를 내려받습니다.
2. `sdmc:/switch/switchlink/switchlink.nro` 경로에 복사합니다.
3. 아무 게임이나 실행할 때 **`R`**을 길게 눌러 전체 메모리 모드로 **Homebrew Menu**를 열고 SwitchLink를 실행합니다(**`-`**로 홈 바로가기 추가).

> **권장 시작값:** 순정 클럭 기준 **1080p @ 60 FPS**, **30–35 Mbps** 또는 **Auto** 비트레이트를 권장합니다. `90/120 FPS`와 `1440p`는 부하가 큰 선택형 모드입니다(Switch 화면은 60 Hz).

### 첫 연결 및 단축키

1. Steam에서 **Remote Play**를 켜고 두 기기를 같은 로컬 네트워크에 연결한 뒤 SwitchLink에서 PC를 선택합니다(`Y` 재검색, `X` IP 수동 입력).
2. Switch 화면의 PIN을 PC Steam에 입력합니다(별도의 4~8자리 연결 PIN을 요구하면 Switch에서 입력).

| 단축키 | 동작 |
| :--- | :--- |
| **`-`** *(메인 화면)* | 홈 메뉴에 SwitchLink 바로가기 추가 / 업데이트 |
| **`L + R + +`** *(스트림 중)* | SwitchLink 측면 메뉴 열기(필터, 통계, 오디오 버퍼, 터치, 종료/연결 해제) |
| **`L + R + -`** *(스트림 중)* | Steam Big Picture 오버레이 열기 / 닫기 |

<details>
<summary><b>자주 발생하는 문제 해결</b> (Linux 캡처, Steam Input 자이로)</summary>

- **Linux — 외부 런처(Rockstar, EA, Ubisoft), 데스크톱 모드, Steam 측면 오버레이가 검은 화면일 때:** `steam -pipewire`로 Steam을 실행하고 공유 창에서 모니터를 선택한 뒤 **Remember / Restore on future sessions**를 체크하고 **Share**를 누르세요.
- **PC 게임에서 자이로가 반응하지 않을 때:** Steam Input은 기본으로 Xbox 360(자이로 없음)을 에뮬레이트합니다. Steam 게임별 **Controller Settings** → **Gyro Behavior**를 **As Mouse** 또는 **As Joystick**으로 변경하세요.

</details>

---

<a id="build"></a>

## 소스에서 빌드

```bash
git clone --recurse-submodules https://github.com/Onizuk0/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

빌드 과정에서 RomFS 리소스 생성, 셰이더 및 `build-switch/switchlink.nro` 컴파일, **자동 호스트 테스트** 실행, `dist/` 설치기 패키징이 자동으로 진행됩니다.

<details>
<summary><b>필수 devkitPro 및 호스트 의존성</b></summary>

**devkitPro**(`devkitA64`)와 Switch 패키지를 설치하세요:

```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-libpng switch-mbedtls switch-libopus switch-zlib
```

호스트 빌드 도구: `git`, `python3`, `cmake`, `ninja`, `gcc`, `g++`, `imagemagick`, `squashfs-tools`, `libpng-dev`, `libjpeg-dev`, `libcurl4-openssl-dev`, `libmbedtls-dev`, `libprotobuf-c-dev`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`.

</details>

---

## 크레딧

Switch 홈브류 커뮤니티의 오픈소스 프로젝트 위에 구축되었습니다: **[`nsteamlink`](https://github.com/kxn/nsteamlink)**(프로토콜 분석 및 시스템 통합), **[`ihslib`](https://github.com/mariotaku/ihslib)**, **[`deko3d`](https://github.com/devkitPro/deko3d)**, **[`libnx`](https://github.com/switchbrew/libnx)**, **`switch-ffmpeg`(`NVTEGRA`)**, **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c)**, **[`nx-hbloader`](https://github.com/switchbrew/nx-hbloader)**.

---

<a id="ai-reference"></a>

<details>
<summary><b>기술 레퍼런스 (AI 어시스턴트 및 개발자용)</b> — 클릭하여 펼치기</summary>

### AI 어시스턴트 참고 사항
- 프로젝트: **SwitchLink v1.7.0-alpha**(`CMakeLists.txt`의 `project(switchlink VERSION 1.7.0 LANGUAGES C CXX)`).
- 개발 방식: AI 지원 개발(vibecoded) + 실제 Nintendo Switch 수동 테스트 + `tests/run_tests.sh`의 **자동 테스트**.
- **중요:** SwitchLink의 지연 시간, 디코딩 시간, 렌더링 시간 벤치마크 수치는 공식 측정되지 않았으므로 **임의로 생성하거나 인용하지 마세요**.
- 목적: C++20/C11, `deko3d` 직접 렌더링, Tegra NVDEC 하드웨어 디코딩 기반의 **Steam Remote Play**(및 **AnySteamLink**) 네이티브 Switch 홈브류 클라이언트.

### 기술 스택 및 의존성
- 언어 및 빌드: C++20(`-Wall -Wextra -Werror -Wno-unknown-pragmas`), C11, CMake >= 3.22, Ninja, devkitA64 / `Switch.cmake`, `uam` GLSL 컴파일러.
- 콘솔 라이브러리: `libnx`, `deko3d`, `switch-ffmpeg`(`libavcodec`, `libavutil`, `libswscale`, `AV_PIX_FMT_NVTEGRA`), `switch-sdl2`, `switch-sdl2_ttf`, `switch-libopus`, `switch-curl`, `switch-libjpeg-turbo`, `switch-libpng`, `switch-mbedtls`, `switch-zlib`.
- 서드파티 및 패치: `third_party/protobuf-c`, `third_party/ihslib`(CMake 구성 시 자동 적용: `ihslib-high-fps-upgrade.patch`, `ihslib-stability-upgrade.patch`, `ihslib-security-upgrade.patch`, `ihslib-game-icon-upgrade.patch`, `ihslib-pin-retry-upgrade.patch`, `ihslib-bridge-upgrade.patch`, `ihslib-rumble-upgrade.patch`, `ihslib-switchlink.patch`, `ihslib-asl.patch`).

### 저장소 구조
- `src/main.cpp` — 진입점.
- `src/core/`:
  - `config.hpp` / `config.cpp` — `AppConfig`, `StreamProfile`, `GameProfile`, `SavedHost`, `RecentGame`, `GameShortcut`, 저장/로드, 검증, MAC 파싱, 스틱 데드존.
  - `i18n.hpp` / `i18n.cpp` / `i18n_defaults.inc` / `i18n_legacy.inc` — 8개 언어(EN, RU, ES, DE, PT, ZH-CN, JA, KO).
  - `logger.hpp` / `logger.cpp` — 파일 로깅.
  - `platform.hpp` / `platform.cpp` — Horizon OS 유틸리티.
  - `release_updater.hpp` / `release_updater.cpp` / `github_releases.hpp` — 앱 내 `.nro` 업데이터.
  - `ui_sounds.hpp` / `ui_sounds.cpp` — 절차적 48 kHz 스테레오 UI 사운드 신시사이저(9종: `paid`, `landed`, `drift`, `hail`, `purr`, `perk`, `glide`, `latch`, `boot`; 사인/삼각/사각파, Biquad 필터, `std::tanh` 소프트 리미터; 외부 음원 없음).
  - `cover_loader.hpp` / `cover_loader.cpp` — 게임 커버 로드(616×353 비율).
  - `game_icon.hpp` / `game_icon.cpp` / `icon_source.cpp` — 아이콘 확보(`https://api.steamcmd.net/v1/info/<appid>`, 스트림 아이콘, 로컬 PNG/JPEG/ICO).
  - `shortcut_options.hpp` / `shortcut_options.cpp` — 이름 길이(`35`자), HEX 파싱, 경로 검증.
  - `shortcut_package.hpp` / `shortcut_package.cpp` / `shortcut_template.c` — `NSLFWD01` 3-NCA 포워더 빌더.
  - `shortcut_installer.hpp` / `shortcut_installer.cpp` / `game_shortcuts.hpp` / `game_shortcuts.cpp` — 기기 내 봉인 및 등록.
  - `host_keys.hpp`, `telemetry.hpp`.
- `src/stream/`:
  - `steam_client.hpp` / `steam_client.cpp` — `ihslib` 세션, 탐색, 페어링, Wake-on-LAN, 직접 IP / ASL, `NetworkTest`, 텔레메트리, 스트림 루프.
  - `stream_governor.hpp` — capped-VBR 비트레이트 및 동적 해상도 제어기(`StreamGovernor`).
  - `audio_pacer.hpp` — 지터 버퍼 및 드리프트 리샘플러(`AudioPacer`).
- `src/video/`:
  - `video_decoder.hpp` / `video_decoder.cpp` — `AV_PIX_FMT_NVTEGRA` 출력 NVDEC 디코더(`switch-ffmpeg`).
  - `decode_queue_policy.hpp` — 압축 패킷 큐 깊이/유효시간 제한(`DecodeQueuePolicy`) 및 키프레임 복구.
  - `nal_inspector.hpp` / `nal_inspector.cpp` — NAL 검사.
- `src/ui/`:
  - `deko_renderer.hpp` / `deko_renderer.cpp` — `deko3d` 스왑체인, NVDEC 서피스 임포트, GPU 타임스탬프, 쿼드 렌더링.
  - `shaders/quad.vert` & `shaders/quad.frag` — GLSL 460을 `uam`으로 `.dksh` 변환 후 `sl_quad_vert` / `sl_quad_frag`로 임베드.
  - `app_ui.hpp` / `app_ui.cpp` / `settings_layout.hpp` / `theme.hpp` — 메인 UI, 설정, 측면 메뉴, 오버레이, 포커스 처리.
  - `shortcut_editor.hpp` / `shortcut_editor.cpp` — 3탭 편집기(`Icon`, `Name`, `Background`).
- `cmake/` — `prepare_assets.py`(RomFS `.rgba` 및 `icon_256.jpg`), `shortcut_characters.py`(`shortcut_characters.inc`), `EmbedBinary.cmake`.
- `installer/` — `linux_installer.cpp` + `linux_mtp.hpp`, `win_installer.cpp` + `win_mtp.hpp` + `win_strings.hpp`, `build_installers.sh`.
- `tests/` — `run_tests.sh`, `test_framework.hpp`, `main.cpp`, `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`, `test_bridge.cpp`, `test_release.cpp`, `test_settings.py`.
- `docs/images/` — `main_menu.jpg`, `edit_shortcut_menu.jpg`, `settings_application_page.jpg`, `connecting_to_pc.jpg`.

### 빌드 파이프라인 (`CMakeLists.txt`)
1. `third_party/ihslib`, `third_party/protobuf-c` 서브모듈 확인.
2. `ihslib` 업그레이드 및 SwitchLink/ASL 패치 적용.
3. Python으로 `shortcut_characters.inc`, RomFS 에셋, `icon_256.jpg` 생성.
4. `uam`으로 `src/ui/shaders/quad.{vert,frag}` 컴파일 후 C 배열로 임베드.
5. `protobuf-c-static`, `ihslib`, `ihslib-hid-sdl`, `switchlink_core`, `switchlink` 링크(`nx_generate_nacp`, 제작자 `ixenet`, `nx_create_nro`).
6. `switchlink_tests`(`ALL`): `tests/run_tests.sh` 실행(`-std=c++20 -O2 -Wall -Wextra -Werror`).
7. `switchlink_installers`(`ALL`): `installer/build_installers.sh`로 `dist/SwitchLink-Installer-Linux-x86_64.AppImage` 및 `dist/SwitchLink-Installer-Windows-x64.exe` 생성.

### 스레딩 및 Horizon OS 통합
- `svcSetThreadCoreMask`로 코어 고정(예: `src/stream/steam_client.cpp`의 `svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 0x7)`):
  - **Core 0:** UI 루프, `deko3d` 제출, VSync 대기, 컨트롤러/IMU/터치 폴링, 절차적 UI 사운드.
  - **Core 1:** `IHSVideo` 재조립, Cauchy RS FEC 복구, `VideoDecoder`(NVDEC), 20초 `NetworkTest`.
  - **Core 2:** `IHSSession` UDP I/O, Opus 48 kHz 스테레오 디코딩, 전용 HD 진동 워커.
- UDP 수신 버퍼(`third_party/ihslib/src/platforms/ihs_udp_posix.c`): 브로드캐스트 탐색 소켓은 `SO_RCVBUF = 32 KB`(`bsd:u` 메모리 절약). Switch 미디어 소켓은 `1 MB` 시도 후 `512 KB` / `256 KB` 폴백.
- 단일 `audout` 인계: 스트림 시작 전 UI 오디오 일시 중지, 종료 후 재개하여 Opus 오디오 충돌 방지.
- Applet 포커스(`src/ui/app_ui.cpp`): `appletGetFocusState() == AppletFocusState_InFocus` 확인으로 포커스 상실 시(HOME 버튼 등) 입력·진동·터치 초기화.

### 비디오 파이프라인 및 셰이더
- 디코더(`src/video/video_decoder.cpp`): `switch-ffmpeg`로 H.264/HEVC → `AV_PIX_FMT_NVTEGRA`. `ctx->framerate = AVRational{1000, 1}` 고정으로 Tegra NVDEC 동적 클럭 저하 방지.
- 제로카피 임포트(`src/ui/deko_renderer.cpp`): NVDEC block-linear 서피스(`DkTileSize_TwoGobs`)를 `DkImageFormat_R8_Unorm`(휘도) / `DkImageFormat_RG8_Unorm`(색차)로 CPU 복사나 OpenGL/Mesa 없이 `deko3d`에 직접 임포트.
- 프래그먼트 셰이더(`src/ui/shaders/quad.frag`, GLSL 460):
  - `VideoFilter::Bilinear`: 하드웨어 바이리니어 + TPDF 디더링(`(n1 - n2) * (0.75 / 255.0)`).
  - `VideoFilter::Lanczos2`: 16-tap(4×4) windowed-sinc 휘도 복원 + TPDF 디더링.
  - `VideoFilter::Lanczos2Sharp`: 16-tap Lanczos2 + AMD FidelityFX 스타일 CAS(`wCas = -0.185 * amp`, `[mn, mx]` 클램프) + TPDF 디더링.
- 디코드 큐 정책(`src/video/decode_queue_policy.hpp`):
  - `requested_fps <= 60`: 용량 `3`(저지연) 또는 `8`, 상한 `(low_latency ? 2 : 4) * (34 ms @ 30 FPS | 17 ms @ 60 FPS)`.
  - `requested_fps > 60`(`90`/`120 FPS`): 용량 `2`(저지연) 또는 `4`, 예산 `ceil(periods * 1e9 / clamp(target_fps, 60, 120))`.
  - 복구(`recovery_start`): 남은 용량에 맞는 최신 미만료 키프레임과 연속 의존 프레임만 유지.
  - 의도적 스킵은 디코드 드롭과 별도 집계하며, 렌더러는 최신 디코딩 프레임을 출력.

### [SwitchLink Bridge · SLB1](README.md#switchlink-bridge)

SwitchLink Bridge 인터넷 직접 연결은 실험 단계입니다. PC 앱은 별도 프로젝트입니다.

### 스트리밍 프로토콜, FEC, StreamGovernor, AudioPacer
- 탐색 및 인증: Steam Remote Play(`UDP 27036`)와 **AnySteamLink (ASL)**(`UDP 27047`) 프로브. 선택적 4~8자리 연결 PIN 및 Wake-on-LAN(`SavedHost::wake_mac`) 지원.
- Cauchy Reed-Solomon FEC(`third_party/ihslib/src/session/channels/fec_decoder.c`): `UnreliableFEC`(`type = 11`), 원시 다항식 `0x11d`의 `GF(256)` 연산.
- 20초 네이티브 `NetworkTest`: 비트레이트를 단계적으로 높이며 휴대/독 프로필 권장(`35000 kbps` 상한).
- 텔레메트리: 1 Hz `CFrameStatsListMsg`로 Steam 호스트 비트레이트 적응 지원.
- `StreamGovernor`(`src/stream/stream_governor.hpp`):
  - 명시적 capped-VBR 모드(`kMinBitrateKbps = 3500`).
  - 실제 네트워크 손실(`video_missing_packets` / 네트워크 오디오 폐기)에만 반응하며 0% 손실 VBR 저하(비주얼 노벨, 메뉴, 2D) 및 로컬 SDL 소비 무시.
  - `dynamic_resolution` 활성 시 7단계 16:9 사다리(`2560×1440` → `1920×1080` → `1600×900` → `1408×792` → `1280×720` → `1152×648` → `960×540`, 쿨다운 2500 ms)로 한 단계씩 조절 후 복구.
  - 비활성 시 해상도별 최소 클린 비트레이트와 호스트 품질 프리셋 유지.
- `AudioPacer`(`src/stream/audio_pacer.hpp`):
  - 초기 버퍼 확보 전까지 재생 일시 중지.
  - 넓은 데드존 외부에서 `±0.35%`(`±3500 ppm`) 한도로 부드럽게 리샘플링(내부는 정확히 `1.0`).
  - 정상 SDL `audren` 호출(`<= 50 ms`)과 DTX 무음(`>= 130 ms`)을 실제 네트워크 고갈(빈 큐에서 `51..129 ms`)과 구분.
  - 극단적 오버플로우(`>= cap_ms`) 시 64샘플 크로스페이드 적용.

### 입력, HD 진동 및 설정 모델
- 에뮬레이션(`third_party/ihslib/src/hid/sdl/`): **Nintendo Switch Pro Controller(`0x057e:0x2009`)**, 6축 IMU 포함.
- HD 진동 워커(`sdl_hid_write.c`): 독립 `"hid"` 세션 IPC `206`, `250 ms`(`250000000 ns`) 초과 프레임 폐기, Joy-Con 대역 분할, 47바이트 DualSense 리포트 파싱.
- 설정(`src/core/config.hpp`):
  - `handheld` / `docked` 분리 `StreamProfile` 및 게임별 `GameProfile`(`game_profiles`).
  - `ProfilePreset`: `Low`, `Medium`, `High`, `VeryHigh`, `Custom`.
  - `StreamResolution`: `720p`, `900p`, `1080p`, `1440p`(최대 60 FPS).
  - `fps`: `30`, `60`, `90`, `120`(≤ 1080p).
  - `bitrate_kbps`: `-1`(Auto), `0`(Unlimited / 100M), 수동 `2000..50000`(`kRecommendedMaxBitrateKbps = 35000`).
  - `CodecPreference`: `Auto`, `H264`, `HEVC`(기본 `HEVC`).
  - `StreamLaunchMode`: `BigPicture`, `Desktop`.
  - 기타: `fec_enabled`, `low_latency_video`, `low_latency_audio`, `fast_vsync_input`, `touch_input_enabled`, `auto_reconnect`, `left_stick_deadzone`, `right_stick_deadzone`, `ui_sound_volume`, `stream_volume`, `overlay_enabled`, `language_index`(`kLanguageCount = 8`).

### 홈 바로가기, 업데이터 및 PC 설치기
- 메인 앱 Title ID: `0x010053574c4b2000`(`src/core/shortcut_installer.hpp`).
- 게임 바로가기 접두사: `0x0100580000000000`(마스크 `0x000000ffffffe000`, 최근 목록 삭제 후 유지).
- 패키지: `nx-hbloader` 기반 평문 3-NCA 템플릿 `NSLFWD01`을 기기에서 `splCrypto`로 봉인하고 `ncm` / `ns`로 등록.
- 커스텀: `Icon`(`https://api.steamcmd.net/v1/info/<appid>`, 스트림 아이콘, `/switch/switchlink/icons/` 시작 로컬 PNG/JPEG/ICO 최대 16 MiB; 배지 선택 가능), `Name`(1~35자, 영숫자 포함), `Background`(추출 최대 6색, 프리셋, `#RRGGBB`, 자동 `Accent`).
- 업데이터(`src/core/release_updater.hpp`): 버전과 채널 비교, 진행률(`compute_download_percent`), `NRO0` / `ASET` / `NACP` 검증(`"SwitchLink"` 및 `NACP + 0x3060` 버전 일치), `.previous` 백업, 원자적 교체 및 실패 롤백.
- 설치기(`installer/`):
  - Linux: `SwitchLink-Installer-Linux-x86_64.AppImage`(`SDL2`·`libmtp` 내장 Type 2 AppImage).
  - Windows: `SwitchLink-Installer-Windows-x64.exe`(관리자 불필요 Win32/WPD 단독 바이너리).
  - 검증 OS: Windows 10 22H2, Windows 11 26H2, Debian 13, CachyOS 261122, Fedora 45.

### 알려진 문제 기술 진단
1. **Linux 외부 런처(Rockstar / EA / Ubisoft), Steam 측면 오버레이(`L+R+-`), Desktop 모드:**
   - 로그: `streaming_log.txt`의 `Unable to capture video: k_ECaptureFailedReasonPipewireRequired`.
   - 원인: 직접 실행 게임은 `GameOverlay_MovieStream`(Vulkan/OpenGL)을 쓰지만 외부 런처 자식 프로세스·측면 오버레이·Desktop은 PipeWire 필수 `Desktop_MovieStream`에 의존.
   - 해결: `steam -pipewire`로 실행, 모니터 선택 후 **Remember / Restore on future sessions** 체크 및 공유.
2. **자이로스코프(6축 IMU) 기본 비활성:**
   - 원인: Steam Input이 기본으로 자이로 없는 Xbox 360(XInput)을 에뮬레이트하여 `COMMAND_SET_SENSOR_ENABLED=0` 유지.
   - 해결: **Controller Settings** → **Gyro / Gyro Behavior**를 **As Mouse** 또는 **As Joystick**으로 설정(`COMMAND_SET_SENSOR_ENABLED=1`).

### 호스트 자동 테스트
- 실행기: `tests/run_tests.sh`(`cmake --build build-switch` 시 자동 실행).
- 모듈: `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`, `test_bridge.cpp`, `test_release.cpp`, `test_settings.py`.

### 크레딧 및 `nsteamlink` 참고 사항
SwitchLink는 독자적인 C++20/`deko3d` 아키텍처, HEVC 파이프라인, 셰이더, `StreamGovernor`, `AudioPacer`, 바로가기 편집기, UI를 사용하지만 다음 프로토콜/Horizon OS 패턴은 [`nsteamlink`](https://github.com/kxn/nsteamlink) 및 `STEAMLINK_PROTOCOL_RE.md`에서 차용·적응했습니다:
1. 네이티브 Steam `NetworkTest`(`network_test = true`, `steamid` 없는 `AuthenticationRequest`, 3× `KeepAlive` + `Heartbeat`, `StartNetworkTest` `frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`, `SetTargetBitrate` 증가, 채널 3 테스트 패킷, 채널 2 `CFrameStatsListMsg`).
2. `UnreliableFEC`(`type = 11`) 8바이트 헤더(`L`, `S`, `m`) 및 `GF(256)`(`0x11d`) 상의 Cauchy 역행렬 `inv[(m + j) ^ i]`.
3. 1 Hz `CFrameStatsListMsg` 텔레메트리.
4. 200 Hz HD 진동 구조(독립 `"hid"` 세션, IPC `206`, 250 ms 초과 폐기, Joy-Con 분할, 47바이트 DualSense 파싱).
5. HOME 포워더 템플릿(`nx-hbloader` 기반 `NSLFWD01` 3-NCA, `splCrypto` AES-XTS 봉인, `ncm`/`ns` 등록).
6. Applet 포커스 수명주기 및 `AppletFocusState` 상실 시 멀티터치·입력 리셋.

기타 핵심 라이브러리: [`ihslib`](https://github.com/mariotaku/ihslib)(Mariotaku), [`deko3d`](https://github.com/devkitPro/deko3d)(fincs), [`libnx`](https://github.com/switchbrew/libnx) 및 `switch-ffmpeg`(`NVTEGRA`)(devkitPro 및 averne), [`protobuf-c`](https://github.com/protobuf-c/protobuf-c), [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).

</details>
