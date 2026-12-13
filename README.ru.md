<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="120" height="120">
</p>

<h1 align="center">SwitchLink</h1>

<p align="center">
  <a href="README.md">English</a> ·
  <b>Русский</b> ·
  <a href="README.es.md">Español</a> ·
  <a href="README.de.md">Deutsch</a> ·
  <a href="README.pt.md">Português</a> ·
  <a href="README.cn.md">中文 (简体)</a> ·
  <a href="README.jp.md">日本語</a> ·
  <a href="README.kr.md">한국어</a>
</p>

# SwitchLink

**SwitchLink** — высокопроизводительный нативный homebrew-клиент (`.nro`) для Nintendo Switch, предназначенный для **Steam Remote Play (In-Home Streaming)** и построенный с нуля вокруг аппаратно-ускоренного декодирования **HEVC (H.265)**, прямого **zero-copy `deko3d`** рендеринга на GPU, **Late Latching**, апскейлинга **16-tap Lanczos2 + AMD FidelityFX CAS**, **Cauchy Reed-Solomon FEC** и современного консольного дашборд-интерфейса. С [AnySteamLink](https://github.com/Onizuk0/anysteamlink) он также может транслировать игры и приложения, не добавленные в Steam.

> **Замечание о разработке (AI / Vibe-Coded Project):**
> SwitchLink — проект, написанный в подходе vibe-coding и развиваемый итеративно с помощью ИИ, в сочетании с профилированием на реальном железе Nintendo Switch (Tegra X1) и под защитой автоматического хост-набора из **200 строгих модульных тестов и тестов бинарного контракта**, выполняемого при каждой сборке.

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink Main Menu" width="860">
</p>

---

## Ключевые возможности и производительность на реальном железе

Измерено на серийной консоли Nintendo Switch (Horizon OS, Tegra X1 + BCM4356 5 GHz Wi-Fi, стриминг с хоста NVIDIA RTX 2080):

- **1080p @ 60 FPS (HEVC, 30–40 Mbps):** аппаратное декодирование NVDEC за **2.4–3.7 ms**, рендеринг на GPU через `deko3d` (16-tap Lanczos2 + AMD CAS + dithering) за **~1.3–1.4 ms**, стабильные **60.0 FPS** без единого пропущенного кадра.
- **720p @ 60 FPS (HEVC):** аппаратное декодирование NVDEC за **0.7–1.7 ms**, стабильные **60.0 FPS**.
- **Поддержка суперсэмплинга:** суперсэмплинг **900p / 1080p** в режиме Handheld (понижение до 720p через 16-tap Lanczos2) и **1440p** в режиме Docked (понижение до 1080p).

---

## Ключевые инженерные решения

1. **Zero-copy конвейер видео NVDEC -> `deko3d` (без OpenGL / без Mesa / без копирования через CPU):**
   - Декодирует H.265 (HEVC) и H.264 (AVC) напрямую в аппаратные поверхности `AV_PIX_FMT_NVTEGRA` через `switch-ffmpeg`.
   - Предотвращает снижение частоты динамического масштабирования Tegra NVDEC до 180 MHz за счёт фиксации `ctx->framerate = {1000, 1}`.
   - Импортирует block-linear поверхности NVDEC (`DkTileSize_TwoGobs`) напрямую в `deko3d` (`DkImage` яркость `R8_Unorm` + цветность `RG8_Unorm`) без чтения через CPU и без DMA-копий через VIC.
2. **3 собственных режима масштабирования и реконструкции `deko3d` GLSL (`quad.frag`):**
   - **Bilinear:** аппаратная билинейная выборка с dithering против бандинга.
   - **Lanczos2:** настоящая 16-tap ($4 \times 4$ ядро) оконная sinc-реконструкция яркости.
   - **Lanczos2 + Sharp (AMD FidelityFX CAS):** комбинирует 16-tap Lanczos2 с контрастно-адаптивным повышением резкости (динамически усиливает текстуры средней контрастности и защищает высококонтрастный текст и края от ореолов) плюс **треугольный (TPDF) dithering**, устраняющий 8-битный бандинг цвета в тёмных градиентах.
3. **Late Latching по VSync и полный опрос ввода на 125–200 Hz:**
   - Вместо немедленного рендеринга после VSync, когда кадры простаивают в очереди swapchain около ~15 ms, ядро 0 ожидает до **10 ms** на условной переменной самый свежий кадр NVDEC непосредственно перед отправкой 1.4 ms прохода GPU `deko3d` — это убирает **7–12 ms** задержки motion-to-photon.
   - В течение окна Late Latching SwitchLink опрашивает кнопки, аналоговые стики и **6-осевой IMU (гироскоп + акселерометр)** с частотой **125–200 Hz**, вдвое сокращая задержку ввода с контроллера.
4. **Жёсткая привязка к 3 ядрам в Horizon OS (`svcSetThreadCoreMask`):**
   - **Ядро 0:** основной цикл интерфейса, отправка командных буферов `deko3d`, Late Latching по VSync, опрос контроллера/IMU/тача на 125–200 Hz и процедурный звук интерфейса.
   - **Ядро 1:** сборка пакетов `IHSVideo`, восстановление Cauchy Reed-Solomon FEC, `VideoDecoder` (воркер NVDEC) и 20-секундный воркер сетевого бенчмарка.
   - **Ядро 2:** ввод-вывод UDP-сокета `IHSSession` (`SO_RCVBUF = 1 MB`), декодирование стереофонического аудио Opus 48 kHz и отдельный **воркер HD Rumble на 200 Hz (5 ms)**.
5. **Cauchy Reed-Solomon FEC (`type = 11`) и встроенный 20-секундный сетевой бенчмарк:**
   - Полноценный декодер матрицы Cauchy над `GF(256)` (многочлен `0x11d`) восстанавливает потерянные UDP-осколки видео на лету, не дожидаясь сетевой ретрансмиссии.
   - Встроенный 20-секундный нативный тест Steam `NetworkTest` поднимает битрейт хоста до физического потолка Wi-Fi-чипа Switch (~48–61 Mbps), строго замеряет RTT/джиттер на фазах без bufferbloat и автоматически рекомендует оптимальные профили **Handheld** и **Docked**.
   - Передаёт телеметрию кадров в реальном времени (`DecodeBegin/End`, `UploadBegin/End`, `Displayed/Dropped`) через `CFrameStatsListMsg`, чтобы режим **Auto Bitrate** в Steam адаптировался динамически.
6. **Процедурный синтезатор интерфейса на PolyBLEP и передача единственного потока `audout`:**
   - Синтезирует 9 стереофонических звуковых эффектов интерфейса 48 kHz на чистом C++ при запуске с использованием осцилляторов PolyBLEP, биквадратных фильтров нижних частот, экспоненциальных огибающих и мягкого ограничения `tanh` — без единого внешнего файла `.wav`/`.ogg`.
   - Автоматически приостанавливает аудиоустройство интерфейса перед входом в стрим и возобновляет его при выходе, избегая конфликтов единственного потока `audout` в Horizon OS с 20-миллисекундным (960 отсчётов) игровым аудио Opus.
7. **Установщик ярлыка HOME Menu для Switch в один клик:**
   - Нажатие `[-]` на главном экране материализует пакет `NSLFWD01` из 3 NCA (`0x010053574c4b2000`), запечатывает заголовки NCA на устройстве с помощью консольных ключей через `splCrypto` и регистрирует ярлык прямо в HOME Menu Nintendo Switch через `ncm` и `ns`.

<p align="center">
  <img src="docs/images/settings_handled_page.jpg" alt="SwitchLink Handheld Settings" width="860">
</p>

---

## Сравнение: SwitchLink vs. nsteamlink vs. Moonlight-NX

| Функция | **SwitchLink** | **nsteamlink** | **Moonlight-NX** |
| :--- | :--- | :--- | :--- |
| **Протокол стриминга** | **Native Steam Remote Play** (без дополнительного ПО на хосте) | **Native Steam Remote Play** (без дополнительного ПО на хосте) | **GameStream / Sunshine** (требует установки Sunshine/Apollo на ПК) |
| **Игры вне Steam** | **Да, через [AnySteamLink](https://github.com/Onizuk0/anysteamlink)** | Встроенной поддержки нет | Да, через Sunshine/Apollo |
| **Совместимость с хостом** | Steam и **AnySteamLink** для игр и приложений вне Steam | Steam | Sunshine/Apollo |
| **Управление сопряжением с ПК** | Можно забыть сопряжённый ПК и подключить его заново по PIN; при необходимости вводится PIN подключения хоста (4–8 цифр) | Зависит от версии | Сопряжение настраивается в Sunshine/Apollo |
| **Видеокодеки** | **HEVC (H.265)** и **H.264 (AVC)** через Tegra NVDEC | только H.264 (AVC) | **HEVC (H.265)** и **H.264 (AVC)** через Tegra NVDEC |
| **Рендерер GPU** | **Прямой zero-copy `deko3d`** (`AV_PIX_FMT_NVTEGRA`) | Zero-Copy `deko3d` | OpenGL / `deko3d` (зависит от ветки) |
| **Шейдеры апскейлинга / даунскейлинга** | **3 режима:** Bilinear, **16-tap Lanczos2**, **Lanczos2 + AMD CAS + TPDF Dithering** | только Bilinear | Bilinear |
| **Разрешения суперсэмплинга** | **720p, 900p, 1080p, 1440p** | 720p, 1080p | 720p, 1080p, 1440p |
| **Отдельные профили Handheld / Docked** | **Да** (автопереключение при установке на док и снятии с дока, по 5 пресетов в каждом) | Нет (единый глобальный профиль) | Нет (единый активный профиль) |
| **Late Latching по VSync и ввод 125–200 Hz** | **Да** (Late Latching до 10 ms + IMU/кнопки на 125–200 Hz) | Стандартный цикл кадров 60 Hz | Стандартный пейсинг кадров |
| **Живое боковое меню в стриме (`L+R++`)** | **Да** (смена фильтра на лету, оверлей, аудиобуфер, ввод 125 Hz, выход из игры) | Нет | Только оверлей статистики |
| **20-секундный визуальный сетевой бенчмарк** | **Да** (живой график спектра + авто-рекомендации Handheld/Docked) | Базовый тест сети | Встроенного визуального бенчмарка нет |
| **Ярлык HOME Menu в один клик (`[-]`)** | **Да** (установщик с `splCrypto` + `ncm`/`ns` на устройстве) | Да | Требует внешнего инструмента форвардера NSP |
| **GUI-установщик для ПК в один клик** | **Да** (портативные `.AppImage`, `.exe`, `.app` с поддержкой DBI MTP) | Нет | Нет |

---

## Благодарности и что было взято из других проектов

SwitchLink стоит на плечах сообщества homebrew для Nintendo Switch и усилий по обратной разработке с открытым исходным кодом:

### Что было взято и адаптировано из [`nsteamlink`](https://github.com/kxn/nsteamlink)
Хотя SwitchLink написан с нуля на новой архитектуре C++20/deko3d, с собственным конвейером HEVC, шейдерами и интерфейсом, несколько критичных решений по протоколу и системной интеграции были изучены и напрямую адаптированы из **`nsteamlink`** и его документации по обратной разработке протокола (`STEAMLINK_PROTOCOL_RE.md`):
1. **Спецификация нативного протокола Steam `NetworkTest`:** рукопожатие с `network_test = true`, `AuthenticationRequest` без `steamid`, запуск $3\times$ `KeepAlive` + `Heartbeat`, `StartNetworkTest` (`frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`), обработка наращивания `SetTargetBitrate`, приём тестовых пакетов на канале 3 и отправка отчётов `CFrameStatsListMsg` на канале 2.
2. **Формат передачи `UnreliableFEC` (`type = 11`) и математика Cauchy RS:** раскладка 8-байтового заголовка FEC (`L`, `S`, `m`) и обращение матрицы Cauchy `inv[(m + j) ^ i]` над `GF(256)` с примитивным многочленом `0x11d`.
3. **Телеметрия `CFrameStatsListMsg` с частотой 1 Hz:** отчёт о стадиях видеокадра для хостовой автоматической адаптации битрейта Steam.
4. **Архитектура HD Rumble на 200 Hz:** использование изолированной сессии сервиса `"hid"` с IPC-командой `206`, отбрасывание устаревших кадров вибрации старше `250 ms`, распределение низких и высоких частот между парными Joy-Con и разбор 47-байтовых отчётов вибрации Sony DualSense.
5. **Установщик ярлыка HOME Menu на устройстве:** структура plaintext-шаблона из 3 NCA `NSLFWD01` (построенного вокруг `nx-hbloader`), запечатывание заголовков AES-XTS во время выполнения через `splCrypto` и регистрация через `ncm` и `ns` (IPC `16`).
6. **Жизненный цикл фокуса апплета и мультитач:** сброс кнопок контроллера, стиков, моторов вибрации и активных точек касания при потере фокуса (`AppletFocusState`) по нажатию кнопки `HOME` на Switch.

### Другие ключевые библиотеки и инструменты
- **[`ihslib`](https://github.com/mariotaku/ihslib) от Mariotaku:** базовая C-библиотека для Steam In-Home Streaming (существенно расширена в SwitchLink поддержкой FEC `type = 11`, `NetworkTest`, ping-обнаружением по прямому IP, `CQuitRequest` и 6-осевым IMU/HD Rumble Switch).
- **[`deko3d`](https://github.com/devkitPro/deko3d) от fincs:** низкоуровневый графический API для Maxwell GPU в Nintendo Switch.
- **[`libnx`](https://github.com/switchbrew/libnx) и `switch-ffmpeg` (`NVTEGRA`) от devkitPro и averne:** системные библиотеки Horizon OS и аппаратно-ускоренное декодирование NVDEC.
- **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c) и [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).**

---

## Руководство по установке

<p align="center">
  <img src="docs/images/connecting_to_pc.jpg" alt="Connecting to PC" width="860">
</p>

### Способ 1: Портативный GUI-установщик для ПК в один клик (рекомендуется для Linux и Windows)

Скачайте портативный установщик для своей операционной системы со страницы [**Releases**](../../releases):
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` (настоящий AppImage Type 2 со встроенными `SDL2` и `libmtp` — работает в GNOME, KDE, Hyprland, Cosmic, XFCE и т. д. без установки дополнительных пакетов)
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` (нативный автономный бинарник Win32/WPD — без PowerShell, без `.NET`, без прав администратора)
- **macOS:** `SwitchLink-Installer-macOS.app` *(Universal Binary; **примечание:** этот установщик не тестировался на реальном железе macOS, а в macOS нет нативной поддержки MTP — на macOS настоятельно предпочтителен **Способ 2 (ручная установка `.nro`)**)*

> **Проверенные платформы установщика:**
> Windows 10 22H2 · Windows 11 26H2 · Debian 13 · CachyOS 261122 · Fedora 45

**Шаги:**
1. **Запустите установщик:**
   - **Linux:** выполните `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage` (со строчной `+x`, **без `sudo`**) и запустите файл двойным щелчком или командой `./SwitchLink-Installer-Linux-x86_64.AppImage`.
   - **Windows:** просто дважды щёлкните по `SwitchLink-Installer-Windows-x64.exe` (права администратора не требуются).
   - **macOS:** вместо этого рекомендуется ручная установка (**Способ 2**). Если вы всё же хотите попробовать `.app`, щёлкните правой кнопкой мыши -> **Открыть** (или выполните `xattr -cr SwitchLink-Installer-macOS.app`) и смонтируйте SD-карту Switch через Hekate USB Mass Storage или кардридер.
2. Выберите нужный язык в окне установщика и нажмите **Next**.
3. Подключите Nintendo Switch к ПК по USB-кабелю, откройте **hbmenu** на консоли (подойдёт даже режим Album / Applet), запустите **DBI** и выберите **`Run MTP responder`** (либо смонтируйте SD-карту через Hekate USB Mass Storage / кардридер).
4. Когда зелёный индикатор подтвердит **Nintendo Switch detected!**, нажмите **Install** — установщик автоматически создаст `SD:/switch/switchlink/switchlink.nro`.
5. Запустите **SwitchLink** на консоли и нажмите **`[-]`** на главном экране, чтобы добавить значок **SwitchLink** прямо в HOME Menu Nintendo Switch!

---

### Способ 2: Ручная установка `.nro`

1. Скачайте `switchlink.nro` со страницы [**Releases**](../../releases).
2. Скопируйте `switchlink.nro` на SD-карту Nintendo Switch по пути:
   ```text
   sdmc:/switch/switchlink/switchlink.nro
   ```
3. На Nintendo Switch удерживайте **`[R]`** при запуске любой установленной игры, чтобы открыть **Homebrew Menu** в режиме полной памяти (Title Override), и запустите **SwitchLink**.
4. *(Опционально)* Нажмите **`[-]`** на главном экране SwitchLink, чтобы установить нативный ярлык прямо в HOME Menu консоли.

---

### Способ 3: Сборка из исходного кода

#### Предварительные требования
Установите **devkitPro** (`devkitA64`) со следующими пакетами для Switch, а также хост-инструменты сборки (`cmake`, `ninja`, `gcc`, `g++`, `go`, `imagemagick`, `squashfs-tools`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`):
```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-mbedtls switch-libopus switch-zlib
```

#### Команда сборки
```bash
git clone --recurse-submodules https://github.com/ixenet/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

Во время `cmake --build build-switch` CMake автоматически:
1. Генерирует ресурсы RomFS `.rgba` и совместимый со Switch `icon_256.jpg` из `assets/`.
2. Компилирует шейдеры GLSL (`quad.vert`, `quad.frag`) через `uam` и собирает **`build-switch/switchlink.nro`**.
3. Компилирует и запускает **автоматический набор из 200 тестов проверки хоста** (`tests/run_tests.sh`).
4. Упаковывает портативные установщики для Linux, Windows и macOS в **`dist/`** со свежесобранным `switchlink.nro` внутри.

---

## Управление и горячие клавиши в стриме

- **`[L] + [R] + [-]` (во время стрима):** открывает / закрывает оверлей **Steam Big Picture** на ПК-хосте.
- **`[L] + [R] + [+]` (во время стрима):** открывает **боковое меню SwitchLink в стриме** (переключение оверлея производительности, смена фильтра масштабирования между Bilinear / Lanczos2 / Lanczos2 + Sharp, переключение аудиобуфера 60 ms / 125 ms, переключение опроса ввода на 125 Hz, переключение тачскрина, выход из запущенной игры на ПК или отключение).
- **`[-]` (на главном экране SwitchLink):** устанавливает / обновляет ярлык SwitchLink в HOME Menu Nintendo Switch.

---

## Известные проблемы и решения

1. **Сторонние лаунчеры игр (например, GTA V / Rockstar Launcher), боковой оверлей Steam (`[L] + [R] + [-]`) и режим Desktop на Linux-хостах:**
   - **Симптом:** на Linux-хостах игры, запущенные через внешние лаунчеры (например, *GTA V Enhanced Edition* через Rockstar Games Launcher, EA App или Ubisoft Connect), могут не показывать видео на Switch даже после открытия окна игры (`Unable to capture video: k_ECaptureFailedReasonPipewireRequired` в `streaming_log.txt` Steam). Аналогично нажатие `[L] + [R] + [-]` может не показывать боковое меню быстрого доступа Steam Big Picture, а подключение в режиме запуска **Desktop** может не запускать видеопоток.
   - **Причина:** прямые игры Steam используют хуки игрового оверлея Vulkan/OpenGL (`GameOverlay_MovieStream`), которые работают без захвата рабочего стола. Однако игры, запущенные как дочерние процессы сторонних лаунчеров, композитный боковой оверлей Steam и режим Desktop полагаются на конвейер захвата рабочего стола/окон Steam (`Desktop_MovieStream`), которому в современных Linux / Wayland-сессиях требуется PipeWire.
   - **Решение:** запустите Steam на Linux-ПК с флагом `-pipewire`:
     ```bash
     steam -pipewire
     ```
     Выберите монитор в системном диалоге портала screen-cast, отметьте **Remember / Restore on future sessions** и нажмите **Share**. Это сразу исправляет игры сторонних лаунчеров, боковой оверлей Steam по `[L] + [R] + [-]` и режим Desktop.

2. **Гироскоп (6-осевой IMU) по умолчанию не реагирует в играх для ПК:**
   - **Симптом:** хотя SwitchLink передаёт полные данные 6-осевого гироскопа и акселерометра как нативный **Nintendo Switch Pro Controller (`0x057e:0x2009`)**, большинство игр для ПК из коробки не реагируют на наклон консоли.
   - **Причина:** по умолчанию **Steam Input** на ПК-хосте эмулирует для игр для ПК стандартный **Xbox 360 Controller (XInput)**. Поскольку спецификация контроллера Xbox 360 не содержит осей гироскопа, Steam оставляет датчик отключённым (`COMMAND_SET_SENSOR_ENABLED=0`), если только в профиле Steam Input для игры не включено сопоставление гироскопа.
   - **Решение:** в Steam на ПК откройте **Controller Settings** для игры -> **Gyro / Gyro Behavior** и установите гироскоп в положение **As Mouse (Gyro to Mouse)** или **As Joystick**. После сопоставления с Mouse или Joystick в Steam Input Steam сразу включает поток данных с датчика (`COMMAND_SET_SENSOR_ENABLED=1`) и превращает движение консоли в плавное прицеливание.
