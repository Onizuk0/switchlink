<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="120" height="120">
</p>

<h1 align="center">SwitchLink</h1>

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

# SwitchLink

**SwitchLink** ist ein hochperformanter, nativer Nintendo-Switch-Homebrew-Client (`.nro`) für **Steam Remote Play (In-Home Streaming)**, der von Grund auf um hardwarebeschleunigte **HEVC-(H.265)**-Dekodierung, direktes **Zero-Copy-`deko3d`**-GPU-Rendering, **Late Latching**, **16-Tap-Lanczos2- + AMD-FidelityFX-CAS**-Upscaling, **Cauchy-Reed-Solomon-FEC** und eine moderne Dashboard-Oberfläche im Konsolenstil herum aufgebaut ist. Mit [AnySteamLink](https://github.com/Onizuk0/anysteamlink) lassen sich auch Spiele und Anwendungen außerhalb von Steam streamen.

> **Hinweis zur Entwicklung (KI-/Vibe-Coded-Projekt):**
> SwitchLink ist ein vibe-codiertes Projekt, das iterativ mit Unterstützung von KI entwickelt, durch Profiling auf echter Nintendo-Switch-Hardware (Tegra X1) begleitet und durch eine automatisierte Host-Testsuite mit **223 strengen Unit- und Binary-Contract-Tests** abgesichert wird, die bei jedem Build ausgeführt wird.

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink Main Menu" width="860">
</p>

---

## Highlights & Leistung auf echter Hardware

Gemessen auf Serien-Hardware der Nintendo Switch (Horizon OS, Tegra X1 + BCM4356 5-GHz-Wi-Fi, Streaming von einem Host mit NVIDIA RTX 2080):

- **1080p @ 60 FPS (HEVC, 30–40 Mbps):** NVDEC-Hardware-Dekodierung in **2,4–3,7 ms**, `deko3d`-GPU-Rendering (16-Tap Lanczos2 + AMD CAS + Dithering) in **~1,3–1,4 ms**, feste **60,0 FPS** ohne einen einzigen Frameverlust.
- **720p @ 60 FPS (HEVC):** NVDEC-Hardware-Dekodierung in **0,7–1,7 ms**, feste **60,0 FPS**.
- **Supersampling-Unterstützung:** **900p / 1080p**-Supersampling im Handheld-Modus (per 16-Tap-Lanczos2 auf 720p herunterskaliert) und **1440p**-Supersampling im Docked-Modus (auf 1080p herunterskaliert; bis 60 FPS; für den Alltagsbetrieb nicht empfohlen).
- Spielekacheln behalten das ursprüngliche Seitenverhältnis der Cover von **616 × 353** bei; die Größe der PC-Kacheln bleibt unverändert.

### Streaming mit hoher Bildrate (v1.5.0)

SwitchLink unterstützt Streaming-Anfragen mit **30, 60, 90 und 120 FPS** (bis 1080p; bei 1440p sind nur 30/60 FPS möglich). Der Switch-Bildschirm arbeitet weiterhin mit 60 Hz: Eine höhere Streaming-Bildrate kann bei jeder Bildschirmaktualisierung ein neueres Bild liefern und die Latenz senken. Bei 90/120 FPS ist die Dekodierwarteschlange auf vier wartende Pakete (zwei im Modus mit niedriger Latenz) begrenzt; das zulässige Alter hängt von der Zielbildrate des Hosts ab. Der Renderer verwendet das zuletzt dekodierte Bild und zählt absichtlich übersprungene Bilder getrennt von tatsächlichen Bildverlusten.

In einem vorläufigen Test mit einer Stoppuhr auf beiden Bildschirmen, aufgenommen mit einem Google Pixel 8 in Zeitlupe (1/8 der Geschwindigkeit), ergaben sich folgende Verzögerungen gegenüber dem PC-Monitor (drei Messwerte pro Modus):

| Streaming-Modus | Mittlere Bildverzögerung |
| :--- | ---: |
| 1080p @ 60 FPS | 53,7 ms |
| 1080p @ 120 FPS | 38,7 ms |
| 720p @ 120 FPS | 40,3 ms |

Dies sind Schätzungen der zeitlichen Differenz zwischen den beiden Bildschirmen, keine Messungen der gesamten Eingabe-zu-Bild-Latenz. Die Ergebnisse hängen von Host, Netzwerk und Dekodierlast ab.

### Empfohlene Streaming-Einstellungen

- **1080p @ 60 FPS, 30–35 Mbit/s oder automatische Bitrate** sind der empfohlene Ausgangspunkt sowohl für den Handheld- als auch für den Docked-Modus.
- **90/120 FPS:** optionale Modi zur Latenzsenkung mit höheren Anforderungen an Decoder und Netzwerk. Bei Rucklern oder zunehmender Latenz die Bitrate senken oder zu 60 FPS zurückkehren. Im Test mit 1080p/120 FPS war der Stream bei 35 Mbit/s deutlich stabiler als bei höheren Bitraten.
- **Über 35 Mbit/s:** für Konsolen mit Standardtaktraten nicht empfohlen. Höhere Werte bleiben für übertaktete Konsolen verfügbar, können aber auch bei einem schnellen Netzwerk zu Bildverlusten führen.
- **1440p:** optionales Supersampling im Dock, wegen der höheren Last nicht für den Alltagsbetrieb empfohlen. Die Voreinstellung **Sehr hoch** nutzt nun in beiden Modi 1080p/60 FPS bei 35 Mbit/s; keine integrierte Voreinstellung benötigt diese anspruchsvollen Einstellungen.
- Die Einstellungen zeigen gezielte Warnhinweise, vollständige Beschreibungen und eine Zusammenfassung des aktuellen Profils in der Fußleiste. Der Netzwerktest zeigt den mittleren Ping und begrenzt die Bitrate empfohlener Profile auf 35 Mbit/s.

---

## Zentrale technische Lösungen

1. **Zero-Copy-NVDEC -> `deko3d`-Videopipeline (kein OpenGL / kein Mesa / keine CPU-Kopien):**
   - Dekodiert H.265 (HEVC) und H.264 (AVC) über `switch-ffmpeg` direkt in `AV_PIX_FMT_NVTEGRA`-Hardware-Surfaces.
   - Verhindert, dass die dynamische Frequenzskalierung des Tegra NVDEC auf 180 MHz heruntertaktet, indem `ctx->framerate = {1000, 1}` festgeschrieben wird.
   - Importiert block-lineare NVDEC-Surfaces (`DkTileSize_TwoGobs`) direkt in `deko3d` (`DkImage` Luma `R8_Unorm` + Chroma `RG8_Unorm`) – ohne CPU-Readback und ohne VIC-DMA-Kopien.
2. **3 eigene `deko3d`-GLSL-Skalierungs- und Rekonstruktionsmodi (`quad.frag`):**
   - **Bilinear:** Hardware-bilineares Sampling mit Anti-Banding-Dithering.
   - **Lanczos2:** Echte 16-Tap-Luma-Rekonstruktion mittels fensterbehaftetem Sinc ($4 \times 4$-Kernel).
   - **Lanczos2 + Sharp (AMD FidelityFX CAS):** Kombiniert 16-Tap-Lanczos2 mit kontrastadaptiver Schärfung (dynamische Anhebung mittelkontrastiger Texturen bei gleichzeitigem Schutz kontrastreicher Texte und Kanten vor Ringing) sowie **dreieckigem (TPDF) Dithering**, um 8-Bit-Farbbanding in dunklen Verläufen zu beseitigen.
3. **VSync Late Latching & vollständiges Eingabe-Polling mit 125–200 Hz:**
   - Statt direkt nach VSync zu rendern und Frames rund 15 ms untätig in der Swapchain-Warteschlange liegen zu lassen, wartet Core 0 unmittelbar vor dem Absenden des 1,4 ms langen `deko3d`-GPU-Passes bis zu **10 ms** an einer Condition Variable auf den frischesten NVDEC-Frame – das spart **7–12 ms** der Motion-to-Photon-Latenz ein.
   - Während des Late-Latching-Fensters pollt SwitchLink Tasten, analoge Sticks und die **6-Achsen-IMU (Gyroskop + Beschleunigungssensor)** mit **125–200 Hz** und halbiert damit die Eingabelatenz der Steuerung.
4. **Strikte 3-Core-Thread-Affinität unter Horizon OS (`svcSetThreadCoreMask`):**
   - **Core 0:** Haupt-UI-Schleife, Übermittlung der `deko3d`-Command-Buffer, VSync Late Latching, Controller-/IMU-/Touch-Polling mit 125–200 Hz und prozedurales UI-Audio.
   - **Core 1:** `IHSVideo`-Paket-Reassemblierung, Cauchy-Reed-Solomon-FEC-Recovery, `VideoDecoder` (NVDEC-Worker) und der Worker für den 20-Sekunden-Netzwerk-Benchmark.
   - **Core 2:** `IHSSession`-UDP-Socket-I/O (`SO_RCVBUF = 1 MB`), Opus-48-kHz-Stereo-Audiodekodierung und ein dedizierter **200-Hz-(5-ms-)HD-Rumble-Worker**.
5. **Cauchy-Reed-Solomon-FEC (`type = 11`) & nativer 20-Sekunden-Netzwerk-Benchmark:**
   - Ein vollständiger Cauchy-Matrix-Decoder über `GF(256)` (Polynom `0x11d`) rekonstruiert verlorene UDP-Video-Shards im laufenden Betrieb, ohne auf eine Netzwerk-Retransmission zu warten.
   - Der integrierte native 20-Sekunden-Steam-`NetworkTest` fährt die Host-Bitrate bis an die physische Obergrenze des Switch-Wi-Fi-Chips (~48–61 Mbps) hoch, tastet RTT/Jitter strikt in Phasen ohne Bufferbloat ab und empfiehlt automatisch optimale **Handheld**- und **Docked**-Profile.
   - Meldet Echtzeit-Frame-Telemetrie (`DecodeBegin/End`, `UploadBegin/End`, `Displayed/Dropped`) via `CFrameStatsListMsg`, sodass sich der **Auto Bitrate**-Modus von Steam dynamisch anpasst.
6. **Prozeduraler PolyBLEP-UI-Synthesizer & Single-Stream-Übergabe an `audout`:**
   - Synthetisiert beim Start 9 Stereo-UI-Soundeffekte mit 48 kHz in reinem C++ unter Verwendung von PolyBLEP-Oszillatoren, Biquad-Tiefpassfiltern, exponentiellen Hüllkurven und sanftem `tanh`-Limiting; externe `.wav`/`.ogg`-Dateien sind nicht erforderlich.
   - Setzt das UI-Audiogerät vor dem Einstieg in einen Stream automatisch aus und nimmt es beim Beenden wieder in Betrieb, wodurch Single-Stream-Konflikte von `audout` unter Horizon OS mit dem 20 ms (960 Samples) langen Opus-Spielaudio vermieden werden.
7. **1-Klick-Installer für den Switch-HOME-Menü-Forwarder:**
   - Das Drücken von `[-]` im Hauptbildschirm erzeugt ein `NSLFWD01`-3-NCA-Paket (`0x010053574c4b2000`), versiegelt die NCA-Header auf dem Gerät mit den Konsolenschlüsseln via `splCrypto` und registriert die Verknüpfung direkt im Nintendo-Switch-HOME-Menü via `ncm` und `ns`.

<p align="center">
  <img src="docs/images/settings_handled_page.jpg" alt="SwitchLink Handheld Settings" width="860">
</p>

---

## Vergleich: SwitchLink vs. nsteamlink vs. Moonlight-NX

| Funktion | **SwitchLink** | **nsteamlink** | **Moonlight-NX** |
| :--- | :--- | :--- | :--- |
| **Streaming-Protokoll** | **Natives Steam Remote Play** (keine zusätzliche Host-Software) | **Natives Steam Remote Play** (keine zusätzliche Host-Software) | **GameStream / Sunshine** (erfordert die Installation von Sunshine/Apollo auf dem PC) |
| **Spiele außerhalb von Steam** | **Ja, mit [AnySteamLink](https://github.com/Onizuk0/anysteamlink)** | Keine integrierte Unterstützung | Ja, mit Sunshine/Apollo |
| **Host-Kompatibilität** | Steam und **AnySteamLink** für Spiele und Apps außerhalb von Steam | Steam | Sunshine/Apollo |
| **Kopplung verwalten** | Gekoppelten PC vergessen und per PIN erneut koppeln; Verbindungs-PIN des Hosts (4–8 Ziffern) bei Bedarf eingeben | Versionsabhängig | Kopplung wird in Sunshine/Apollo verwaltet |
| **Video-Codecs** | **HEVC (H.265)** & **H.264 (AVC)** via Tegra NVDEC | nur H.264 (AVC) | HEVC (H.265) & H.264 (AVC) via Tegra NVDEC |
| **GPU-Renderer** | **Direktes Zero-Copy-`deko3d`** (`AV_PIX_FMT_NVTEGRA`) | Zero-Copy-`deko3d` | OpenGL / `deko3d` (branch-abhängig) |
| **Upscaling-/Downsampling-Shader** | **3 Modi:** Bilinear, **16-Tap Lanczos2**, **Lanczos2 + AMD CAS + TPDF-Dithering** | nur Bilinear | Bilinear |
| **Supersampling-Auflösungen** | **720p, 900p, 1080p, 1440p** | 720p, 1080p | 720p, 1080p, 1440p |
| **Getrennte Handheld-/Docked-Profile** | **Ja** (automatischer Wechsel beim Docken/Undocken, je 5 Presets) | Nein (ein globales Profil) | Nein (ein aktives Profil) |
| **VSync Late Latching & 125–200-Hz-Eingabe** | **Ja** (bis zu 10 ms Late Latching + 125–200 Hz IMU/Buttons) | Standard-60-Hz-Frame-Loop | Standard-Frame-Pacing |
| **Live-Seitenmenü im Stream (`L+R++`)** | **Ja** (Live-Filterwechsel, Overlay, Audiopuffer, 125-Hz-Eingabe, Spiel beenden) | Nein | nur Overlay-Statistiken |
| **20-s-visueller Netzwerk-Benchmark** | **Ja** (Live-Spektrumdiagramm + automatische Handheld-/Docked-Empfehlungen) | einfacher Netzwerktest | kein integrierter visueller Benchmark |
| **1-Klick-HOME-Menü-Verknüpfung (`[-]`)** | **Ja** (On-Device-Installer mit `splCrypto` + `ncm`/`ns`) | Ja | erfordert ein externes NSP-Forwarder-Tool |
| **1-Klick-PC-GUI-Installer** | **Ja** (portables `.AppImage`, `.exe`, `.app` mit DBI-MTP-Unterstützung) | Nein | Nein |

---

## Credits & aus anderen Projekten übernommene Inhalte

SwitchLink steht auf den Schultern der Nintendo-Switch-Homebrew-Community und der Open-Source-Reverse-Engineering-Bemühungen:

### Was aus [`nsteamlink`](https://github.com/kxn/nsteamlink) übernommen und angepasst wurde
SwitchLink wurde zwar von Grund auf mit einer neuen C++20/deko3d-Architektur, HEVC-Pipeline, eigenen Shadern und UI geschrieben, doch mehrere kritische Protokoll- und Systemintegrationslösungen wurden direkt aus **`nsteamlink`** und dessen Reverse-Engineering-Dokumentation zum Protokoll (`STEAMLINK_PROTOCOL_RE.md`) studiert und übernommen:
1. **Spezifikation des nativen Steam-`NetworkTest`-Protokolls:** Handshake mit `network_test = true`, `AuthenticationRequest` ohne `steamid`, Start mit $3\times$ `KeepAlive` + `Heartbeat`, `StartNetworkTest` (`frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`), Behandlung des `SetTargetBitrate`-Ramp-ups, Empfang der Testpakete auf Kanal 3 und Meldung von `CFrameStatsListMsg` auf Kanal 2.
2. **`UnreliableFEC`-(`type = 11`)-Wire-Format & Cauchy-RS-Mathematik:** Das 8-Byte-FEC-Header-Layout (`L`, `S`, `m`) und die Cauchy-Matrix-Inversion `inv[(m + j) ^ i]` über `GF(256)` mit dem primitiven Polynom `0x11d`.
3. **1-Hz-`CFrameStatsListMsg`-Telemetrie:** Meldung der Videoframe-Phasen zur Steuerung der hostseitigen automatischen Bitratenanpassung von Steam.
4. **200-Hz-HD-Rumble-Architektur:** Nutzung einer isolierten `"hid"`-Service-Session mit dem IPC-Befehl `206`, Verwerfen veralteter Vibrationsframes, die älter als `250 ms` sind, Aufteilung der niedrigen und hohen Frequenzen auf die paarweisen Joy-Cons und Parsen der 47-Byte-Rumble-Reports des Sony DualSense.
5. **On-Device-Installer für die HOME-Menü-Verknüpfung:** Die Struktur der `NSLFWD01`-Klartext-3-NCA-Vorlage (aufgebaut um `nx-hbloader`), das Versiegeln der AES-XTS-Header zur Laufzeit via `splCrypto` und die Registrierung via `ncm` und `ns` (IPC `16`).
6. **Applet-Fokus-Lebenszyklus & Multi-Touch:** Zurücksetzen von Controller-Buttons, Sticks, Rumble-Motoren und aktiven Touch-Punkten beim Fokusverlust (`AppletFocusState`) durch Drücken der `HOME`-Taste der Switch.

### Weitere zentrale Bibliotheken & Tools
- **[`ihslib`](https://github.com/mariotaku/ihslib) von Mariotaku:** Grundlegende C-Bibliothek für Steam In-Home Streaming (in SwitchLink stark erweitert um FEC `type = 11`, `NetworkTest`, direkten IP-Discovery-Ping, `CQuitRequest` und 6-Achsen-IMU/HD-Rumble der Switch).
- **[`deko3d`](https://github.com/devkitPro/deko3d) von fincs:** Low-Level-Grafik-API für die Maxwell-GPU der Nintendo Switch.
- **[`libnx`](https://github.com/switchbrew/libnx) & `switch-ffmpeg` (`NVTEGRA`) von devkitPro & averne:** Horizon-OS-Systembibliotheken und hardwarebeschleunigte NVDEC-Dekodierung.
- **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c) & [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).**

---

## Installationsanleitung

<p align="center">
  <img src="docs/images/connecting_to_pc.jpg" alt="Connecting to PC" width="860">
</p>

### Methode 1: Portabler 1-Klick-PC-GUI-Installer (empfohlen für Linux & Windows)

Der portable Installer für das jeweilige Betriebssystem steht auf der [**Releases**](../../releases)-Seite zum Download bereit:
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` (echtes Type-2-AppImage mit gebündeltem `SDL2` & `libmtp` — läuft unter GNOME, KDE, Hyprland, Cosmic, XFCE usw. ohne zusätzliche Pakete)
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` (native eigenständige Win32/WPD-Binary — kein PowerShell, kein `.NET`, keine Administratorrechte erforderlich)
- **macOS:** `SwitchLink-Installer-macOS.app` *(Universal Binary; **Hinweis:** dieser Installer wurde nicht auf echter macOS-Hardware getestet, und macOS bietet keine native MTP-Unterstützung — **Methode 2 (manuelle `.nro`-Installation)** ist unter macOS dringend zu bevorzugen)*

> **Getestete & verifizierte Installer-Plattformen:**
> Windows 10 22H2 · Windows 11 26H2 · Debian 13 · CachyOS 261122 · Fedora 45

**Schritte:**
1. **Installer starten:**
   - **Linux:** `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage` ausführen (mit kleinem `+x`, **ohne `sudo`**) und per Doppelklick oder `./SwitchLink-Installer-Linux-x86_64.AppImage` starten.
   - **Windows:** Einfach `SwitchLink-Installer-Windows-x64.exe` doppelklicken (Administratorrechte sind nicht erforderlich).
   - **macOS:** Stattdessen wird die manuelle Installation (**Methode 2**) empfohlen. Wenn die `.app` dennoch ausprobiert werden soll, Rechtsklick -> **Öffnen** (oder `xattr -cr SwitchLink-Installer-macOS.app` ausführen) und die Switch-SD-Karte über Hekate USB Mass Storage oder einen SD-Kartenleser einbinden.
2. Im Installer-Fenster die gewünschte Sprache auswählen und auf **Next** klicken.
3. Die Nintendo Switch über ein USB-Kabel mit dem PC verbinden, auf der Switch **hbmenu** öffnen (auch der Album-/Applet-Modus funktioniert), **DBI** starten und **`Run MTP responder`** auswählen (alternativ die SD-Karte über Hekate USB Mass Storage oder einen SD-Kartenleser einbinden).
4. Sobald die grüne Anzeige **Nintendo Switch detected!** bestätigt, auf **Install** klicken – der Installer erstellt automatisch `SD:/switch/switchlink/switchlink.nro`.
5. **SwitchLink** auf der Konsole starten und im Hauptbildschirm **`[-]`** drücken, um das **SwitchLink**-Icon direkt zum Nintendo-Switch-HOME-Menü hinzuzufügen!

---

### Methode 2: Manuelle `.nro`-Installation

1. `switchlink.nro` von der [**Releases**](../../releases)-Seite herunterladen.
2. `switchlink.nro` auf die SD-Karte der Nintendo Switch kopieren nach:
   ```text
   sdmc:/switch/switchlink/switchlink.nro
   ```
3. Auf der Nintendo Switch **`[R]`** gedrückt halten, während ein beliebiges installiertes Spiel gestartet wird, um das **Homebrew Menu** im Full-Memory-Modus (Title Override) zu öffnen, und **SwitchLink** starten.
4. *(Optional)* Im SwitchLink-Hauptbildschirm **`[-]`** drücken, um eine native Verknüpfung direkt im Switch-HOME-Menü zu installieren.

---

### Methode 3: Aus dem Quellcode bauen

#### Voraussetzungen
**devkitPro** (`devkitA64`) mit den folgenden Switch-Paketen installieren, dazu die Host-Build-Tools (`cmake`, `ninja`, `gcc`, `g++`, `go`, `imagemagick`, `squashfs-tools`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`):
```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-mbedtls switch-libopus switch-zlib
```

#### Build-Befehl
```bash
git clone --recurse-submodules https://github.com/ixenet/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

Während `cmake --build build-switch` führt CMake automatisch folgende Schritte aus:
1. Erzeugt RomFS-`.rgba`-Assets und das Switch-konforme `icon_256.jpg` aus `assets/`.
2. Kompiliert die GLSL-Shader (`quad.vert`, `quad.frag`) via `uam` und baut **`build-switch/switchlink.nro`**.
3. Kompiliert und startet die **automatisierte Host-Verifikationssuite mit 223 Tests** (`tests/run_tests.sh`).
4. Packt die portablen Installer für Linux, Windows und macOS samt dem frisch gebauten, eingebetteten `switchlink.nro` in **`dist/`**.

---

## Steuerung & In-Stream-Hotkeys

- **`[L] + [R] + [-]` (während des Streams):** Öffnet / schließt das **Steam Big Picture Overlay** auf dem Host-PC.
- **`[L] + [R] + [+]` (während des Streams):** Öffnet das **SwitchLink-Seitenmenü im Stream** (Performance-Overlay umschalten, Skalierungsfilter zwischen Bilinear / Lanczos2 / Lanczos2 + Sharp wechseln, 60 ms / 125 ms Audiopuffer umschalten, 125-Hz-Eingabe-Polling umschalten, Touchscreen umschalten, das laufende PC-Spiel beenden oder die Verbindung trennen).
- **`[-]` (im SwitchLink-Hauptbildschirm):** Installiert / aktualisiert die SwitchLink-Verknüpfung im Nintendo-Switch-HOME-Menü.

---

## Bekannte Probleme & Lösungen

1. **Spiele-Launcher von Drittanbietern (z. B. GTA V / Rockstar Launcher), Steam-Seiten-Overlay (`[L] + [R] + [-]`) und Desktop-Modus auf Linux-Hosts:**
   - **Symptom:** Auf Linux-Hosts zeigen über externe Launcher gestartete Spiele (etwa *GTA V Enhanced Edition* über den Rockstar Games Launcher, die EA App oder Ubisoft Connect) möglicherweise kein Video auf der Switch an, selbst nachdem sich das Spielfenster geöffnet hat (`Unable to capture video: k_ECaptureFailedReasonPipewireRequired` in Steams `streaming_log.txt`). Ebenso kann das Drücken von `[L] + [R] + [-]` das Quick-Access-Seitenmenü von Steam Big Picture nicht anzeigen, und eine Verbindung im Startmodus **Desktop** startet den Videostream unter Umständen nicht.
   - **Ursache:** Direkt gestartete Steam-Spiele nutzen die Game-Overlay-Hooks von Vulkan/OpenGL (`GameOverlay_MovieStream`), die ohne Desktop-Capture funktionieren. Als Kindprozesse von Drittanbieter-Launchern erzeugte Spiele, das zusammengesetzte Steam-Seiten-Overlay und der Desktop-Modus hängen dagegen alle an der Desktop- und Fenster-Capture-Pipeline von Steam (`Desktop_MovieStream`), die unter modernen Linux-/Wayland-Sitzungen PipeWire voraussetzt.
   - **Lösung:** Steam auf dem Linux-PC mit dem Flag `-pipewire` starten:
     ```bash
     steam -pipewire
     ```
     Im Dialog des systemweiten Screen-Cast-Portals den Monitor auswählen, **Remember / Restore on future sessions** aktivieren und auf **Share** klicken. Damit funktionieren Spiele aus Drittanbieter-Launchern, das Steam-Seiten-Overlay über `[L] + [R] + [-]` und der Desktop-Modus sofort.

2. **Gyroskop (6-Achsen-IMU) reagiert in PC-Spielen standardmäßig nicht:**
   - **Symptom:** Obwohl SwitchLink vollständige 6-Achsen-Gyroskop- und Beschleunigungssensor-Reports als nativer **Nintendo Switch Pro Controller (`0x057e:0x2009`)** streamt, reagieren die meisten PC-Spiele out of the box nicht auf das Neigen der Konsole.
   - **Ursache:** Standardmäßig emuliert **Steam Input** auf dem Host-PC für PC-Spiele einen Standard-**Xbox 360 Controller (XInput)**. Da die Spezifikation des Xbox-360-Controllers keine Gyroskop-Achsen kennt, lässt Steam den Sensor deaktiviert (`COMMAND_SET_SENSOR_ENABLED=0`), sofern kein Gyro-Mapping im Steam-Input-Profil des Spiels aktiviert ist.
   - **Lösung:** In Steam auf dem PC **Controller Settings** für das Spiel öffnen -> **Gyro / Gyro Behavior** und das Gyroskop auf **As Mouse (Gyro to Mouse)** oder **As Joystick** setzen. Sobald es in Steam Input auf Maus oder Joystick gemappt ist, aktiviert Steam sofort den Sensorstream (`COMMAND_SET_SENSOR_ENABLED=1`) und übersetzt die Konsolenbewegung in flüssiges Zielen.
