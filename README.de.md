<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="112" height="112">
</p>

<h1 align="center">SwitchLink</h1>

<p align="center">
  <b>Steam Remote Play-Client für Nintendo Switch</b> — direkt von Steam streamen, jedes Spiel anpassen und direkt vom HOME-Menü starten.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-v1.7.0--alpha-f59e0b?style=flat-square" alt="Version v1.7.0-alpha">
  <img src="https://img.shields.io/badge/platform-Nintendo%20Switch-e60012?style=flat-square" alt="Nintendo Switch">
  <img src="https://img.shields.io/badge/host-Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
  <img src="https://img.shields.io/badge/languages-8-64748b?style=flat-square" alt="8 Sprachen">
</p>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="README.ru.md">Русский</a> ·
  <a href="README.es.md">Español</a> ·
  <b>Deutsch</b> ·
  <a href="README.pt.md">Português</a> ·
  <a href="README.cn.md">中文 (简体)</a> ·
  <a href="README.jp.md">日本語</a> ·
  <a href="README.kr.md">한국어</a>
</p>

<p align="center">
  <a href="../../releases"><b>Download</b></a> ·
  <a href="#install">Installation</a> ·
  <a href="#comparison">Vergleich</a> ·
  <a href="#build">Kompilieren</a> ·
  <a href="#ai-reference">Technische Referenz (KI)</a>
</p>

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink-Hauptmenü" width="840">
</p>

> **Hinweis:** SwitchLink ist mit KI-Unterstützung entstanden (vibecoded), **wird aber manuell auf echter Nintendo Switch-Hardware getestet**. Jeder Build führt außerdem **automatisierte Tests** aus.

---

## Unterwegs spielen mit Bridge

**Bridge ist in der Alphaphase.** Installiere `v1.7.0-alpha` über [Releases](../../releases). Ältere Versionen finden nur stabile Updates. Im Heimnetz reicht Steam aus.

1. Starte zuerst einen Steam-Stream im Heimnetz. Öffne auf demselben PC [SwitchLink Bridge](https://github.com/Onizuk0/switchlink_bridge/releases) und fordere einen Kopplungscode an.
2. Öffne **Einstellungen → Netzwerk & PC → Bridge → PC verbinden**. Lies den Hinweis, wähle den PC mit **L/R** und dann **Koppeln**. Gib alle 32 Zeichen der Reihe nach ohne Leerzeichen ein.
3. Lass den PC mit Steam und Bridge eingeschaltet. Beim Spielstart sucht SwitchLink zuerst im LAN und versucht danach eine direkte UDP-Verbindung. Striktes NAT oder gesperrtes UDP können sie verhindern.

Bridge zeigt gekoppelte PCs und die Erreichbarkeit von Steam im LAN. **Bridge im LAN testen** prüft den lokalen Tunnel. Wechsle für den Internettest das Netz und achte auf **Internet · Bridge**. **Trennen** erhält die Steam-Kopplung.

**Einstellungen → Über SwitchLink** zeigt Version, Commit-Hash, Repository und QR-Codes für [Telegram](https://t.me/truesigma15) und [GitHub Issues](https://github.com/Onizuk0/switchlink/issues). **SwitchLink aktualisieren** vergleicht Versionsnummern. Bei gleicher Nummer gilt `vX.Y.Z-alpha` < `vX.Y.Z-beta` < `vX.Y.Z`. Mit **A** lädst du eine Testversion herunter, mit **B** brichst du ab.

---

## Warum ich SwitchLink gebaut habe

Ich habe mit [`nsteamlink`](https://github.com/kxn/nsteamlink) angefangen und fand eigentlich alles daran super — nur unterstützte es ausschließlich H.264. Ich wollte mehr und habe Moonlight ausprobiert. Moonlight erfordert jedoch Sunshine, das deutlich schwerer einzurichten ist, unter Linux furchtbar läuft und bei mir eine unbefriedigende Streaming-Qualität geliefert hat. Also habe ich SwitchLink gebaut: einen Client, der direkt mit dem normalen Steam funktioniert und die Codecs, Steuerung und Oberfläche bietet, die ich mir gewünscht habe.

---

## Was drin steckt

- **Direktes Steam Remote Play** — Kopplung mit dem normalen Steam im lokalen Netzwerk (optional mit Wake-on-LAN, manueller IP und AnySteamLink-Unterstützung).
- **Hardware-Decoding für H.264 & HEVC** — läuft über Tegra NVDEC und `deko3d` mit **720p / 900p / 1080p** (30/60/90/120 FPS) sowie **1440p** im Dock-Modus (30/60 FPS).
- **Qualitätsprofile pro Spiel** — getrennte **Handheld**- und **Docked**-Einstellungen für jeden Titel.
- **HOME-Menü-Verknüpfungen & Editor** — SwitchLink oder kürzlich gespielte Spiele direkt auf dem Switch-HOME-Menü anpinnen und Icon, Name, Badge sowie Hintergrundfarbe auf der Konsole anpassen.
- **Integrierter 20-Sekunden-Netzwerktest** — prüft die Verbindung und empfiehlt Einstellungen für beide Modi.
- **Live-Steuerung im Stream** — Skalierungsfilter (`Bilinear`, `Lanczos2`, `Lanczos2 + CAS`), Overlay, Audiopuffer, Touchscreen, Spiel beenden oder Verbindung trennen.
- **Gyroskop & HD Rumble** — wird in Steam Input als Switch Pro Controller erkannt, mit Stick-Totzonen und getrennter Lautstärke für Menü und Stream.
- **Einfache Pflege** — portabler PC-Installer, integrierter `.nro`-Updater (`Update SwitchLink`) und 8 wählbare UI-Sprachen.

### Spiele direkt ins HOME-Menü pinnen

Nachdem du ein Spiel einmal gestartet hast, kannst du es direkt aus der Liste der zuletzt gespielten Titel als eigene Verknüpfung auf dem Switch-HOME-Menü anlegen — ganz ohne PC-Tool. Drücke **`X`** auf dem Spiel, um ein Icon (aus Steam oder PNG/JPEG/ICO von der SD-Karte), den Namen, das SwitchLink-Badge und eine Hintergrundfarbe aus dem Icon, einer Vorlage oder einem HEX-Code festzulegen.

<p align="center">
  <img src="docs/images/edit_shortcut_menu.jpg" alt="Editor für Spielverknüpfungen" width="760">
</p>

### Aufgeräumte Einstellungen & integrierte Updates

Drücke **`+`**, um Streaming-Qualität, Netzwerk & PC (inklusive Wake-on-LAN) sowie App-Optionen einzustellen. Wähle aus 8 Sprachen, regle Menü- und Stream-Lautstärke getrennt, passe Stick-Totzonen an, füge SwitchLink selbst zum HOME-Menü hinzu, leere Logs oder installiere neue Releases direkt über **Update SwitchLink**.

<p align="center">
  <img src="docs/images/settings_application_page.jpg" alt="App-Einstellungen" width="760">
</p>

---

## Warum es sich lohnt

- **Kein zusätzlicher Host-Server** — einfach Steam weiter nutzen, ohne Sunshine-Aufwand unter Linux oder Windows.
- **Verknüpfungen direkt auf der Konsole** — aus jedem Steam-Spiel wird ohne PC-Forwarder-Generator eine HOME-Kachel.
- **Pro Spiel und Modus abgestimmt** — Handheld oder Dock, jedes Spiel merkt sich sein eigenes Profil.
- **Unkomplizierte Installation & Updates** — per DBI MTP verbinden, **Install** klicken und künftige Versionen direkt in der App einspielen.

---

<a id="comparison"></a>

## Vergleich

| Funktion | **SwitchLink v1.7.0-alpha** | [Moonlight-Switch 1.5.0](https://github.com/XITRIX/Moonlight-Switch) | [nsteamlink](https://github.com/kxn/nsteamlink/blob/main/README.md) |
| :--- | :--- | :--- | :--- |
| **PC-Host** | **Steam Remote Play** | Sunshine / GameStream | Steam Remote Play |
| **Spielverknüpfungen im HOME** | **Direkt auf der Switch** | NSP-Forwarder (vom PC) | Nur Client-Verknüpfung |
| **Verknüpfungs-Editor** | **Icon, Name & Farbe** | PC-Forwarder-Generator | — |
| **Qualitätsprofile** | **Pro Spiel · Handheld / Docked** | Auflösung, FPS & Bitrate | Auto 720p / 1080p |
| **Video & Modi** | **H.264 / HEVC · bis 1440p, 30–120 FPS** | H.264 / HEVC · 720p / 1080p, 30/60 FPS | H.264 · 720p / 1080p, ≤ 60 FPS |
| **Filter & Netzwerktest** | **Bilinear / Lanczos2 / CAS · 20s-Test** | — | Test & Empfehlungen |
| **Gyroskop** | **Switch Pro über Steam Input** | DS4 über Sunshine (P1) | Steam Input |
| **Installation & Sprachen** | **PC-GUI-Installer (DBI MTP) / NRO · 8 Sprachen** | HB App Store / NRO · Systemsprache | NRO · EN / ZH |

<sub>Bezieht sich auf die ursprüngliche Nintendo Switch. Ein Strich (`—`) bedeutet, dass die verlinkte Dokumentation keine entsprechende Funktion bestätigt. [Moonlight-NX 1.2.0](https://github.com/rock88/moonlight-nx) ist ein älterer GameStream-Client (720p/1080p, 30/60 FPS, NRO).</sub>

---

<a id="install"></a>

## Installation

### Option 1: Portabler PC-Installer (Windows & Linux)

Lade den Installer unter [**Releases**](../../releases) herunter:
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` — per Doppelklick starten (keine Admin-Rechte nötig).
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` — `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage` (ohne `sudo`) ausführen und starten.

1. Sprache im Installer wählen und auf **Next** klicken.
2. Switch per USB verbinden, **hbmenu** → **DBI** → **`Run MTP responder`** öffnen (oder SD-Karte per Hekate USB Mass Storage / Kartenleser einhängen).
3. Auf **Nintendo Switch detected!** warten und **Install** klicken (`SD:/switch/switchlink/switchlink.nro`).
4. SwitchLink auf der Switch starten und im Hauptbildschirm **`-`** drücken, um die App ins HOME-Menü aufzunehmen.

### Option 2: Manuell (`.nro`)

Installiere SwitchLink unter macOS wie unten beschrieben. Die SD-Karte lässt sich über Hekate USB Mass Storage oder mit einem Kartenleser einbinden.

1. `switchlink.nro` unter [**Releases**](../../releases) herunterladen.
2. Nach `sdmc:/switch/switchlink/switchlink.nro` kopieren.
3. **`R`** gedrückt halten, während ein Spiel gestartet wird, um das **Homebrew Menu** im vollen Speichermodus zu öffnen, und SwitchLink starten (**`-`** für HOME-Verknüpfung).

> **Empfohlener Startwert:** **1080p @ 60 FPS** mit **30–35 Mbit/s** oder **Auto**-Bitrate auf Standardtakt. `90/120 FPS` und `1440p` sind optionale Modi mit höherer Last (das Switch-Display selbst läuft mit 60 Hz).

### Erste Verbindung & Steuerung

1. **Remote Play** in Steam aktivieren, beide Geräte ins selbe lokale Netzwerk bringen und deinen PC in SwitchLink wählen (`Y` sucht erneut, `X` öffnet die manuelle IP-Eingabe).
2. Die auf der Switch angezeigte PIN in Steam auf dem PC eingeben (falls ein Host eine separate 4–8-stellige Verbindungs-PIN verlangt, auf der Switch eingeben).

| Tastenkombination | Aktion |
| :--- | :--- |
| **`-`** *(Hauptbildschirm)* | SwitchLink-Verknüpfung im HOME-Menü hinzufügen / aktualisieren |
| **`L + R + +`** *(im Stream)* | SwitchLink-Seitenmenü öffnen (Filter, Statistiken, Audiopuffer, Touch, Beenden/Trennen) |
| **`L + R + -`** *(im Stream)* | Steam Big Picture-Overlay öffnen / schließen |

<details>
<summary><b>Häufige Lösungen</b> (Linux-Aufnahme, Steam Input-Gyroskop)</summary>

- **Linux — schwarzes Bild bei Drittanbieter-Launchern (Rockstar, EA, Ubisoft), Desktop-Modus oder Steam-Seitenoverlay:** Steam mit `steam -pipewire` starten, Monitor im Screencast-Dialog wählen, **Remember / Restore on future sessions** aktivieren und auf **Share** klicken.
- **Gyroskop reagiert in PC-Spielen nicht:** Steam Input emuliert standardmäßig Xbox 360 (ohne Gyro). In Steam unter **Controller Settings** → **Gyro Behavior** auf **As Mouse** oder **As Joystick** stellen.

</details>

---

<a id="build"></a>

## Aus dem Quellcode bauen

```bash
git clone --recurse-submodules https://github.com/Onizuk0/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

Der Build erzeugt RomFS-Assets, kompiliert Shader und `build-switch/switchlink.nro`, führt alle **automatisierten Host-Tests** aus und packt die Installer nach `dist/`.

<details>
<summary><b>Benötigte devkitPro- & Host-Abhängigkeiten</b></summary>

**devkitPro** (`devkitA64`) und Switch-Pakete installieren:

```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-libpng switch-mbedtls switch-libopus switch-zlib
```

Host-Werkzeuge: `git`, `python3`, `cmake`, `ninja`, `gcc`, `g++`, `imagemagick`, `squashfs-tools`, `libpng-dev`, `libjpeg-dev`, `libcurl4-openssl-dev`, `libmbedtls-dev`, `libprotobuf-c-dev`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`.

</details>

---

## Danksagungen

Aufgebaut auf Open-Source-Arbeit der Switch-Homebrew-Community: **[`nsteamlink`](https://github.com/kxn/nsteamlink)** (Protokoll-RE & Systemintegration), **[`ihslib`](https://github.com/mariotaku/ihslib)**, **[`deko3d`](https://github.com/devkitPro/deko3d)**, **[`libnx`](https://github.com/switchbrew/libnx)**, **`switch-ffmpeg` (`NVTEGRA`)**, **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c)** und **[`nx-hbloader`](https://github.com/switchbrew/nx-hbloader)**.

---

<a id="ai-reference"></a>

<details>
<summary><b>Technische Referenz (für KI-Assistenten & Entwickler)</b> — zum Aufklappen klicken</summary>

### Kontexthinweis für KI-Assistenten
- Projekt: **SwitchLink v1.7.0-alpha** (`project(switchlink VERSION 1.7.0 LANGUAGES C CXX)` in `CMakeLists.txt`).
- Entwicklungsmodell: mit KI-Unterstützung erstellt (vibecoded), manuell auf echter Nintendo Switch-Hardware getestet, plus **automatisierte Host-Tests** in `tests/run_tests.sh`.
- **Wichtig:** **Keine** Latenz-, Decode- oder Renderzeit-Benchmarks für SwitchLink erfinden oder zitieren — es liegen bislang keine formellen Messungen vor.
- Zweck: nativer Nintendo Switch-Homebrew-Client für **Steam Remote Play** (und **AnySteamLink**-Hosts) in C++20/C11 mit direktem `deko3d`-Rendering und Tegra-NVDEC-Hardware-Decoding.

### Technologie-Stack & Abhängigkeiten
- Sprachen & Build: C++20 (`-Wall -Wextra -Werror -Wno-unknown-pragmas`), C11, CMake >= 3.22, Ninja, devkitA64 / `Switch.cmake`, `uam`-GLSL-Compiler.
- Konsolenbibliotheken: `libnx`, `deko3d`, `switch-ffmpeg` (`libavcodec`, `libavutil`, `libswscale`, `AV_PIX_FMT_NVTEGRA`), `switch-sdl2`, `switch-sdl2_ttf`, `switch-libopus`, `switch-curl`, `switch-libjpeg-turbo`, `switch-libpng`, `switch-mbedtls`, `switch-zlib`.
- Drittanbieter & Patches: `third_party/protobuf-c`, `third_party/ihslib` (automatisch in CMake angewendete Patches: `ihslib-high-fps-upgrade.patch`, `ihslib-stability-upgrade.patch`, `ihslib-security-upgrade.patch`, `ihslib-game-icon-upgrade.patch`, `ihslib-pin-retry-upgrade.patch`, `ihslib-bridge-upgrade.patch`, `ihslib-rumble-upgrade.patch`, `ihslib-switchlink.patch`, `ihslib-asl.patch`).

### Repository-Übersicht
- `src/main.cpp` — Einstiegspunkt.
- `src/core/`:
  - `config.hpp` / `config.cpp` — `AppConfig`, `StreamProfile`, `GameProfile`, `SavedHost`, `RecentGame`, `GameShortcut`, Persistenz, Validierung, MAC-Parsing, Stick-Totzonen.
  - `i18n.hpp` / `i18n.cpp` / `i18n_defaults.inc` / `i18n_legacy.inc` — 8 Sprachen (EN, RU, ES, DE, PT, ZH-CN, JA, KO).
  - `logger.hpp` / `logger.cpp` — Datei-Logging.
  - `platform.hpp` / `platform.cpp` — Horizon-OS-Hilfsfunktionen.
  - `release_updater.hpp` / `release_updater.cpp` / `github_releases.hpp` — integrierter `.nro`-Updater.
  - `ui_sounds.hpp` / `ui_sounds.cpp` — prozeduraler 48-kHz-Stereo-Synthesizer (9 Signale: `paid`, `landed`, `drift`, `hail`, `purr`, `perk`, `glide`, `latch`, `boot`; Sinus/Dreieck/Rechteck, Biquad-Filter, `std::tanh`-Limiter; keine externen Audiodateien).
  - `cover_loader.hpp` / `cover_loader.cpp` — Cover-Download (616×353).
  - `game_icon.hpp` / `game_icon.cpp` / `icon_source.cpp` — Icon-Quellen (`https://api.steamcmd.net/v1/info/<appid>`, Stream-Icon, lokale PNG/JPEG/ICO).
  - `shortcut_options.hpp` / `shortcut_options.cpp` — Namenslimit (`35` Zeichen), HEX-Parsing, Pfadprüfung.
  - `shortcut_package.hpp` / `shortcut_package.cpp` / `shortcut_template.c` — `NSLFWD01` 3-NCA-Forwarder-Builder.
  - `shortcut_installer.hpp` / `shortcut_installer.cpp` / `game_shortcuts.hpp` / `game_shortcuts.cpp` — Versiegelung & Registrierung auf dem Gerät.
  - `host_keys.hpp`, `telemetry.hpp`.
- `src/stream/`:
  - `steam_client.hpp` / `steam_client.cpp` — `ihslib`-Sitzungslebenszyklus, Suche, Pairing, Wake-on-LAN, direkte IP / ASL, `NetworkTest`, Telemetrie, Streaming-Loop.
  - `stream_governor.hpp` — capped-VBR Bitraten- & dynamischer Auflösungsregler (`StreamGovernor`).
  - `audio_pacer.hpp` — Jitter-Puffer & Drift-Resampler (`AudioPacer`).
- `src/video/`:
  - `video_decoder.hpp` / `video_decoder.cpp` — NVDEC-Decoder (`switch-ffmpeg`) nach `AV_PIX_FMT_NVTEGRA`.
  - `decode_queue_policy.hpp` — begrenzte Warteschlangen-Tiefe/Alterspolitik (`DecodeQueuePolicy`) und Keyframe-Wiederherstellung.
  - `nal_inspector.hpp` / `nal_inspector.cpp` — NAL-Inspektion.
- `src/ui/`:
  - `deko_renderer.hpp` / `deko_renderer.cpp` — `deko3d`-Swapchain, NVDEC-Surface-Import, GPU-Zeitstempel, Quad-Rendering.
  - `shaders/quad.vert` & `shaders/quad.frag` — GLSL 460 über `uam` zu `.dksh`, eingebettet als `sl_quad_vert` / `sl_quad_frag`.
  - `app_ui.hpp` / `app_ui.cpp` / `settings_layout.hpp` / `theme.hpp` — Haupt-UI, Einstellungen, Seitenmenü, Overlays, Fokusbehandlung.
  - `shortcut_editor.hpp` / `shortcut_editor.cpp` — 3-Tab-Editor (`Icon`, `Name`, `Background`).
- `cmake/` — `prepare_assets.py` (RomFS `.rgba` & `icon_256.jpg`), `shortcut_characters.py` (`shortcut_characters.inc`), `EmbedBinary.cmake`.
- `installer/` — `linux_installer.cpp` + `linux_mtp.hpp`, `win_installer.cpp` + `win_mtp.hpp` + `win_strings.hpp`, `build_installers.sh`.
- `tests/` — `run_tests.sh`, `test_framework.hpp`, `main.cpp`, `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`, `test_bridge.cpp`, `test_release.cpp`, `test_settings.py`.
- `docs/images/` — `main_menu.jpg`, `edit_shortcut_menu.jpg`, `settings_application_page.jpg`, `connecting_to_pc.jpg`.

### Build-Pipeline (`CMakeLists.txt`)
1. Prüft die Submodule `third_party/ihslib` und `third_party/protobuf-c`.
2. Wendet Upgrade- und SwitchLink/ASL-Patches auf `ihslib` an.
3. Erzeugt `shortcut_characters.inc`, RomFS-Assets und `icon_256.jpg` via Python.
4. Kompiliert `src/ui/shaders/quad.{vert,frag}` mit `uam` nach `.dksh` und bettet sie als C-Arrays ein.
5. Linkt `protobuf-c-static`, `ihslib`, `ihslib-hid-sdl`, `switchlink_core` und `switchlink` (`nx_generate_nacp`, Autor `ixenet`, `nx_create_nro`).
6. Target `switchlink_tests` (`ALL`): startet `tests/run_tests.sh` (`-std=c++20 -O2 -Wall -Wextra -Werror`).
7. Target `switchlink_installers` (`ALL`): startet `installer/build_installers.sh` und erstellt `dist/SwitchLink-Installer-Linux-x86_64.AppImage` und `dist/SwitchLink-Installer-Windows-x64.exe`.

### Threading & Horizon-OS-Integration
- Kernbindung über `svcSetThreadCoreMask` (z. B. `svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 0x7)` in `src/stream/steam_client.cpp`):
  - **Core 0:** UI-Hauptschleife, `deko3d`-Submission, VSync-Warten, Controller/IMU/Touch-Polling, prozedurales UI-Audio.
  - **Core 1:** `IHSVideo`-Reassembly, Cauchy-RS-FEC, `VideoDecoder` (NVDEC), 20s-`NetworkTest`.
  - **Core 2:** `IHSSession`-UDP-I/O, Opus-48-kHz-Stereodecoding, dedizierter HD-Rumble-Worker.
- UDP-Empfangspuffer (`third_party/ihslib/src/platforms/ihs_udp_posix.c`): Broadcast-Discovery nutzt `SO_RCVBUF = 32 KB` (schont `bsd:u`-Speicher); Switch-Medien-Socket versucht `1 MB`, Fallback `512 KB` / `256 KB`.
- `audout`-Handover: UI-Audio wird vor dem Stream pausiert und danach fortgesetzt, damit es nicht mit Opus-Spielaudio kollidiert.
- Applet-Fokus (`src/ui/app_ui.cpp`): prüft `appletGetFocusState() == AppletFocusState_InFocus` zum Zurücksetzen von Tasten, Sticks, Rumble und Touches bei Fokusverlust (z. B. HOME-Taste).

### Video-Pipeline & Shader
- Decoder (`src/video/video_decoder.cpp`): H.264/HEVC über `switch-ffmpeg` nach `AV_PIX_FMT_NVTEGRA`. Sperrt `ctx->framerate = AVRational{1000, 1}`, damit Tegra NVDEC nicht auf Minimaltakt herunterregelt.
- Zero-Copy-Import (`src/ui/deko_renderer.cpp`): importiert NVDEC-Block-Linear-Surfaces (`DkTileSize_TwoGobs`) direkt als `DkImageFormat_R8_Unorm` (Luma) und `DkImageFormat_RG8_Unorm` (Chroma) in `deko3d` ohne CPU-Kopie oder OpenGL/Mesa.
- Fragment-Shader-Modi (`src/ui/shaders/quad.frag`, GLSL 460):
  - `VideoFilter::Bilinear`: Hardware-Bilinear + TPDF-Dithering (`(n1 - n2) * (0.75 / 255.0)`) gegen 8-Bit-Banding.
  - `VideoFilter::Lanczos2`: 16-Tap (4×4) windowed-sinc Luma-Rekonstruktion + TPDF-Dithering.
  - `VideoFilter::Lanczos2Sharp`: 16-Tap Lanczos2 + AMD FidelityFX-artiges CAS (`wCas = -0.185 * amp`, auf `[mn, mx]` geklemmt) + TPDF-Dithering.
- Queue-Policy (`src/video/decode_queue_policy.hpp`):
  - `requested_fps <= 60`: Kapazität `3` (Low-Latency) bzw. `8`; Alterslimit `(low_latency ? 2 : 4) * (34 ms @ 30 FPS | 17 ms @ 60 FPS)`.
  - `requested_fps > 60` (`90`/`120 FPS`): Kapazität `2` (Low-Latency) bzw. `4`; Budget `ceil(periods * 1e9 / clamp(target_fps, 60, 120))`.
  - Recovery (`recovery_start`): behält nur das neueste nicht abgelaufene Keyframe samt zusammenhängender abhängiger Frames innerhalb der Restkapazität.
  - Bewusst übersprungene Frames werden getrennt von Decode-Drops gezählt; der Renderer nutzt den jeweils neuesten decodierten Frame.

### [SwitchLink Bridge · SLB1](README.md#switchlink-bridge)

Direkte Internetverbindung über SwitchLink Bridge. Der Client ist experimentell, die PC-Anwendung entsteht separat.

### Streaming-Protokoll, FEC, StreamGovernor & AudioPacer
- Suche & Auth: Steam Remote Play (`UDP 27036`) plus **AnySteamLink (ASL)** (`UDP 27047`). Optionale 4–8-stellige Verbindungs-PIN und Wake-on-LAN (`SavedHost::wake_mac`).
- Cauchy-Reed-Solomon-FEC (`third_party/ihslib/src/session/channels/fec_decoder.c`): `UnreliableFEC` (`type = 11`), `GF(256)` mit Polynom `0x11d`.
- Integrierter 20s-`NetworkTest`: nativer Steam-Bandbreitentest mit Empfehlungen für Handheld und Docked (Deckel `35000 kbps`).
- Telemetrie: 1 Hz `CFrameStatsListMsg` für die Bitraten-Anpassung auf dem Steam-Host.
- `StreamGovernor` (`src/stream/stream_governor.hpp`):
  - Expliziter capped-VBR-Modus (`kMinBitrateKbps = 3500`).
  - Reagiert nur auf echten Paketverlust im Netz (`video_missing_packets` / verworfene Audio-Pakete), ignoriert VBR-Einbrüche bei 0 % Verlust (Visual Novels, Menüs, 2D-Spiele) und lokale SDL-Drains.
  - Bei aktiviertem `dynamic_resolution`: 7-stufige 16:9-Leiter (`2560×1440` → `1920×1080` → `1600×900` → `1408×792` → `1280×720` → `1152×648` → `960×540`, 2500 ms Cooldown) und schrittweise Erholung.
  - Bei deaktiviertem `dynamic_resolution`: hält eine passende Mindestbitrate und den Qualitäts-Preset des Hosts.
- `AudioPacer` (`src/stream/audio_pacer.hpp`):
  - Pausiert Wiedergabe bis zum initialen Vorlaufpuffer.
  - Sanftes Resampling bis `±0.35%` (`±3500 ppm`) außerhalb einer breiten Totzone (innerhalb exakt `1.0`) gegen Takt-Drift ohne hörbare Tonhöhenschwankungen.
  - Trennt normale SDL-`audren`-Abrufe (`<= 50 ms`) und DTX-Stille (`>= 130 ms`) von echtem Netz-Hungern (`51..129 ms` bei 0 Bytes).
  - Bei starkem Überlauf (`>= cap_ms`): 64-Sample-Crossfade statt hartem Schnitt.

### Eingabe, HD Rumble & Konfiguration
- Controller-Identität (`third_party/ihslib/src/hid/sdl/`): **Nintendo Switch Pro Controller (`0x057e:0x2009`)** mit 6-Achsen-IMU.
- HD-Rumble-Worker (`sdl_hid_write.c`): isolierte `"hid"`-Sitzung über IPC `206`, verwirft Frames älter als `250 ms` (`250000000 ns`), Joy-Con-Frequenztrennung und 47-Byte-DualSense-Parsing.
- Konfiguration (`src/core/config.hpp`):
  - Getrennte `StreamProfile` für `handheld` / `docked` sowie `GameProfile` pro Spiel (`game_profiles`).
  - `ProfilePreset`: `Low`, `Medium`, `High`, `VeryHigh`, `Custom`.
  - `StreamResolution`: `720p` (1280×720), `900p` (1600×900), `1080p` (1920×1080), `1440p` (2560×1440; max. 60 FPS).
  - `fps`: `30`, `60`, `90`, `120` (bis 1080p).
  - `bitrate_kbps`: `-1` (Auto), `0` (Unlimited / 100M), manuell `2000..50000` (`kRecommendedMaxBitrateKbps = 35000`).
  - `CodecPreference`: `Auto`, `H264`, `HEVC` (Standard `HEVC`).
  - `StreamLaunchMode`: `BigPicture`, `Desktop`.
  - Weitere Felder: `fec_enabled`, `low_latency_video`, `low_latency_audio`, `fast_vsync_input`, `touch_input_enabled`, `auto_reconnect`, `left_stick_deadzone`, `right_stick_deadzone`, `ui_sound_volume`, `stream_volume`, `overlay_enabled`, `language_index` (`kLanguageCount = 8`).

### HOME-Verknüpfungen, Updater & PC-Installer
- Haupt-App-Title-ID: `0x010053574c4b2000` (`src/core/shortcut_installer.hpp`).
- Spiel-Verknüpfungs-Präfix: `0x0100580000000000` (Maske `0x000000ffffffe000`, bleibt beim Entfernen aus „Zuletzt gespielt“ erhalten).
- Format: eingebettete `NSLFWD01` 3-NCA-Vorlage (`nx-hbloader`), auf der Konsole via `splCrypto` versiegelt und über `ncm` / `ns` registriert.
- Anpassung: `Icon` (Steam über `https://api.steamcmd.net/v1/info/<appid>`, Stream-Icon oder lokales PNG/JPEG/ICO bis 16 MiB ab `/switch/switchlink/icons/`; optionales SwitchLink-Badge), `Name` (1–35 Zeichen, mind. alphanumerisch), `Background` (bis 6 Icon-Farben, Vorlagen, `#RRGGBB` oder Auto-`Accent`).
- Updater (`src/core/release_updater.hpp`): prüft verfügbare Versionen und Kanäle, Fortschritt (`compute_download_percent`), verifiziert `NRO0` / `ASET` / `NACP` (Name `"SwitchLink"` & exakte Semver-Version bei `NACP + 0x3060`), Backup als `.previous`, atomarer Tausch mit Rollback.
- Installer (`installer/`):
  - Linux: `SwitchLink-Installer-Linux-x86_64.AppImage` (Type 2 AppImage mit `SDL2` & `libmtp`).
  - Windows: `SwitchLink-Installer-Windows-x64.exe` (natives Win32/WPD-Binary ohne Admin-Rechte).
  - Verifizierte OS: Windows 10 22H2, Windows 11 26H2, Debian 13, CachyOS 261122, Fedora 45.

### Diagnose bekannter Probleme
1. **Drittanbieter-Launcher unter Linux (Rockstar / EA / Ubisoft), Steam-Seitenoverlay (`L+R+-`) & Desktop-Modus:**
   - Log: `Unable to capture video: k_ECaptureFailedReasonPipewireRequired` in `streaming_log.txt`.
   - Ursache: direkte Steam-Spiele nutzen `GameOverlay_MovieStream` (Vulkan/OpenGL), Kindprozesse, Seitenoverlay und Desktop benötigen `Desktop_MovieStream` mit PipeWire.
   - Lösung: `steam -pipewire` starten, Monitor auswählen, **Remember / Restore on future sessions** anhaken und freigeben.
2. **Gyroskop (6-Achsen-IMU) standardmäßig inaktiv:**
   - Ursache: Steam Input emuliert standardmäßig Xbox 360 (XInput) ohne Gyro und belässt `COMMAND_SET_SENSOR_ENABLED=0`.
   - Lösung: in **Controller Settings** → **Gyro / Gyro Behavior** auf **As Mouse** oder **As Joystick** stellen (`COMMAND_SET_SENSOR_ENABLED=1`).

### Host-Testsuite
- Skript: `tests/run_tests.sh` (automatischer Teil von `cmake --build build-switch`).
- Module: `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`, `test_bridge.cpp`, `test_release.cpp`, `test_settings.py`.

### Danksagungen & Übernommenes aus `nsteamlink`
Trotz eigener C++20/`deko3d`-Architektur, HEVC-Pipeline, Shader, `StreamGovernor`, `AudioPacer`, Verknüpfungs-Editor und UI wurden folgende Protokoll- und Horizon-OS-Muster aus [`nsteamlink`](https://github.com/kxn/nsteamlink) und `STEAMLINK_PROTOCOL_RE.md` adaptiert:
1. Natives Steam-`NetworkTest`-Protokoll (`network_test = true`, `AuthenticationRequest` ohne `steamid`, 3× `KeepAlive` + `Heartbeat`, `StartNetworkTest` mit `frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`, `SetTargetBitrate`-Ramp-up, Pakete auf Kanal 3, `CFrameStatsListMsg` auf Kanal 2).
2. `UnreliableFEC` (`type = 11`): 8-Byte-Header (`L`, `S`, `m`) und Cauchy-Matrixinversion `inv[(m + j) ^ i]` über `GF(256)` (`0x11d`).
3. 1 Hz `CFrameStatsListMsg` für hostseitige Bitraten-Anpassung.
4. 200 Hz HD-Rumble-Architektur (isolierte `"hid"`-Sitzung, IPC `206`, Verwerfen > 250 ms, Joy-Con-Split, 47-Byte-DualSense-Reports).
5. `NSLFWD01` 3-NCA-HOME-Forwarder (`nx-hbloader`, AES-XTS-Versiegelung via `splCrypto`, `ncm`/`ns`-Registrierung).
6. Applet-Fokus-Lebenszyklus und Multi-Touch-Reset bei Verlust von `AppletFocusState`.

Weitere Kernbibliotheken: [`ihslib`](https://github.com/mariotaku/ihslib) (Mariotaku), [`deko3d`](https://github.com/devkitPro/deko3d) (fincs), [`libnx`](https://github.com/switchbrew/libnx) & `switch-ffmpeg` (`NVTEGRA`) (devkitPro & averne), [`protobuf-c`](https://github.com/protobuf-c/protobuf-c), [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).

</details>
