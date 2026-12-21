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
  <a href="README.cn.md">中文 (简体)</a> ·
  <a href="README.jp.md">日本語</a> ·
  <b>한국어</b>
</p>

# SwitchLink

**SwitchLink**는 하드웨어 가속 **HEVC (H.265)** 디코딩, 직접적인 **제로 카피 `deko3d`** GPU 렌더링, **Late Latching**, **16-tap Lanczos2 + AMD FidelityFX CAS** 업스케일링, **Cauchy Reed-Solomon FEC**, 그리고 콘솔급의 현대적인 대시보드 UI를 중심으로 처음부터 설계된 **Steam Remote Play (In-Home Streaming)**용 고성능 네이티브 Nintendo Switch 홈브루 클라이언트(`.nro`)입니다. [AnySteamLink](https://github.com/Onizuk0/anysteamlink)를 사용하면 Steam 외 게임과 앱도 스트리밍할 수 있습니다.

> **개발 관련 참고 사항 (AI / Vibe-Coded 프로젝트):**
> SwitchLink는 AI의 도움을 받아 반복적으로 개발된 바이브 코딩 프로젝트이며, Nintendo Switch(Tegra X1) 실기 프로파일링과 함께 매 빌드마다 실행되는 **223개의 엄격한 단위 및 바이너리 계약 테스트**로 구성된 자동화된 호스트 테스트 스위트로 검증됩니다.

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink Main Menu" width="860">
</p>

---

## 하이라이트 및 실기 성능

소매용 Nintendo Switch 하드웨어(Horizon OS, Tegra X1 + BCM4356 5 GHz Wi-Fi, NVIDIA RTX 2080 호스트에서 스트리밍)에서 측정한 결과입니다:

- **1080p @ 60 FPS (HEVC, 30–40 Mbps):** NVDEC 하드웨어 디코딩 **2.4–3.7 ms**, `deko3d` GPU 렌더링(16-tap Lanczos2 + AMD CAS + 디더링) **~1.3–1.4 ms**, 프레임 드롭 없이 **60.0 FPS** 고정.
- **720p @ 60 FPS (HEVC):** NVDEC 하드웨어 디코딩 **0.7–1.7 ms**, **60.0 FPS** 고정.
- **슈퍼샘플링 지원:** Handheld 모드에서 **900p / 1080p** 슈퍼샘플링(16-tap Lanczos2로 720p까지 다운샘플링), Docked 모드에서 **1440p** 슈퍼샘플링(1080p까지 다운샘플링; 최대 60 FPS, 일상적인 사용에는 권장하지 않음).
- 게임 타일은 **616 × 353** 커버 이미지의 원본 종횡비를 유지하며, PC 타일의 크기는 그대로 유지됩니다.

### 고프레임률 스트리밍 (v1.5.0)

SwitchLink는 **30, 60, 90, 120 FPS** 스트리밍을 요청할 수 있습니다(최대 1080p, 1440p에서는 30/60 FPS로 제한). Switch 화면은 여전히 60 Hz로 동작하지만, 스트리밍 프레임률을 높이면 화면을 갱신할 때마다 더 최신 프레임을 표시해 지연 시간을 줄일 수 있습니다. 90/120 FPS에서는 디코딩 대기열을 대기 중인 패킷 4개(저지연 모드에서는 2개)로 제한하고, 호스트의 목표 프레임률에 따라 패킷의 대기 시간에도 제한을 둡니다. 렌더러는 가장 최근에 디코딩된 프레임을 사용하며, 의도적으로 건너뛴 프레임과 실제 손실을 구분해 집계합니다.

예비 테스트에서는 두 화면에 타이머를 띄우고 Google Pixel 8의 1/8배속 슬로 모션으로 촬영했습니다. PC 모니터 대비 영상 지연은 다음과 같았습니다(모드별 3회 측정).

| 스트리밍 모드 | 평균 영상 지연 |
| :--- | ---: |
| 1080p @ 60 FPS | 53.7 ms |
| 1080p @ 120 FPS | 38.7 ms |
| 720p @ 120 FPS | 40.3 ms |

이는 두 화면의 표시 시점 차이를 추정한 값이며, 입력부터 표시까지의 전체 지연을 측정한 값은 아닙니다. 결과는 호스트, 네트워크, 디코딩 부하에 따라 달라집니다.

### 권장 스트리밍 설정

- 휴대 모드와 독 모드 모두 **1080p @ 60 FPS, 30–35 Mbps 또는 자동 비트레이트**를 기본 설정으로 권장합니다.
- **90/120 FPS:** 지연 시간을 줄이기 위한 선택 모드로, 디코더 및 네트워크 부하가 증가합니다. 끊김이나 지연 증가가 발생하면 비트레이트를 낮추거나 60 FPS로 돌아가세요. 1080p/120 FPS 테스트에서는 35 Mbps가 더 높은 비트레이트보다 훨씬 안정적이었습니다.
- **35 Mbps 초과:** 기본 클럭으로 동작하는 기기에는 권장하지 않습니다. 더 높은 값은 오버클럭 기기용으로 제공되지만, 빠른 네트워크에서도 프레임 손실이 발생할 수 있습니다.
- **1440p:** 독 모드에서 선택할 수 있는 슈퍼샘플링 설정으로, 부하가 높아 일상적인 사용에는 권장하지 않습니다. **매우 높음** 프리셋은 이제 두 모드 모두 1080p/60 FPS, 35 Mbps를 사용하며, 기본 제공 프리셋에는 이러한 고부하 설정이 포함되지 않습니다.
- 설정 화면에 고부하 옵션별 경고와 전체 설명을 표시하고, 하단에는 현재 프로필 요약을 표시합니다. 네트워크 테스트는 평균 핑을 표시하고 권장 프로필의 비트레이트를 35 Mbps 이하로 제한합니다.

---

## 핵심 엔지니어링 솔루션

1. **제로 카피 NVDEC -> `deko3d` 비디오 파이프라인 (OpenGL 없음 / Mesa 없음 / CPU 복사 없음):**
   - `switch-ffmpeg`를 통해 H.265 (HEVC)와 H.264 (AVC)를 `AV_PIX_FMT_NVTEGRA` 하드웨어 서피스로 직접 디코딩합니다.
   - `ctx->framerate = {1000, 1}`을 고정하여 Tegra NVDEC의 동적 주파수 스케일링이 180 MHz로 다운클럭되는 것을 방지합니다.
   - NVDEC 블록-리니어 서피스(`DkTileSize_TwoGobs`)를 CPU 리드백이나 VIC DMA 복사 없이 `deko3d`(`DkImage` 루마 `R8_Unorm` + 크로마 `RG8_Unorm`)로 직접 임포트합니다.
2. **3가지 사용자 정의 `deko3d` GLSL 스케일링 및 재구성 모드 (`quad.frag`):**
   - **Bilinear:** 안티밴딩 디더링을 적용한 하드웨어 바이리니어 샘플링입니다.
   - **Lanczos2:** 진정한 16-tap($4 \times 4$ 커널) 윈도우드-싱크 루마 재구성입니다.
   - **Lanczos2 + Sharp (AMD FidelityFX CAS):** 16-tap Lanczos2에 대비 적응형 샤프닝(중간 대비 텍스처는 동적으로 강화하면서 고대비 텍스트/에지의 링잉은 보호)을 결합하고, 여기에 **삼각형(TPDF) 디더링**을 더해 어두운 그라디언트의 8비트 색상 밴딩을 제거합니다.
3. **VSync Late Latching 및 125–200 Hz 전체 입력 폴링:**
   - VSync 직후에 렌더링하여 프레임이 스왑체인 큐에서 약 15 ms 동안 유휴 상태로 머무르게 하는 대신, 코어 0은 1.4 ms의 `deko3d` GPU 패스를 제출하기 직전에 조건 변수에서 최대 **10 ms**까지 가장 신선한 NVDEC 프레임을 기다려 모션-투-포톤 지연을 **7–12 ms** 단축합니다.
   - Late Latching 구간 동안 SwitchLink는 버튼, 아날로그 스틱, **6축 IMU(자이로스코프 + 가속도계)**를 **125–200 Hz**로 폴링하여 컨트롤러 입력 지연을 절반으로 줄입니다.
4. **Horizon OS에서의 엄격한 3코어 스레드 선호도(`svcSetThreadCoreMask`):**
   - **코어 0:** 메인 UI 루프, `deko3d` 커맨드 버퍼 제출, VSync Late Latching, 125–200 Hz 컨트롤러/IMU/터치 폴링, 절차적 UI 오디오를 담당합니다.
   - **코어 1:** `IHSVideo` 패킷 재조립, Cauchy Reed-Solomon FEC 복구, `VideoDecoder`(NVDEC 워커), 20초 네트워크 벤치마크 워커를 담당합니다.
   - **코어 2:** `IHSSession` UDP 소켓 I/O(`SO_RCVBUF = 1 MB`), Opus 48 kHz 스테레오 오디오 디코딩, 전용 **200 Hz(5 ms) HD 럼블 워커**를 담당합니다.
5. **Cauchy Reed-Solomon FEC (`type = 11`) 및 네이티브 20초 네트워크 벤치마크:**
   - 완전한 `GF(256)`(다항식 `0x11d`) Cauchy 행렬 디코더가 네트워크 재전송을 기다리지 않고 손실된 UDP 비디오 샤드를 즉석에서 복구합니다.
   - 내장된 20초 네이티브 Steam `NetworkTest`가 호스트 비트레이트를 Switch Wi-Fi 칩의 물리적 한계(~48–61 Mbps)까지 끌어올리고, 버퍼블로트가 없는 구간에서만 RTT/지터를 엄격히 샘플링하며, 최적의 **Handheld** 및 **Docked** 프로파일을 자동으로 추천합니다.
   - `CFrameStatsListMsg`를 통해 실시간 프레임 텔레메트리(`DecodeBegin/End`, `UploadBegin/End`, `Displayed/Dropped`)를 보고하여 Steam의 **Auto Bitrate** 모드가 동적으로 적응하도록 합니다.
6. **절차적 PolyBLEP UI 신시사이저 및 단일 스트림 `audout` 핸드오버:**
   - 시작 시 순수 C++로 PolyBLEP 오실레이터, 바이쿼드 저역 통과 필터, 지수 엔벨로프, 소프트 `tanh` 리미팅을 사용해 9개의 스테레오 48 kHz UI 효과음을 합성합니다 — 외부 `.wav`/`.ogg` 파일이 전혀 필요하지 않습니다.
   - 스트리밍에 진입하기 전에 UI 오디오 장치를 자동으로 일시 중단하고 종료 시 복원하여, 20 ms(960 샘플) Opus 게임 오디오와의 Horizon OS `audout` 단일 스트림 충돌을 방지합니다.
7. **원클릭 Switch HOME 메뉴 포워더 설치 프로그램:**
   - 메인 화면에서 `[-]`를 누르면 `NSLFWD01` 3-NCA 패키지(`0x010053574c4b2000`)가 생성되고, `splCrypto`를 통해 콘솔 키로 기기에서 NCA 헤더를 봉인하며, `ncm`과 `ns`를 통해 Nintendo Switch HOME 메뉴에 바로가기를 직접 등록합니다.

<p align="center">
  <img src="docs/images/settings_handled_page.jpg" alt="SwitchLink Handheld Settings" width="860">
</p>

---

## 비교: SwitchLink vs. nsteamlink vs. Moonlight-NX

| 기능 | **SwitchLink** | **nsteamlink** | **Moonlight-NX** |
| :--- | :--- | :--- | :--- |
| **스트리밍 프로토콜** | **네이티브 Steam Remote Play** (추가 호스트 소프트웨어 불필요) | **네이티브 Steam Remote Play** (추가 호스트 소프트웨어 불필요) | **GameStream / Sunshine** (PC에 Sunshine/Apollo 설치 필요) |
| **Steam 외 게임** | **지원, [AnySteamLink](https://github.com/Onizuk0/anysteamlink) 사용** | 기본 지원 없음 | 지원, Sunshine/Apollo 사용 |
| **호스트 호환성** | Steam 및 Steam 외 게임과 앱을 위한 **AnySteamLink** | Steam | Sunshine/Apollo |
| **PC 페어링 관리** | 페어링한 PC를 삭제하고 PIN으로 다시 페어링 가능, 호스트가 요구하면 연결 PIN(4~8자리) 입력 | 버전에 따라 다름 | Sunshine/Apollo에서 관리 |
| **비디오 코덱** | Tegra NVDEC를 통한 **HEVC (H.265)** & **H.264 (AVC)** | H.264 (AVC) 전용 | Tegra NVDEC를 통한 HEVC (H.265) & H.264 (AVC) |
| **GPU 렌더러** | **직접 제로 카피 `deko3d`** (`AV_PIX_FMT_NVTEGRA`) | 제로 카피 `deko3d` | OpenGL / `deko3d` (브랜치에 따라 다름) |
| **업스케일링 / 다운샘플링 셰이더** | **3가지 모드:** Bilinear, **16-tap Lanczos2**, **Lanczos2 + AMD CAS + TPDF 디더링** | Bilinear 전용 | Bilinear |
| **슈퍼샘플링 해상도** | **720p, 900p, 1080p, 1440p** | 720p, 1080p | 720p, 1080p, 1440p |
| **Handheld / Docked 프로파일 분리** | **예** (도킹/언도킹 시 각각 5개 프리셋으로 자동 전환) | 아니요 (단일 전역 프로파일) | 아니요 (단일 활성 프로파일) |
| **VSync Late Latching & 125–200 Hz 입력** | **예** (최대 10 ms Late Latching + 125–200 Hz IMU/버튼) | 표준 60 Hz 프레임 루프 | 표준 프레임 페이싱 |
| **인스트림 라이브 사이드 메뉴 (`L+R++`)** | **예** (실시간 필터 전환, 오버레이, 오디오 버퍼, 125 Hz 입력, 게임 종료) | 아니요 | 오버레이 통계만 제공 |
| **20초 시각적 네트워크 벤치마크** | **예** (실시간 스펙트럼 차트 + Handheld/Docked 자동 추천) | 기본 네트워크 테스트 | 내장 시각적 벤치마크 없음 |
| **원클릭 HOME 메뉴 바로가기 (`[-]`)** | **예** (기기 내 `splCrypto` + `ncm`/`ns` 설치 프로그램) | 예 | 외부 NSP 포워더 도구 필요 |
| **원클릭 PC GUI 설치 프로그램** | **예** (DBI MTP를 지원하는 휴대용 `.AppImage`, `.exe`, `.app`) | 아니요 | 아니요 |

---

## 크레딧 및 다른 프로젝트에서 가져온 내용

SwitchLink는 Nintendo Switch 홈브루 커뮤니티와 오픈소스 리버스 엔지니어링 작업의 어깨 위에 서 있습니다:

### [`nsteamlink`](https://github.com/kxn/nsteamlink)에서 가져와 적용한 내용
SwitchLink는 새로운 C++20/deko3d 아키텍처, HEVC 파이프라인, 사용자 정의 셰이더, UI로 처음부터 작성되었지만, 여러 핵심 프로토콜 및 시스템 통합 솔루션은 **`nsteamlink`**와 그 프로토콜 리버스 엔지니어링 문서(`STEAMLINK_PROTOCOL_RE.md`)에서 직접 연구하여 적용했습니다:
1. **네이티브 Steam `NetworkTest` 프로토콜 명세:** `network_test = true`로 핸드셰이크하고, `steamid` 없이 `AuthenticationRequest`, $3\times$ `KeepAlive` + `Heartbeat` 시작, `StartNetworkTest` (`frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`), `SetTargetBitrate` 램프업 처리, 채널 3에서 테스트 패킷 수신, 채널 2에서 `CFrameStatsListMsg` 보고를 수행합니다.
2. **`UnreliableFEC` (`type = 11`) 와이어 포맷 및 Cauchy RS 수학:** 8바이트 FEC 헤더 레이아웃(`L`, `S`, `m`)과 원시 다항식 `0x11d`를 사용하는 `GF(256)` 상의 Cauchy 행렬 역변환 `inv[(m + j) ^ i]`입니다.
3. **1 Hz `CFrameStatsListMsg` 텔레메트리:** 비디오 프레임 단계를 보고하여 Steam 호스트 측 자동 비트레이트 적응을 구동합니다.
4. **200 Hz HD 럼블 아키텍처:** IPC 명령 `206`과 함께 격리된 `"hid"` 서비스 세션을 사용하고, `250 ms`보다 오래된 진동 프레임을 버리며, 페어링된 Joy-Con에 저주파/고주파를 분배하고, 47바이트 Sony DualSense 럼블 리포트를 파싱합니다.
5. **기기 내 HOME 메뉴 바로가기 설치 프로그램:** `nx-hbloader`를 기반으로 한 `NSLFWD01` 평문 3-NCA 템플릿 구조, `splCrypto`를 통한 런타임 AES-XTS 헤더 봉인, `ncm`과 `ns`(IPC `16`)를 통한 등록입니다.
6. **애플릿 포커스 수명 주기 및 멀티터치:** Switch `HOME` 버튼을 눌러 포커스를 잃을 때(`AppletFocusState`) 컨트롤러 버튼, 스틱, 럼블 모터, 활성 터치 포인트를 초기화합니다.

### 기타 핵심 라이브러리 및 도구
- **Mariotaku의 [`ihslib`](https://github.com/mariotaku/ihslib):** Steam In-Home Streaming을 위한 기반 C 라이브러리입니다(SwitchLink에서는 FEC `type = 11`, `NetworkTest`, 직접 IP 검색 핑, `CQuitRequest`, Switch 6축 IMU/HD 럼블로 크게 확장했습니다).
- **fincs의 [`deko3d`](https://github.com/devkitPro/deko3d):** Nintendo Switch용 저수준 Maxwell GPU 그래픽 API입니다.
- **devkitPro & averne의 [`libnx`](https://github.com/switchbrew/libnx) & `switch-ffmpeg` (`NVTEGRA`):** Horizon OS 시스템 라이브러리 및 하드웨어 가속 NVDEC 디코딩입니다.
- **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c) & [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).**

---

## 설치 가이드

<p align="center">
  <img src="docs/images/connecting_to_pc.jpg" alt="Connecting to PC" width="860">
</p>

### 방법 1: 원클릭 휴대용 PC GUI 설치 프로그램 (Linux & Windows 권장)

사용 중인 운영 체제용 휴대형 설치 프로그램을 [**Releases**](../../releases) 페이지에서 내려받습니다:
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` (`SDL2`와 `libmtp`가 번들된 진정한 Type 2 AppImage — GNOME, KDE, Hyprland, Cosmic, XFCE 등에서 추가 패키지 없이 동작합니다)
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` (네이티브 독립 실행형 Win32/WPD 바이너리 — PowerShell, `.NET`, 관리자 권한이 필요하지 않습니다)
- **macOS:** `SwitchLink-Installer-macOS.app` *(Universal Binary, **참고:** 이 설치 프로그램은 실제 macOS 하드웨어에서 테스트되지 않았으며, macOS는 네이티브 MTP 지원이 없습니다 — macOS에서는 **방법 2(수동 `.nro` 설치)**를 적극 권장합니다)*

> **테스트 및 검증된 설치 프로그램 플랫폼:**
> Windows 10 22H2 · Windows 11 26H2 · Debian 13 · CachyOS 261122 · Fedora 45

**단계:**
1. **설치 프로그램 실행:**
   - **Linux:** `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage`를 실행하고(소문자 `+x`, **`sudo` 없이**), 더블 클릭 또는 `./SwitchLink-Installer-Linux-x86_64.AppImage`로 시작합니다.
   - **Windows:** `SwitchLink-Installer-Windows-x64.exe`를 더블 클릭하기만 하면 됩니다(관리자 권한이 필요하지 않습니다).
   - **macOS:** 대신 수동 설치(**방법 2**)를 권장합니다. 그래도 `.app`을 사용해 보려면 마우스 오른쪽 버튼으로 클릭 -> **Open**을 선택하고(또는 `xattr -cr SwitchLink-Installer-macOS.app` 실행), Hekate USB Mass Storage나 SD 카드 리더기로 Switch SD 카드를 마운트합니다.
2. 설치 프로그램 창에서 원하는 언어를 선택하고 **Next**를 클릭합니다.
3. USB 케이블로 Nintendo Switch를 PC에 연결하고, Switch에서 **hbmenu**를 엽니다(앨범 / 애플릿 모드도 동작합니다). **DBI**를 실행하고 **`Run MTP responder`**를 선택합니다(또는 Hekate USB Mass Storage / SD 카드 리더기로 SD 카드를 마운트합니다).
4. 녹색 표시등으로 **Nintendo Switch detected!**가 확인되면 **Install**을 클릭합니다 — 설치 프로그램이 `SD:/switch/switchlink/switchlink.nro`를 자동으로 생성합니다.
5. 콘솔에서 **SwitchLink**를 실행하고 메인 화면에서 **`[-]`**를 눌러 **SwitchLink** 아이콘을 Nintendo Switch HOME 메뉴에 바로 추가합니다!

---

### 방법 2: 수동 `.nro` 설치

1. [**Releases**](../../releases) 페이지에서 `switchlink.nro`를 내려받습니다.
2. `switchlink.nro`를 Nintendo Switch SD 카드의 다음 위치에 복사합니다:
   ```text
   sdmc:/switch/switchlink/switchlink.nro
   ```
3. Nintendo Switch에서 설치된 게임을 실행할 때 **`[R]`**을 누른 채로 시작하면 전체 메모리(Title Override) 모드의 **Homebrew Menu**가 열리며, 여기서 **SwitchLink**를 실행합니다.
4. *(선택 사항)* SwitchLink 메인 화면에서 **`[-]`**를 눌러 Switch HOME 메뉴에 네이티브 바로가기를 설치합니다.

---

### 방법 3: 소스에서 빌드

#### 사전 요구 사항
다음 Switch 패키지와 함께 **devkitPro**(`devkitA64`)를 설치하고, 호스트 빌드 도구(`cmake`, `ninja`, `gcc`, `g++`, `go`, `imagemagick`, `squashfs-tools`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`)를 설치합니다:
```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-mbedtls switch-libopus switch-zlib
```

#### 빌드 명령
```bash
git clone --recurse-submodules https://github.com/ixenet/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

`cmake --build build-switch` 중에 CMake는 자동으로 다음을 수행합니다:
1. `assets/`에서 RomFS `.rgba` 자산과 Switch 규격의 `icon_256.jpg`를 생성합니다.
2. `uam`을 통해 GLSL 셰이더(`quad.vert`, `quad.frag`)를 컴파일하고 **`build-switch/switchlink.nro`**를 빌드합니다.
3. **223개 테스트로 구성된 자동 호스트 검증 스위트**(`tests/run_tests.sh`)를 컴파일하고 실행합니다.
4. 새로 빌드된 `switchlink.nro`를 내장한 휴대용 Linux, Windows, macOS 설치 프로그램을 **`dist/`**에 패키징합니다.

---

## 컨트롤 및 인스트림 단축키

- **`[L] + [R] + [-]` (스트리밍 중):** 호스트 PC에서 **Steam Big Picture 오버레이**를 열거나 닫습니다.
- **`[L] + [R] + [+]` (스트리밍 중):** **SwitchLink 인스트림 사이드 메뉴**를 엽니다(성능 오버레이 전환, Bilinear / Lanczos2 / Lanczos2 + Sharp 간 스케일링 필터 전환, 60 ms / 125 ms 오디오 버퍼 전환, 125 Hz 입력 폴링 전환, 터치스크린 전환, 실행 중인 PC 게임 종료, 또는 연결 해제).
- **`[-]` (SwitchLink 메인 화면):** Nintendo Switch HOME 메뉴에 SwitchLink 바로가기를 설치/업데이트합니다.

---

## 알려진 문제 및 해결 방법

1. **타사 게임 런처(예: GTA V / Rockstar Launcher), Steam 사이드 오버레이(`[L] + [R] + [-]`), 그리고 Linux 호스트의 Desktop 모드:**
   - **증상:** Linux 호스트에서 외부 런처(*GTA V Enhanced Edition*(Rockstar Games Launcher 경유), EA App, Ubisoft Connect 등)를 통해 실행한 게임은 게임 창이 열린 뒤에도 Switch에 영상이 표시되지 않을 수 있습니다(Steam의 `streaming_log.txt`에 `Unable to capture video: k_ECaptureFailedReasonPipewireRequired` 기록). 마찬가지로 `[L] + [R] + [-]`를 눌러도 Steam Big Picture 퀵 액세스 사이드 메뉴가 표시되지 않을 수 있고, **Desktop** 실행 모드로 연결하면 비디오 스트림이 시작되지 않을 수 있습니다.
   - **원인:** Steam에서 직접 실행한 게임은 데스크톱 캡처 없이도 동작하는 Vulkan/OpenGL 게임 오버레이 훅(`GameOverlay_MovieStream`)을 사용합니다. 그러나 타사 런처의 자식 프로세스로 생성된 게임, 합성된 Steam 사이드 오버레이, Desktop 모드는 모두 Steam의 데스크톱/창 캡처 파이프라인(`Desktop_MovieStream`)에 의존하며, 이는 최신 Linux / Wayland 세션에서 PipeWire를 필요로 합니다.
   - **해결 방법:** Linux PC에서 `-pipewire` 플래그를 붙여 Steam을 실행합니다:
     ```bash
     steam -pipewire
     ```
     시스템 화면 캐스트 포털 대화상자에서 모니터를 선택하고 **Remember / Restore on future sessions**를 체크한 뒤 **Share**를 클릭합니다. 이렇게 하면 타사 런처 게임, `[L] + [R] + [-]` Steam 사이드 오버레이, Desktop 모드가 즉시 해결됩니다.

2. **PC 게임에서 자이로스코프(6축 IMU)가 기본적으로 반응하지 않음:**
   - **증상:** SwitchLink가 전체 6축 자이로스코프 및 가속도계 데이터를 네이티브 **Nintendo Switch Pro Controller (`0x057e:0x2009`)**로 스트리밍하지만, 대부분의 PC 게임은 기본 설정으로는 콘솔을 기울여도 반응하지 않습니다.
   - **원인:** 기본적으로 호스트 PC의 **Steam Input**은 PC 게임용으로 표준 **Xbox 360 Controller (XInput)**를 에뮬레이션합니다. Xbox 360 컨트롤러 규격에는 자이로스코프 축이 없기 때문에, 게임의 Steam Input 프로파일에서 자이로 매핑을 활성화하지 않는 한 Steam은 센서를 비활성 상태로 둡니다(`COMMAND_SET_SENSOR_ENABLED=0`).
   - **해결 방법:** PC의 Steam에서 해당 게임의 **Controller Settings**를 열고 -> **Gyro / Gyro Behavior**로 이동하여 자이로스코프를 **As Mouse (Gyro to Mouse)** 또는 **As Joystick**으로 설정합니다. Steam Input에서 마우스나 조이스틱으로 매핑되면 Steam이 즉시 센서 스트림을 활성화하고(`COMMAND_SET_SENSOR_ENABLED=1`) 콘솔의 움직임을 부드러운 에이밍으로 변환합니다.
