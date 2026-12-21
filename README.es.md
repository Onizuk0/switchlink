<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="120" height="120">
</p>

<h1 align="center">SwitchLink</h1>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="README.ru.md">Русский</a> ·
  <b>Español</b> ·
  <a href="README.de.md">Deutsch</a> ·
  <a href="README.pt.md">Português</a> ·
  <a href="README.cn.md">中文 (简体)</a> ·
  <a href="README.jp.md">日本語</a> ·
  <a href="README.kr.md">한국어</a>
</p>

# SwitchLink

**SwitchLink** es un cliente homebrew nativo de alto rendimiento para Nintendo Switch (`.nro`) para **Steam Remote Play (In-Home Streaming)**, construido desde cero en torno a la decodificación **HEVC (H.265)** acelerada por hardware, el renderizado GPU **directo de copia cero con `deko3d`**, **Late Latching**, el escalado **Lanczos2 de 16 taps + AMD FidelityFX CAS**, **FEC Cauchy Reed-Solomon** y una moderna interfaz de panel con calidad de consola. Con [AnySteamLink](https://github.com/Onizuk0/anysteamlink), también puede transmitir juegos y aplicaciones que no están en Steam.

> **Nota sobre el desarrollo (proyecto con IA / Vibe-Coded):**
> SwitchLink es un proyecto vibe-coded, desarrollado de forma iterativa con la ayuda de IA, combinado con la elaboración de perfiles en hardware real de la Nintendo Switch (Tegra X1) y respaldado por una suite automatizada de pruebas en el host de **223 pruebas unitarias y de contrato binario** estrictas que se ejecutan en cada compilación.

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink Main Menu" width="860">
</p>

---

## Aspectos destacados y rendimiento en hardware real

Medido en hardware comercial de Nintendo Switch (Horizon OS, Tegra X1 + Wi-Fi BCM4356 de 5 GHz, con streaming desde un host NVIDIA RTX 2080):

- **1080p @ 60 FPS (HEVC, 30–40 Mbps):** decodificación por hardware NVDEC en **2.4–3.7 ms**, renderizado GPU `deko3d` (Lanczos2 de 16 taps + AMD CAS + dithering) en **~1.3–1.4 ms**, **60.0 FPS** estables y sin pérdida de fotogramas.
- **720p @ 60 FPS (HEVC):** decodificación por hardware NVDEC en **0.7–1.7 ms**, **60.0 FPS** estables.
- **Compatibilidad con supersampling:** supersampling **900p / 1080p** en modo portátil (reducido a 720p mediante Lanczos2 de 16 taps) y **1440p** en modo acoplado (reducido a 1080p; hasta 60 FPS; no se recomienda para el uso habitual).
- Las tarjetas de juegos conservan la relación de aspecto original de las portadas de **616 × 353**; las tarjetas de ordenadores mantienen su tamaño.

### Streaming a alta frecuencia de cuadros (v1.5.0)

SwitchLink admite solicitudes de streaming de **30, 60, 90 y 120 FPS** (hasta 1080p; 1440p se limita a 30/60 FPS). La pantalla de Switch sigue funcionando a 60 Hz: una frecuencia de streaming mayor puede proporcionar un cuadro más reciente en cada actualización y reducir la latencia. A 90/120 FPS, la cola de decodificación se limita a cuatro paquetes en espera (dos en el modo de baja latencia), con un límite de antigüedad que depende de la frecuencia objetivo del host. El renderizador utiliza el último cuadro decodificado y contabiliza los cuadros omitidos intencionalmente por separado de las pérdidas reales.

En una prueba preliminar con dos pantallas mostrando un cronómetro, grabadas con un Google Pixel 8 a cámara lenta (1/8 de velocidad), se observaron los siguientes retrasos de imagen respecto al monitor del PC (tres mediciones por modo):

| Modo de streaming | Retraso medio de imagen |
| :--- | ---: |
| 1080p @ 60 FPS | 53,7 ms |
| 1080p @ 120 FPS | 38,7 ms |
| 720p @ 120 FPS | 40,3 ms |

Son estimaciones de la diferencia entre las dos pantallas, no de la latencia total desde la entrada hasta la imagen. Los resultados dependen del host, de la red y de la carga de decodificación.

### Ajustes de streaming recomendados

- **1080p @ 60 FPS, 30–35 Mbps o bitrate automático** es el punto de partida recomendado tanto en modo portátil como en modo dock.
- **90/120 FPS:** modos opcionales para reducir la latencia, con mayores exigencias de decodificación y red. Si hay tirones o aumenta la latencia, reduce el bitrate o vuelve a 60 FPS. En las pruebas a 1080p/120 FPS, la estabilidad a 35 Mbps fue considerablemente mejor que con bitrates superiores.
- **Más de 35 Mbps:** no se recomienda con las frecuencias de fábrica; los valores superiores siguen disponibles para consolas con overclock, pero pueden provocar pérdidas de cuadros incluso con una red rápida.
- **1440p:** supersampling opcional en el dock, no recomendado para el uso habitual por su mayor carga. El perfil **Muy alto** ahora utiliza 1080p/60 FPS a 35 Mbps en ambos modos; ningún perfil predefinido requiere estos ajustes exigentes.
- Los ajustes muestran advertencias específicas, descripciones completas y un resumen del perfil actual en el pie de pantalla. La prueba de red muestra el ping medio y limita a 35 Mbps el bitrate de los perfiles recomendados.

---

## Soluciones de ingeniería clave

1. **Pipeline de vídeo NVDEC -> `deko3d` de copia cero (sin OpenGL / sin Mesa / sin copias por CPU):**
   - Decodifica H.265 (HEVC) y H.264 (AVC) directamente en superficies de hardware `AV_PIX_FMT_NVTEGRA` mediante `switch-ffmpeg`.
   - Evita que el escalado dinámico de frecuencia del NVDEC de Tegra baje hasta 180 MHz fijando `ctx->framerate = {1000, 1}`.
   - Importa las superficies block-linear de NVDEC (`DkTileSize_TwoGobs`) directamente en `deko3d` (`DkImage` luma `R8_Unorm` + croma `RG8_Unorm`) sin lectura de retorno por CPU ni copias DMA del VIC.
2. **3 modos personalizados de escalado y reconstrucción GLSL de `deko3d` (`quad.frag`):**
   - **Bilinear:** muestreo bilineal por hardware con dithering antibanding.
   - **Lanczos2:** reconstrucción de luma real mediante sinc con ventana de 16 taps (kernel $4 \times 4$).
   - **Lanczos2 + Sharp (AMD FidelityFX CAS):** combina Lanczos2 de 16 taps con nitidez adaptativa al contraste (realza dinámicamente las texturas de contraste medio mientras protege el texto y los bordes de alto contraste frente al ringing) más **dithering triangular (TPDF)** para eliminar el banding de color de 8 bits en los degradados oscuros.
3. **Late Latching de VSync y sondeo completo de entrada a 125–200 Hz:**
   - En lugar de renderizar inmediatamente después de VSync y dejar los fotogramas inactivos en la cola de la swapchain durante ~15 ms, el Core 0 espera hasta **10 ms** en una variable de condición el fotograma NVDEC más reciente justo antes de enviar la pasada GPU de `deko3d` de 1.4 ms, lo que recorta **7–12 ms** la latencia de movimiento a fotón.
   - Durante la ventana de Late Latching, SwitchLink sondea los botones, los sticks analógicos y la **IMU de 6 ejes (giroscopio + acelerómetro)** a **125–200 Hz**, reduciendo a la mitad la latencia de entrada del mando.
4. **Afinidad estricta de hilos de 3 núcleos en Horizon OS (`svcSetThreadCoreMask`):**
   - **Core 0:** bucle principal de la interfaz, envío de command buffers de `deko3d`, Late Latching de VSync, sondeo de mando/IMU/táctil a 125–200 Hz y audio procedural de la interfaz.
   - **Core 1:** reensamblado de paquetes `IHSVideo`, recuperación FEC Cauchy Reed-Solomon, `VideoDecoder` (worker de NVDEC) y el worker de Network Benchmark de 20 segundos.
   - **Core 2:** E/S del socket UDP de `IHSSession` (`SO_RCVBUF = 1 MB`), decodificación de audio Opus estéreo a 48 kHz y un **worker dedicado de HD Rumble a 200 Hz (5 ms)**.
5. **FEC Cauchy Reed-Solomon (`type = 11`) y Network Benchmark nativo de 20 segundos:**
   - El decodificador completo de matriz Cauchy de `GF(256)` (polinomio `0x11d`) recupera sobre la marcha los fragmentos de vídeo UDP perdidos sin esperar a una retransmisión de red.
   - El `NetworkTest` nativo de Steam integrado de 20 segundos eleva el bitrate del host hasta el límite físico del chip Wi-Fi de la Switch (~48–61 Mbps), muestrea RTT/jitter estrictamente durante las fases sin bufferbloat y recomienda automáticamente los perfiles óptimos **Handheld** y **Docked**.
   - Informa telemetría de fotogramas en tiempo real (`DecodeBegin/End`, `UploadBegin/End`, `Displayed/Dropped`) mediante `CFrameStatsListMsg` para que el modo **Auto Bitrate** de Steam se adapte dinámicamente.
6. **Sintetizador de interfaz PolyBLEP procedural y cesión de `audout` de un solo flujo:**
   - Sintetiza 9 efectos de sonido de interfaz estéreo a 48 kHz en C++ puro al iniciar, usando osciladores PolyBLEP, filtros biquad paso bajo, envolventes exponenciales y limitación suave con `tanh`; no se necesita ningún archivo `.wav`/`.ogg` externo.
   - Suspende automáticamente el dispositivo de audio de la interfaz antes de entrar en un stream y lo reanuda al salir, evitando los conflictos de flujo único de `audout` de Horizon OS con el audio de juego Opus de 20 ms (960 muestras).
7. **Instalador de forwarder para el menú HOME de Switch en 1 clic:**
   - Al pulsar `[-]` en la pantalla principal se materializa un paquete de 3 NCA `NSLFWD01` (`0x010053574c4b2000`), se sellan las cabeceras NCA en el dispositivo usando las claves de la consola mediante `splCrypto` y se registra el acceso directo directamente en el menú HOME de la Nintendo Switch mediante `ncm` y `ns`.

<p align="center">
  <img src="docs/images/settings_handled_page.jpg" alt="SwitchLink Handheld Settings" width="860">
</p>

---

## Comparación: SwitchLink vs. nsteamlink vs. Moonlight-NX

| Función | **SwitchLink** | **nsteamlink** | **Moonlight-NX** |
| :--- | :--- | :--- | :--- |
| **Protocolo de streaming** | **Steam Remote Play nativo** (sin software adicional en el host) | **Steam Remote Play nativo** (sin software adicional en el host) | **GameStream / Sunshine** (requiere instalar Sunshine/Apollo en el PC) |
| **Juegos que no son de Steam** | **Sí, mediante [AnySteamLink](https://github.com/Onizuk0/anysteamlink)** | Sin soporte integrado | Sí, mediante Sunshine/Apollo |
| **Compatibilidad del host** | Steam y **AnySteamLink** para juegos y aplicaciones ajenos a Steam | Steam | Sunshine/Apollo |
| **Gestión del emparejamiento** | Permite olvidar un PC emparejado y volver a vincularlo con un PIN; introduce el PIN de conexión del host (4-8 dígitos) cuando lo pida | Depende de la versión | Se gestiona en Sunshine/Apollo |
| **Códecs de vídeo** | **HEVC (H.265)** y **H.264 (AVC)** mediante NVDEC de Tegra | Solo H.264 (AVC) | HEVC (H.265) y H.264 (AVC) mediante NVDEC de Tegra |
| **Renderizador GPU** | **`deko3d` directo de copia cero** (`AV_PIX_FMT_NVTEGRA`) | `deko3d` de copia cero | OpenGL / `deko3d` (según la rama) |
| **Shaders de escalado / reducción** | **3 modos:** Bilinear, **Lanczos2 de 16 taps**, **Lanczos2 + AMD CAS + dithering TPDF** | Solo Bilinear | Bilinear |
| **Resoluciones de supersampling** | **720p, 900p, 1080p, 1440p** | 720p, 1080p | 720p, 1080p, 1440p |
| **Perfiles separados Handheld / Docked** | **Sí** (cambio automático al acoplar o desacoplar, con 5 preajustes cada uno) | No (perfil global único) | No (perfil activo único) |
| **Late Latching de VSync y entrada a 125–200 Hz** | **Sí** (hasta 10 ms de Late Latching + IMU/botones a 125–200 Hz) | Bucle de fotogramas estándar a 60 Hz | Ritmo de fotogramas estándar |
| **Menú lateral en vivo durante el stream (`L+R++`)** | **Sí** (cambio de filtro en vivo, overlay, búfer de audio, entrada a 125 Hz, salir del juego) | No | Solo estadísticas en overlay |
| **Network Benchmark visual de 20 s** | **Sí** (gráfico de espectro en vivo + recomendaciones automáticas Handheld/Docked) | Prueba de red básica | Sin benchmark visual integrado |
| **Acceso directo al menú HOME en 1 clic (`[-]`)** | **Sí** (instalador en el dispositivo con `splCrypto` + `ncm`/`ns`) | Sí | Requiere una herramienta externa de forwarder NSP |
| **Instalador GUI de PC en 1 clic** | **Sí** (`.AppImage`, `.exe`, `.app` portátiles con soporte DBI MTP) | No | No |

---

## Créditos y qué se tomó de otros proyectos

SwitchLink se apoya sobre los hombros de la comunidad homebrew de Nintendo Switch y de los esfuerzos de ingeniería inversa de código abierto:

### Qué se tomó y adaptó de [`nsteamlink`](https://github.com/kxn/nsteamlink)
Aunque SwitchLink se escribió desde cero con una nueva arquitectura C++20/deko3d, un pipeline HEVC, shaders personalizados y una interfaz propia, varias soluciones críticas de protocolo e integración con el sistema se estudiaron y adaptaron directamente de **`nsteamlink`** y de su documentación de ingeniería inversa del protocolo (`STEAMLINK_PROTOCOL_RE.md`):
1. **Especificación del protocolo `NetworkTest` nativo de Steam:** handshake con `network_test = true`, `AuthenticationRequest` sin `steamid`, arranque con $3\times$ `KeepAlive` + `Heartbeat`, `StartNetworkTest` (`frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`), gestión del aumento progresivo de `SetTargetBitrate`, recepción de los paquetes de prueba en el canal 3 e informe de `CFrameStatsListMsg` en el canal 2.
2. **Formato en el cable de `UnreliableFEC` (`type = 11`) y matemática Cauchy RS:** la estructura de la cabecera FEC de 8 bytes (`L`, `S`, `m`) y la inversión de la matriz Cauchy `inv[(m + j) ^ i]` sobre `GF(256)` con polinomio primitivo `0x11d`.
3. **Telemetría `CFrameStatsListMsg` a 1 Hz:** informe de las etapas de los fotogramas de vídeo para impulsar la adaptación automática de bitrate en el lado del host de Steam.
4. **Arquitectura de HD Rumble a 200 Hz:** uso de una sesión aislada del servicio `"hid"` con el comando IPC `206`, descarte de los fotogramas de vibración obsoletos de más de `250 ms`, división de las frecuencias bajas y altas entre los Joy-Con emparejados y análisis de los informes de rumble de 47 bytes del Sony DualSense.
5. **Instalador en el dispositivo del acceso directo al menú HOME:** la estructura de plantilla de 3 NCA en texto plano `NSLFWD01` (construida en torno a `nx-hbloader`), el sellado de cabeceras en tiempo de ejecución con AES-XTS mediante `splCrypto` y el registro mediante `ncm` y `ns` (IPC `16`).
6. **Ciclo de vida del foco de applet y multitáctil:** reinicio de los botones del mando, sticks, motores de rumble y puntos táctiles activos al perder el foco (`AppletFocusState`) al pulsar el botón `HOME` de la Switch.

### Otras bibliotecas y herramientas fundamentales
- **[`ihslib`](https://github.com/mariotaku/ihslib) de Mariotaku:** biblioteca C fundamental para Steam In-Home Streaming (ampliamente extendida en SwitchLink con FEC `type = 11`, `NetworkTest`, ping de descubrimiento de IP directo, `CQuitRequest` e IMU de 6 ejes/HD Rumble de Switch).
- **[`deko3d`](https://github.com/devkitPro/deko3d) de fincs:** API de gráficos GPU Maxwell de bajo nivel para Nintendo Switch.
- **[`libnx`](https://github.com/switchbrew/libnx) y `switch-ffmpeg` (`NVTEGRA`) de devkitPro y averne:** bibliotecas del sistema Horizon OS y decodificación NVDEC acelerada por hardware.
- **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c) y [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).**

---

## Guía de instalación

<p align="center">
  <img src="docs/images/connecting_to_pc.jpg" alt="Connecting to PC" width="860">
</p>

### Método 1: instalador GUI portátil de PC en 1 clic (recomendado para Linux y Windows)

Descarga el instalador portátil para tu sistema operativo desde la página de [**Releases**](../../releases):
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` (AppImage Type 2 real con `SDL2` y `libmtp` incluidos — funciona en GNOME, KDE, Hyprland, Cosmic, XFCE, etc. sin necesidad de paquetes adicionales)
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` (binario nativo Win32/WPD independiente — sin PowerShell, sin `.NET`, sin necesidad de derechos de administrador)
- **macOS:** `SwitchLink-Installer-macOS.app` *(Universal Binary; **nota:** este instalador no se ha probado en hardware macOS real, y macOS carece de soporte MTP nativo — en macOS se recomienda encarecidamente el **Método 2 (instalación manual del `.nro`)**)*

> **Plataformas de instalador probadas y verificadas:**
> Windows 10 22H2 · Windows 11 26H2 · Debian 13 · CachyOS 261122 · Fedora 45

**Pasos:**
1. **Iniciar el instalador:**
   - **Linux:** ejecuta `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage` (con `+x` en minúsculas, **sin `sudo`**) y lánzalo haciendo doble clic o con `./SwitchLink-Installer-Linux-x86_64.AppImage`.
   - **Windows:** simplemente haz doble clic en `SwitchLink-Installer-Windows-x64.exe` (no se requieren privilegios de administrador).
   - **macOS:** se recomienda la instalación manual (**Método 2**). Si aún así quieres probar el `.app`, haz clic derecho -> **Abrir** (o ejecuta `xattr -cr SwitchLink-Installer-macOS.app`) y monta tu tarjeta SD de la Switch mediante Hekate USB Mass Storage o un lector de tarjetas SD.
2. Selecciona tu idioma preferido en la ventana del instalador y haz clic en **Next**.
3. Conecta tu Nintendo Switch al PC mediante un cable USB, abre **hbmenu** en la Switch (incluso el modo Álbum / Applet funciona), lanza **DBI** y selecciona **`Run MTP responder`** (o monta tu tarjeta SD mediante Hekate USB Mass Storage o un lector de tarjetas SD).
4. Cuando el indicador verde confirme **Nintendo Switch detected!**, haz clic en **Install** — el instalador crea automáticamente `SD:/switch/switchlink/switchlink.nro`.
5. Lanza **SwitchLink** en tu consola y pulsa **`[-]`** en la pantalla principal para añadir el icono de **SwitchLink** directamente al menú HOME de tu Nintendo Switch.

---

### Método 2: instalación manual del `.nro`

1. Descarga `switchlink.nro` desde la página de [**Releases**](../../releases).
2. Copia `switchlink.nro` en tu tarjeta SD de Nintendo Switch en:
   ```text
   sdmc:/switch/switchlink/switchlink.nro
   ```
3. En tu Nintendo Switch, mantén pulsado **`[R]`** mientras lanzas cualquier juego instalado para abrir **Homebrew Menu** en modo de memoria completa (Title Override), y lanza **SwitchLink**.
4. *(Opcional)* Pulsa **`[-]`** en la pantalla principal de SwitchLink para instalar un acceso directo nativo directamente en el menú HOME de la Switch.

---

### Método 3: compilar desde el código fuente

#### Requisitos previos
Instala **devkitPro** (`devkitA64`) con los siguientes paquetes de Switch, además de las herramientas de compilación del host (`cmake`, `ninja`, `gcc`, `g++`, `go`, `imagemagick`, `squashfs-tools`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`):
```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-mbedtls switch-libopus switch-zlib
```

#### Comando de compilación
```bash
git clone --recurse-submodules https://github.com/ixenet/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

Durante `cmake --build build-switch`, CMake realiza automáticamente lo siguiente:
1. Genera los recursos RomFS `.rgba` y el `icon_256.jpg` compatible con Switch a partir de `assets/`.
2. Compila los shaders GLSL (`quad.vert`, `quad.frag`) mediante `uam` y construye **`build-switch/switchlink.nro`**.
3. Compila y ejecuta la **suite automatizada de verificación en el host de 223 pruebas** (`tests/run_tests.sh`).
4. Empaqueta los instaladores portátiles de Linux, Windows y macOS en **`dist/`**, con el `switchlink.nro` recién compilado incrustado dentro.

---

## Controles y atajos durante el stream

- **`[L] + [R] + [-]` (durante el stream):** abre / cierra el **overlay de Steam Big Picture** en el PC host.
- **`[L] + [R] + [+]` (durante el stream):** abre el **menú lateral de SwitchLink durante el stream** (activar o desactivar el overlay de rendimiento, cambiar el filtro de escalado entre Bilinear / Lanczos2 / Lanczos2 + Sharp, alternar el búfer de audio de 60 ms / 125 ms, alternar el sondeo de entrada a 125 Hz, alternar la pantalla táctil, salir del juego de PC en ejecución o desconectar).
- **`[-]` (en la pantalla principal de SwitchLink):** instala / actualiza el acceso directo de SwitchLink en el menú HOME de la Nintendo Switch.

---

## Problemas conocidos y soluciones

1. **Lanzadores de juegos de terceros (p. ej., GTA V / Rockstar Launcher), el overlay lateral de Steam (`[L] + [R] + [-]`) y el modo Escritorio en hosts Linux:**
   - **Síntoma:** en hosts Linux, los juegos iniciados mediante lanzadores externos (como *GTA V Enhanced Edition* a través de Rockstar Games Launcher, EA App o Ubisoft Connect) pueden no mostrar vídeo en la Switch incluso después de que se abra la ventana del juego (`Unable to capture video: k_ECaptureFailedReasonPipewireRequired` en el `streaming_log.txt` de Steam). Del mismo modo, pulsar `[L] + [R] + [-]` puede no mostrar el menú lateral de acceso rápido de Steam Big Picture, y la conexión en el modo de lanzamiento **Desktop** puede no iniciar el stream de vídeo.
   - **Causa:** los juegos directos de Steam usan hooks de overlay de juego Vulkan/OpenGL (`GameOverlay_MovieStream`), que funcionan sin captura del escritorio. Sin embargo, los juegos generados como procesos hijos de lanzadores de terceros, el overlay lateral compuesto de Steam y el modo Escritorio dependen del pipeline de captura de escritorio o de ventanas de Steam (`Desktop_MovieStream`), que requiere PipeWire en las sesiones modernas de Linux / Wayland.
   - **Solución:** inicia Steam en tu PC Linux con el flag `-pipewire`:
     ```bash
     steam -pipewire
     ```
     Selecciona tu monitor en el diálogo del portal de captura de pantalla del sistema, marca **Remember / Restore on future sessions** y haz clic en **Share**. Esto soluciona de inmediato los juegos de lanzadores de terceros, el overlay lateral de Steam `[L] + [R] + [-]` y el modo Escritorio.

2. **El giroscopio (IMU de 6 ejes) no responde en los juegos de PC de forma predeterminada:**
   - **Síntoma:** aunque SwitchLink transmite informes completos de giroscopio y acelerómetro de 6 ejes como un **Nintendo Switch Pro Controller (`0x057e:0x2009`)** nativo, la mayoría de los juegos de PC no reaccionan a inclinar la consola de forma predeterminada.
   - **Causa:** de forma predeterminada, **Steam Input** en el PC host emula un **Xbox 360 Controller (XInput)** estándar para los juegos de PC. Como la especificación del mando Xbox 360 no tiene ejes de giroscopio, Steam deja el sensor desactivado (`COMMAND_SET_SENSOR_ENABLED=0`) a menos que la asignación de giroscopio esté habilitada en el perfil de Steam Input del juego.
   - **Solución:** en Steam en tu PC, abre **Controller Settings** del juego -> **Gyro / Gyro Behavior**, y ajusta el giroscopio a **As Mouse (Gyro to Mouse)** o **As Joystick**. Una vez asignado a Mouse o Joystick en Steam Input, Steam habilita inmediatamente el flujo del sensor (`COMMAND_SET_SENSOR_ENABLED=1`) y traduce el movimiento de la consola en una puntería fluida.
