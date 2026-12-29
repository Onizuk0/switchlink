<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="112" height="112">
</p>

<h1 align="center">SwitchLink</h1>

<p align="center">
  <b>Cliente de Steam Remote Play para Nintendo Switch</b> — juega por streaming directamente desde Steam, personaliza cada juego y lánzalo desde el menú HOME.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-v1.7.0--alpha-f59e0b?style=flat-square" alt="Versión v1.7.0-alpha">
  <img src="https://img.shields.io/badge/platform-Nintendo%20Switch-e60012?style=flat-square" alt="Nintendo Switch">
  <img src="https://img.shields.io/badge/host-Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
  <img src="https://img.shields.io/badge/languages-8-64748b?style=flat-square" alt="8 idiomas">
</p>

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

<p align="center">
  <a href="../../releases"><b>Descargar</b></a> ·
  <a href="#install">Instalación</a> ·
  <a href="#comparison">Comparativa</a> ·
  <a href="#build">Compilar</a> ·
  <a href="#ai-reference">Referencia técnica (IA)</a>
</p>

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="Menú principal de SwitchLink" width="840">
</p>

> **Nota:** SwitchLink está hecho con ayuda de IA (vibecoded), **pero se prueba manualmente en una Nintendo Switch real**. Además, cada compilación ejecuta **pruebas automáticas**.

---

## Jugar fuera de casa con Bridge

**Bridge está en fase alfa.** Instala `v1.7.0-alpha` desde [Releases](../../releases). Las versiones anteriores solo detectan actualizaciones estables. Para jugar en casa basta con Steam.

1. Inicia una sesión de Steam Remote Play en tu red local. Abre [SwitchLink Bridge](https://github.com/Onizuk0/switchlink_bridge/releases) en el mismo PC y pide un código.
2. Ve a **Ajustes → Red y PC → Bridge → Conectar un PC**. Lee el aviso, selecciona el PC con **L/R**, elige **Vincular** e introduce los 32 caracteres en orden y sin espacios.
3. Deja el PC encendido con Steam y Bridge abiertos. Al iniciar un juego, SwitchLink busca primero en la red local y luego intenta una conexión UDP directa. Una NAT estricta o el bloqueo de UDP pueden impedirla.

Bridge muestra los PC vinculados y la visibilidad de Steam en la red local. **Probar Bridge en LAN** comprueba el túnel local. Para probar Internet, cambia de red y busca **Internet · Bridge**. **Desvincular** conserva el vínculo con Steam.

**Ajustes → Acerca de** muestra la versión, el hash del commit, el repositorio y códigos QR para [Telegram](https://t.me/truesigma15) y [GitHub Issues](https://github.com/Onizuk0/switchlink/issues). **Actualizar SwitchLink** compara los números de versión. En caso de empate, `vX.Y.Z-alpha` < `vX.Y.Z-beta` < `vX.Y.Z`. Pulsa **A** para descargar una versión de prueba o **B** para cancelar.

---

## Por qué creé SwitchLink

Empecé usando [`nsteamlink`](https://github.com/kxn/nsteamlink) y me encantaba casi todo, excepto que solo soportaba H.264. Quería algo más y probé Moonlight, pero Moonlight requiere Sunshine, que es mucho más difícil de configurar, horrible en Linux y en mi equipo me dio una calidad de streaming insatisfactoria. Así nació SwitchLink: un cliente que funciona directamente con Steam normal y añade los códecs, controles y pulido que echaba en falta.

---

## Qué incluye

- **Steam Remote Play directo** — vincula tu Steam normal en la red local (con Wake-on-LAN opcional, IP manual y soporte para AnySteamLink).
- **Decodificación por hardware H.264 y HEVC** — usa Tegra NVDEC y renderizado con `deko3d` en **720p / 900p / 1080p** (30/60/90/120 FPS) y **1440p** en modo acoplado (30/60 FPS).
- **Perfiles de calidad por juego** — guarda ajustes separados para **portátil** y **acoplado** en cada título.
- **Accesos directos y editor en HOME** — fija SwitchLink o juegos recientes en el menú HOME de Switch y personaliza icono, nombre, insignia y fondo directamente desde la consola.
- **Prueba de red de 20 segundos** — analiza la conexión y recomienda ajustes para ambos modos.
- **Controles en vivo durante la partida** — cambia filtros de escalado (`Bilinear`, `Lanczos2`, `Lanczos2 + CAS`), muestra estadísticas, ajusta el búfer de audio, activa/desactiva la pantalla táctil, cierra el juego o desconecta al vuelo.
- **Giroscopio y HD Rumble** — se identifica ante Steam Input como Switch Pro Controller, con zona muerta para los sticks y volumen independiente para el menú y la partida.
- **Mantenimiento sencillo** — instalador portátil para PC, actualizador de `.nro` integrado (`Update SwitchLink`) y 8 idiomas seleccionables.

### Fija juegos directamente en el menú HOME

Tras jugar una vez, puedes convertir un juego reciente en un acceso directo propio en el menú HOME de Nintendo Switch, sin herramientas adicionales en el PC. Pulsa **`X`** sobre el juego para elegir el icono (de Steam o PNG/JPEG/ICO desde la tarjeta SD), cambiar el nombre, mostrar u ocultar el logotipo de SwitchLink y seleccionar un color de fondo obtenido del icono, un preajuste o un código HEX.

<p align="center">
  <img src="docs/images/edit_shortcut_menu.jpg" alt="Editor de accesos directos" width="760">
</p>

### Ajustes claros y actualización integrada

Pulsa **`+`** para ajustar calidad de streaming, red y PC (incluido Wake-on-LAN) y preferencias de la aplicación. Cambia entre 8 idiomas, regula el volumen del menú y del juego por separado, ajusta las zonas muertas, añade SwitchLink a HOME, limpia los registros o instala nuevas versiones desde **Update SwitchLink**.

<p align="center">
  <img src="docs/images/settings_application_page.jpg" alt="Ajustes de la aplicación" width="760">
</p>

---

## Por qué merece la pena

- **Sin servidor adicional en el PC** — sigues usando Steam sin pelearte con Sunshine en Linux o Windows.
- **Accesos directos desde la consola** — cualquier juego reciente de Steam pasa a ser un icono en HOME sin generadores externos.
- **Ajustado por juego y modo** — portátil o acoplado, cada título recuerda su propia configuración.
- **Instalación y actualización sin complicaciones** — conecta por DBI MTP, pulsa **Install** y actualiza desde la propia aplicación.

---

<a id="comparison"></a>

## Comparativa

| Característica | **SwitchLink v1.7.0-alpha** | [Moonlight-Switch 1.5.0](https://github.com/XITRIX/Moonlight-Switch) | [nsteamlink](https://github.com/kxn/nsteamlink/blob/main/README.md) |
| :--- | :--- | :--- | :--- |
| **Host en PC** | **Steam Remote Play** | Sunshine / GameStream | Steam Remote Play |
| **Accesos en HOME** | **Instalados desde la Switch** | Forwarder NSP (desde PC) | Solo acceso al cliente |
| **Editor de accesos** | **Icono, nombre y color** | Generador en PC | — |
| **Perfiles de calidad** | **Por juego · portátil / acoplado** | Resolución, FPS y bitrate | Auto 720p / 1080p |
| **Vídeo y modos** | **H.264 / HEVC · hasta 1440p, 30–120 FPS** | H.264 / HEVC · 720p / 1080p, 30/60 FPS | H.264 · 720p / 1080p, ≤ 60 FPS |
| **Filtros y test de red** | **Bilinear / Lanczos2 / CAS · test 20 s** | — | Test y ajustes recomendados |
| **Giroscopio** | **Switch Pro vía Steam Input** | DS4 vía Sunshine (J1) | Steam Input |
| **Instalación e idiomas** | **Instalador GUI (DBI MTP) o NRO · 8 idiomas** | HB App Store o NRO · idioma del sistema | NRO · EN / ZH |

<sub>Válido para la Nintendo Switch original. Un guion (`—`) indica que la documentación enlazada no confirma una función equivalente. [Moonlight-NX 1.2.0](https://github.com/rock88/moonlight-nx) es un cliente GameStream anterior (720p/1080p, 30/60 FPS, NRO).</sub>

---

<a id="install"></a>

## Instalación

### Opción 1: Instalador portátil para PC (Windows y Linux)

Descarga el instalador desde [**Releases**](../../releases):
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` — doble clic para ejecutar (no requiere permisos de administrador).
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` — ejecuta `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage` (sin `sudo`) y ábrelo.

1. Elige tu idioma en el instalador y pulsa **Next**.
2. Conecta tu Switch por USB, abre **hbmenu** → **DBI** → **`Run MTP responder`** (o monta la SD mediante Hekate USB Mass Storage / lector de tarjetas).
3. Espera a **Nintendo Switch detected!** y pulsa **Install** (`SD:/switch/switchlink/switchlink.nro`).
4. Abre SwitchLink en la consola y pulsa **`-`** en la pantalla principal para añadirlo al menú HOME.

### Opción 2: Instalación manual (`.nro`)

En macOS, sigue los pasos de instalación manual que aparecen a continuación. Puedes montar la tarjeta SD por USB con Hekate USB Mass Storage o usar un lector de tarjetas.

1. Descarga `switchlink.nro` desde [**Releases**](../../releases).
2. Cópialo en `sdmc:/switch/switchlink/switchlink.nro`.
3. Mantén pulsado **`R`** al iniciar cualquier juego para abrir **Homebrew Menu** con memoria completa y lanza SwitchLink (pulsa **`-`** para añadir un acceso en HOME).

> **Recomendación inicial:** **1080p @ 60 FPS** a **30–35 Mbps** o bitrate **Auto** es una buena base en frecuencias de serie. `90/120 FPS` y `1440p` son modos opcionales con mayor carga (la pantalla de la Switch sigue siendo de 60 Hz).

### Primera conexión y controles

1. Activa **Remote Play** en Steam, conecta ambos dispositivos a la misma red local y selecciona tu PC en SwitchLink (`Y` vuelve a buscar, `X` introduce una IP manualmente).
2. Introduce en Steam el PIN que muestra la Switch (si un host pide un PIN de conexión aparte de 4–8 dígitos, introdúcelo en la Switch).

| Atajo | Acción |
| :--- | :--- |
| **`-`** *(pantalla principal)* | Añadir / actualizar el acceso de SwitchLink en HOME |
| **`L + R + +`** *(en streaming)* | Abrir el menú lateral de SwitchLink (filtros, estadísticas, búfer de audio, táctil, salir/desconectar) |
| **`L + R + -`** *(en streaming)* | Abrir / cerrar el overlay de Steam Big Picture |

<details>
<summary><b>Soluciones comunes</b> (captura en Linux, giroscopio en Steam Input)</summary>

- **Linux — pantalla negra con lanzadores externos (Rockstar, EA, Ubisoft), modo Desktop o overlay lateral de Steam:** inicia Steam con `steam -pipewire`, elige tu monitor en el diálogo de captura, marca **Remember / Restore on future sessions** y pulsa **Share**.
- **El giroscopio no responde en juegos de PC:** Steam Input emula Xbox 360 (sin giroscopio) por defecto. Abre **Controller Settings** del juego en Steam → **Gyro Behavior** → **As Mouse** o **As Joystick**.

</details>

---

<a id="build"></a>

## Compilar desde el código fuente

```bash
git clone --recurse-submodules https://github.com/Onizuk0/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

La compilación genera los recursos de RomFS, compila los shaders y `build-switch/switchlink.nro`, ejecuta las **pruebas automáticas** en el equipo anfitrión y empaqueta los instaladores en `dist/`.

<details>
<summary><b>Dependencias necesarias de devkitPro y del sistema</b></summary>

Instala **devkitPro** (`devkitA64`) y los paquetes de Switch:

```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-libpng switch-mbedtls switch-libopus switch-zlib
```

Herramientas del equipo anfitrión: `git`, `python3`, `cmake`, `ninja`, `gcc`, `g++`, `imagemagick`, `squashfs-tools`, `libpng-dev`, `libjpeg-dev`, `libcurl4-openssl-dev`, `libmbedtls-dev`, `libprotobuf-c-dev`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`.

</details>

---

## Créditos

Basado en proyectos de código abierto de la comunidad homebrew de Switch: **[`nsteamlink`](https://github.com/kxn/nsteamlink)** (ingeniería inversa del protocolo e integración del sistema), **[`ihslib`](https://github.com/mariotaku/ihslib)**, **[`deko3d`](https://github.com/devkitPro/deko3d)**, **[`libnx`](https://github.com/switchbrew/libnx)**, **`switch-ffmpeg` (`NVTEGRA`)**, **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c)** y **[`nx-hbloader`](https://github.com/switchbrew/nx-hbloader)**.

---

<a id="ai-reference"></a>

<details>
<summary><b>Referencia técnica (para asistentes de IA y desarrolladores)</b> — pulsa para desplegar</summary>

### Nota de contexto para asistentes de IA
- Proyecto: **SwitchLink v1.7.0-alpha** (`project(switchlink VERSION 1.7.0 LANGUAGES C CXX)` en `CMakeLists.txt`).
- Modelo de desarrollo: hecho con ayuda de IA (vibecoded), probado manualmente en Nintendo Switch real y respaldado por **pruebas automáticas** en `tests/run_tests.sh`.
- **Importante:** **no** inventes ni cites cifras de latencia, tiempos de decodificación o de renderizado para SwitchLink; aún no se han realizado mediciones formales.
- Propósito: cliente homebrew nativo de Nintendo Switch para **Steam Remote Play** (y hosts **AnySteamLink**) escrito en C++20/C11 con renderizado `deko3d` y decodificación hardware Tegra NVDEC.

### Stack tecnológico y dependencias
- Lenguajes y compilación: C++20 (`-Wall -Wextra -Werror -Wno-unknown-pragmas`), C11, CMake >= 3.22, Ninja, devkitA64 / `Switch.cmake`, compilador de shaders GLSL `uam`.
- Librerías de consola: `libnx`, `deko3d`, `switch-ffmpeg` (`libavcodec`, `libavutil`, `libswscale`, `AV_PIX_FMT_NVTEGRA`), `switch-sdl2`, `switch-sdl2_ttf`, `switch-libopus`, `switch-curl`, `switch-libjpeg-turbo`, `switch-libpng`, `switch-mbedtls`, `switch-zlib`.
- Dependencias vendoreadas/parcheadas: `third_party/protobuf-c`, `third_party/ihslib` (parches aplicados automáticamente en CMake: `ihslib-high-fps-upgrade.patch`, `ihslib-stability-upgrade.patch`, `ihslib-security-upgrade.patch`, `ihslib-game-icon-upgrade.patch`, `ihslib-pin-retry-upgrade.patch`, `ihslib-bridge-upgrade.patch`, `ihslib-rumble-upgrade.patch`, `ihslib-switchlink.patch`, `ihslib-asl.patch`).

### Mapa del repositorio
- `src/main.cpp` — punto de entrada.
- `src/core/`:
  - `config.hpp` / `config.cpp` — `AppConfig`, `StreamProfile`, `GameProfile`, `SavedHost`, `RecentGame`, `GameShortcut`, persistencia, validación, MAC y zonas muertas.
  - `i18n.hpp` / `i18n.cpp` / `i18n_defaults.inc` / `i18n_legacy.inc` — 8 idiomas (EN, RU, ES, DE, PT, ZH-CN, JA, KO).
  - `logger.hpp` / `logger.cpp` — registro en archivo.
  - `platform.hpp` / `platform.cpp` — utilidades de Horizon OS.
  - `release_updater.hpp` / `release_updater.cpp` / `github_releases.hpp` — actualizador `.nro` integrado.
  - `ui_sounds.hpp` / `ui_sounds.cpp` — sintetizador procedural estéreo de 48 kHz (9 efectos: `paid`, `landed`, `drift`, `hail`, `purr`, `perk`, `glide`, `latch`, `boot`; ondas sine/triangle/square, filtro biquad, limitador `std::tanh`; sin archivos de audio externos).
  - `cover_loader.hpp` / `cover_loader.cpp` — descarga de carátulas (relación 616×353).
  - `game_icon.hpp` / `game_icon.cpp` / `icon_source.cpp` — búsqueda de iconos (`https://api.steamcmd.net/v1/info/<appid>`, icono del stream, PNG/JPEG/ICO locales).
  - `shortcut_options.hpp` / `shortcut_options.cpp` — límite de nombre (`35` caracteres), colores HEX, validación de rutas.
  - `shortcut_package.hpp` / `shortcut_package.cpp` / `shortcut_template.c` — constructor del forwarder `NSLFWD01` de 3 NCA.
  - `shortcut_installer.hpp` / `shortcut_installer.cpp` / `game_shortcuts.hpp` / `game_shortcuts.cpp` — sellado y registro en la consola.
  - `host_keys.hpp`, `telemetry.hpp`.
- `src/stream/`:
  - `steam_client.hpp` / `steam_client.cpp` — sesión `ihslib`, descubrimiento, emparejamiento, Wake-on-LAN, IP directa / ASL, `NetworkTest`, telemetría, bucle de streaming.
  - `stream_governor.hpp` — controlador capped-VBR de bitrate y resolución dinámica (`StreamGovernor`).
  - `audio_pacer.hpp` — búfer de jitter y remuestreo de deriva (`AudioPacer`).
- `src/video/`:
  - `video_decoder.hpp` / `video_decoder.cpp` — decodificador NVDEC (`switch-ffmpeg`) hacia `AV_PIX_FMT_NVTEGRA`.
  - `decode_queue_policy.hpp` — política acotada de profundidad/antigüedad (`DecodeQueuePolicy`) y recuperación por keyframe.
  - `nal_inspector.hpp` / `nal_inspector.cpp` — inspección de unidades NAL.
- `src/ui/`:
  - `deko_renderer.hpp` / `deko_renderer.cpp` — swapchain `deko3d`, importación de superficies NVDEC, marcas de tiempo GPU y renderizado de quads.
  - `shaders/quad.vert` y `shaders/quad.frag` — GLSL 460 compilado con `uam` a `.dksh` e incrustado como `sl_quad_vert` / `sl_quad_frag`.
  - `app_ui.hpp` / `app_ui.cpp` / `settings_layout.hpp` / `theme.hpp` — interfaz principal, ajustes, menú lateral, overlays y gestión del foco.
  - `shortcut_editor.hpp` / `shortcut_editor.cpp` — editor de 3 pestañas (`Icon`, `Name`, `Background`).
- `cmake/` — `prepare_assets.py` (recursos RomFS `.rgba` e `icon_256.jpg`), `shortcut_characters.py` (`shortcut_characters.inc`), `EmbedBinary.cmake`.
- `installer/` — `linux_installer.cpp` + `linux_mtp.hpp`, `win_installer.cpp` + `win_mtp.hpp` + `win_strings.hpp`, `build_installers.sh`.
- `tests/` — `run_tests.sh`, `test_framework.hpp`, `main.cpp`, `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`, `test_bridge.cpp`, `test_release.cpp`, `test_settings.py`.
- `docs/images/` — `main_menu.jpg`, `edit_shortcut_menu.jpg`, `settings_application_page.jpg`, `connecting_to_pc.jpg`.

### Flujo de compilación (`CMakeLists.txt`)
1. Verifica los submódulos `third_party/ihslib` y `third_party/protobuf-c`.
2. Aplica parches de actualización y parches completos de SwitchLink/ASL a `ihslib`.
3. Genera `shortcut_characters.inc`, activos de RomFS e `icon_256.jpg` con Python.
4. Compila `src/ui/shaders/quad.{vert,frag}` con `uam` a `.dksh` y los incrusta como arrays en C.
5. Enlaza `protobuf-c-static`, `ihslib`, `ihslib-hid-sdl`, `switchlink_core` y `switchlink` (`nx_generate_nacp`, autor `ixenet`, `nx_create_nro`).
6. Objetivo `switchlink_tests` (`ALL`): ejecuta `tests/run_tests.sh` (`-std=c++20 -O2 -Wall -Wextra -Werror`).
7. Objetivo `switchlink_installers` (`ALL`): ejecuta `installer/build_installers.sh` y genera `dist/SwitchLink-Installer-Linux-x86_64.AppImage` y `dist/SwitchLink-Installer-Windows-x64.exe`.

### Hilos e integración con Horizon OS
- Afinidad de núcleos vía `svcSetThreadCoreMask` (por ejemplo, `svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 0x7)` en `src/stream/steam_client.cpp`):
  - **Core 0:** bucle principal de UI, envíos `deko3d`, espera VSync, sondeo de mando/IMU/táctil y audio procedural de UI.
  - **Core 1:** reensamblado `IHSVideo`, recuperación Cauchy RS FEC, `VideoDecoder` (NVDEC) y `NetworkTest` de 20 s.
  - **Core 2:** socket UDP `IHSSession`, decodificación Opus 48 kHz estéreo y worker dedicado de HD Rumble.
- Búfer UDP (`third_party/ihslib/src/platforms/ihs_udp_posix.c`): el socket de descubrimiento broadcast usa `SO_RCVBUF = 32 KB` (para preservar memoria `bsd:u`); el socket multimedia en Switch intenta `1 MB` con respaldo en `512 KB` / `256 KB`.
- Transferencia única de `audout`: el audio de la UI se suspende antes de iniciar el stream y se reanuda al salir para evitar conflictos con el audio Opus del juego.
- Foco del applet (`src/ui/app_ui.cpp`): comprueba `appletGetFocusState() == AppletFocusState_InFocus` para reiniciar botones, sticks, vibración y toques al perder el foco (por ejemplo, al pulsar HOME).

### Pipeline de vídeo y shaders
- Decodificador (`src/video/video_decoder.cpp`): H.264/HEVC mediante `switch-ffmpeg` en `AV_PIX_FMT_NVTEGRA`. Fija `ctx->framerate = AVRational{1000, 1}` para evitar que el escalado dinámico de frecuencia de Tegra NVDEC reduzca el reloj al mínimo.
- Importación zero-copy (`src/ui/deko_renderer.cpp`): importa superficies block-linear de NVDEC (`DkTileSize_TwoGobs`) directamente como `DkImageFormat_R8_Unorm` (luma) y `DkImageFormat_RG8_Unorm` (croma) en `deko3d` sin copia por CPU ni OpenGL/Mesa.
- Modos del shader (`src/ui/shaders/quad.frag`, GLSL 460):
  - `VideoFilter::Bilinear`: muestreo bilineal hardware + dithering TPDF (`(n1 - n2) * (0.75 / 255.0)`) contra banding de 8 bits.
  - `VideoFilter::Lanczos2`: reconstrucción sinc ventaneada de 16 taps (4×4) en luma + dithering TPDF.
  - `VideoFilter::Lanczos2Sharp`: 16-tap Lanczos2 + nitidez adaptativa al contraste estilo AMD FidelityFX CAS (`wCas = -0.185 * amp`, acotada al rango de vecinos `[mn, mx]`) + dithering TPDF.
- Política de cola (`src/video/decode_queue_policy.hpp`):
  - `requested_fps <= 60`: capacidad `3` (baja latencia) u `8` (por defecto); límite `(low_latency ? 2 : 4) * (34 ms @ 30 FPS | 17 ms @ 60 FPS)`.
  - `requested_fps > 60` (`90`/`120 FPS`): capacidad `2` (baja latencia) o `4` (por defecto); presupuesto `ceil(periods * 1e9 / clamp(target_fps, 60, 120))`.
  - Recuperación (`recovery_start`): conserva únicamente el keyframe más reciente no expirado y sus fotogramas dependientes contiguos dentro de la capacidad disponible.
  - Los fotogramas omitidos intencionalmente se contabilizan aparte de las pérdidas de decodificación; el renderizador muestra el último fotograma decodificado.

### [SwitchLink Bridge · SLB1](README.md#switchlink-bridge)

Conexión directa por Internet con SwitchLink Bridge. El cliente es experimental y la aplicación de PC se desarrolla por separado.

### Protocolo de streaming, FEC, StreamGovernor y AudioPacer
- Descubrimiento y autenticación: Steam Remote Play (`UDP 27036`) y sondeo paralelo **AnySteamLink (ASL)** (`UDP 27047`). Soporta PIN de conexión opcional (4–8 dígitos) y Wake-on-LAN (`SavedHost::wake_mac`).
- Cauchy Reed-Solomon FEC (`third_party/ihslib/src/session/channels/fec_decoder.c`): `UnreliableFEC` (`type = 11`), aritmética `GF(256)` con polinomio primitivo `0x11d`.
- `NetworkTest` nativo de 20 s: incrementa progresivamente el bitrate y recomienda perfiles para Handheld y Docked (limitados a `35000 kbps`).
- Telemetría: `CFrameStatsListMsg` a 1 Hz con contadores de decodificación/carga/visualización/descartes para la adaptación de bitrate en Steam.
- `StreamGovernor` (`src/stream/stream_governor.hpp`):
  - Modo explícito capped-VBR (`kMinBitrateKbps = 3500`).
  - Solo reacciona a pérdida real en red (`video_missing_packets` / descartes de audio de red), ignorando caídas VBR con 0% de pérdida (novelas visuales, menús, juegos 2D) y vaciados locales de SDL.
  - Con `dynamic_resolution` activado baja de uno en uno en una escalera 16:9 de 7 niveles: `2560×1440` → `1920×1080` → `1600×900` → `1408×792` → `1280×720` → `1152×648` → `960×540` (cooldown de 2500 ms) y recupera al desaparecer la pérdida.
  - Con `dynamic_resolution` desactivado impone un suelo limpio de bitrate y conserva el preset de calidad del host.
- `AudioPacer` (`src/stream/audio_pacer.hpp`):
  - Mantiene la reproducción en pausa hasta llenar el colchón inicial.
  - Remuestrea suavemente dentro de `±0.35%` (`±3500 ppm`) fuera de una amplia zona muerta (`1.0` exacto dentro) para absorber la deriva entre PC y Switch sin distorsión de tono.
  - Diferencia lecturas normales de SDL `audren` (`<= 50 ms`) y pausas DTX (`>= 130 ms`) del hambre real de red (`51..129 ms` con 0 bytes en cola).
  - En desbordamiento extremo (`>= cap_ms`), genera un puente de crossfade de 64 muestras en lugar de un corte brusco.

### Entrada, HD Rumble y modelo de configuración
- Emulación (`third_party/ihslib/src/hid/sdl/`): **Nintendo Switch Pro Controller (`0x057e:0x2009`)** con IMU de 6 ejes (giroscopio + acelerómetro).
- Worker HD Rumble (`sdl_hid_write.c`): sesión aislada del servicio `"hid"` con IPC `206`, descarta paquetes con más de `250 ms` (`250000000 ns`), divide frecuencias bajas/altas en Joy-Con emparejados y analiza informes DualSense de 47 bytes.
- Configuración (`src/core/config.hpp`):
  - `StreamProfile` independientes para `handheld` y `docked`, más `GameProfile` por juego (`game_profiles`).
  - `ProfilePreset`: `Low`, `Medium`, `High`, `VeryHigh`, `Custom`.
  - `StreamResolution`: `720p` (1280×720), `900p` (1600×900), `1080p` (1920×1080), `1440p` (2560×1440; máx. 60 FPS).
  - `fps`: `30`, `60`, `90`, `120` (para ≤ 1080p).
  - `bitrate_kbps`: `-1` (Auto), `0` (Unlimited / 100M), manual `2000..50000` (`kRecommendedMaxBitrateKbps = 35000`).
  - `CodecPreference`: `Auto`, `H264`, `HEVC` (por defecto `HEVC`).
  - `StreamLaunchMode`: `BigPicture`, `Desktop`.
  - Otros campos: `fec_enabled`, `low_latency_video`, `low_latency_audio`, `fast_vsync_input`, `touch_input_enabled`, `auto_reconnect`, `left_stick_deadzone`, `right_stick_deadzone`, `ui_sound_volume`, `stream_volume`, `overlay_enabled`, `language_index` (`kLanguageCount = 8`).

### Accesos en HOME, actualizador integrado e instaladores de PC
- Title ID del acceso principal: `0x010053574c4b2000` (`src/core/shortcut_installer.hpp`).
- Prefijo de accesos de juegos: `0x0100580000000000` (máscara `0x000000ffffffe000`, persisten al borrar de recientes).
- Formato: plantilla `NSLFWD01` de 3 NCA en texto plano (basada en `nx-hbloader`), sellada en la consola con `splCrypto` y registrada mediante `ncm` y `ns`.
- Personalización: `Icon` (Steam vía `https://api.steamcmd.net/v1/info/<appid>`, icono del stream o PNG/JPEG/ICO local hasta 16 MiB partiendo de `/switch/switchlink/icons/`; insignia opcional), `Name` (1–35 caracteres, al menos un alfanumérico), `Background` (hasta 6 colores muestreados, preajustes, `#RRGGBB` o `Accent` automático).
- Actualizador (`src/core/release_updater.hpp`): compara versiones y canales, descarga con progreso (`compute_download_percent`), verifica cabeceras `NRO0` / `ASET` / `NACP` (nombre `"SwitchLink"` y versión semver en `NACP + 0x3060`), respalda en `.previous`, reemplaza atómicamente y revierte ante fallo.
- Instaladores (`installer/`):
  - Linux: `SwitchLink-Installer-Linux-x86_64.AppImage` (Type 2 AppImage con `SDL2` y `libmtp` integrados).
  - Windows: `SwitchLink-Installer-Windows-x64.exe` (binario nativo Win32/WPD sin permisos de administrador).
  - Plataformas verificadas: Windows 10 22H2, Windows 11 26H2, Debian 13, CachyOS 261122, Fedora 45.

### Diagnóstico de problemas conocidos
1. **Lanzadores de terceros en Linux (Rockstar / EA / Ubisoft), overlay lateral de Steam (`L+R+-`) y modo Desktop:**
   - Error: `Unable to capture video: k_ECaptureFailedReasonPipewireRequired` en `streaming_log.txt`.
   - Causa: los juegos directos de Steam usan hooks Vulkan/OpenGL (`GameOverlay_MovieStream`); los procesos hijos, el overlay lateral y Desktop dependen de `Desktop_MovieStream`, que requiere PipeWire en Linux/Wayland.
   - Solución: ejecutar `steam -pipewire`, elegir monitor, marcar **Remember / Restore on future sessions** y compartir.
2. **Giroscopio (IMU de 6 ejes) inactivo por defecto en PC:**
   - Causa: Steam Input emula Xbox 360 (XInput) sin giroscopio y deja `COMMAND_SET_SENSOR_ENABLED=0`.
   - Solución: en **Controller Settings** → **Gyro / Gyro Behavior**, mapear a **As Mouse** o **As Joystick** para activar `COMMAND_SET_SENSOR_ENABLED=1`.

### Suite de pruebas en el anfitrión
- Ejecutor: `tests/run_tests.sh` (se lanza automáticamente en `cmake --build build-switch`).
- Módulos: `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`, `test_bridge.cpp`, `test_release.cpp`, `test_settings.py`.

### Créditos y elementos adaptados de `nsteamlink`
Aunque SwitchLink emplea una arquitectura propia C++20/`deko3d`, pipeline HEVC, shaders personalizados, `StreamGovernor`, `AudioPacer`, editor de accesos y nueva UI, varios patrones de protocolo y Horizon OS se adaptaron desde [`nsteamlink`](https://github.com/kxn/nsteamlink) y `STEAMLINK_PROTOCOL_RE.md`:
1. Protocolo nativo Steam `NetworkTest` (`network_test = true`, `AuthenticationRequest` sin `steamid`, 3× `KeepAlive` + `Heartbeat`, `StartNetworkTest` con `frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`, escalado `SetTargetBitrate`, paquetes en canal 3 y `CFrameStatsListMsg` en canal 2).
2. Cabecera `UnreliableFEC` (`type = 11`) de 8 bytes (`L`, `S`, `m`) e inversión de matriz Cauchy `inv[(m + j) ^ i]` sobre `GF(256)` (`0x11d`).
3. Telemetría `CFrameStatsListMsg` a 1 Hz para adaptación de bitrate.
4. Arquitectura HD Rumble a 200 Hz (sesión aislada `"hid"`, IPC `206`, descarte > 250 ms, división Joy-Con, informes DualSense de 47 bytes).
5. Plantilla de forwarder HOME (`NSLFWD01` de 3 NCA sobre `nx-hbloader`, sellado AES-XTS vía `splCrypto`, registro `ncm`/`ns`).
6. Ciclo de foco del applet y reinicio multitáctil al perder `AppletFocusState`.

Otras librerías principales: [`ihslib`](https://github.com/mariotaku/ihslib) (Mariotaku), [`deko3d`](https://github.com/devkitPro/deko3d) (fincs), [`libnx`](https://github.com/switchbrew/libnx) y `switch-ffmpeg` (`NVTEGRA`) (devkitPro y averne), [`protobuf-c`](https://github.com/protobuf-c/protobuf-c), [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).

</details>
