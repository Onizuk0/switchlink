<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="112" height="112">
</p>

<h1 align="center">SwitchLink</h1>

<p align="center">
  <b>Клиент Steam Remote Play для Nintendo Switch</b> — стриминг напрямую из Steam, настройки для каждой игры и запуск с главного экрана консоли.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-1.6.0-38bdf8?style=flat-square" alt="Версия 1.6.0">
  <img src="https://img.shields.io/badge/platform-Nintendo%20Switch-e60012?style=flat-square" alt="Nintendo Switch">
  <img src="https://img.shields.io/badge/host-Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
  <img src="https://img.shields.io/badge/languages-8-64748b?style=flat-square" alt="8 языков">
  <img src="https://img.shields.io/badge/tests-265%20passing-22c55e?style=flat-square" alt="265 тестов пройдено">
</p>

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

<p align="center">
  <a href="../../releases/latest"><b>Скачать</b></a> ·
  <a href="#install">Установка</a> ·
  <a href="#comparison">Сравнение</a> ·
  <a href="#build">Сборка</a> ·
  <a href="#ai-reference">Техсправка (ИИ)</a>
</p>

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="Главное меню SwitchLink" width="840">
</p>

> **Важно:** SwitchLink написан с помощью ИИ (vibecoded), **но тестируется вручную на реальной Nintendo Switch**. При каждой сборке также проходят **265 автоматических тестов**.

---

## Почему я решил сделать SwitchLink

Я начал с [`nsteamlink`](https://github.com/kxn/nsteamlink), и меня в нём всё устраивало — кроме того, что он умел только в H.264. Хотелось большего, поэтому я попробовал Moonlight. Но Moonlight требует Sunshine, а он гораздо сложнее в настройке, ужасен на Linux, и конкретно у меня качество стриминга было неудовлетворительным. Так появился SwitchLink — клиент, который работает напрямую с обычным Steam и добавляет нужные кодеки, управление и удобство.

---

## Что реализовано

- **Прямой Steam Remote Play** — сопряжение с обычным Steam в локальной сети (плюс Wake-on-LAN, ввод IP вручную и поддержка AnySteamLink).
- **Аппаратное декодирование H.264 и HEVC** — через Tegra NVDEC и рендеринг в `deko3d`: режимы **720p / 900p / 1080p** (30/60/90/120 FPS) и **1440p** в док-станции (30/60 FPS).
- **Профили качества для каждой игры** — отдельные пресеты для **портативного режима** и **дока**.
- **Ярлыки игр на HOME и редактор** — закрепление SwitchLink или недавних игр на главном экране Switch с настройкой иконки, названия, логотипа и фона прямо на консоли.
- **Встроенный тест сети на 20 секунд** — проверяет соединение и подбирает настройки для обоих режимов.
- **Управление прямо во время стрима** — переключение фильтров (`Bilinear`, `Lanczos2`, `Lanczos2 + CAS`), оверлей статистики, аудиобуфер, тачскрин, выход из игры и отключение.
- **Гироскоп и HD Rumble** — определяется в Steam Input как Switch Pro Controller; есть настройка мёртвых зон стиков и раздельная громкость меню и стрима.
- **Простое обслуживание** — портативный установщик для ПК, обновление `.nro` внутри приложения (`Update SwitchLink`) и 8 языков интерфейса.

### Ярлыки игр прямо на главном экране

После первого запуска игры её можно превратить в отдельный ярлык на главном экране Nintendo Switch прямо из списка недавних игр — без отдельных программ на ПК. Нажмите **`X`** на игре, чтобы выбрать иконку (из Steam или файл PNG/JPEG/ICO с SD-карты), изменить название, скрыть или показать значок SwitchLink и подобрать цвет фона из палитры иконки, пресетов или HEX-кода.

<p align="center">
  <img src="docs/images/edit_shortcut_menu.jpg" alt="Редактор ярлыков игр" width="760">
</p>

### Удобные настройки и встроенное обновление

Нажмите **`+`**, чтобы настроить качество стриминга, сеть и ПК (включая Wake-on-LAN) и параметры приложения. Можно переключаться между 8 языками, отдельно регулировать громкость меню и стрима, настраивать мёртвые зоны стиков, добавить сам SwitchLink на HOME, очистить лог или установить новую версию через **«Обновить SwitchLink»**.

<p align="center">
  <img src="docs/images/settings_application_page.jpg" alt="Настройки приложения" width="760">
</p>

---

## Чем хорош

- **Никакого лишнего софта на ПК** — используется обычный Steam без настройки Sunshine на Linux или Windows.
- **Ярлыки прямо с консоли** — любая недавняя игра из Steam становится аккуратной плиткой на HOME без ПК-генераторов форвардеров.
- **Настройки под каждую игру и режим** — чёткий текст или пресеты повыше, портатив или док, всё запоминается автоматически.
- **Лёгкая установка и обновление** — подключите Switch через DBI MTP и нажмите **Install**, а новые релизы ставьте прямо из приложения.

---

<a id="comparison"></a>

## Сравнение

| Возможность | **SwitchLink 1.6.0** | [Moonlight-Switch 1.5.0](https://github.com/XITRIX/Moonlight-Switch) | [nsteamlink](https://github.com/kxn/nsteamlink/blob/main/README.md) |
| :--- | :--- | :--- | :--- |
| **Хост на ПК** | **Steam Remote Play** | Sunshine / GameStream | Steam Remote Play |
| **Ярлыки игр на HOME** | **Установка прямо на Switch** | NSP-форвардер (с ПК) | Только ярлык клиента |
| **Редактор ярлыков** | **Иконка, название и цвет** | Генератор форвардеров на ПК | — |
| **Профили качества** | **На игру · портатив / док** | Разрешение, FPS и битрейт | Авто 720p / 1080p |
| **Видео и режимы** | **H.264 / HEVC · до 1440p, 30–120 FPS** | H.264 / HEVC · 720p / 1080p, 30/60 FPS | H.264 · 720p / 1080p, ≤ 60 FPS |
| **Фильтры и тест сети** | **Bilinear / Lanczos2 / CAS · тест 20 с** | — | Тест и подбор настроек |
| **Гироскоп** | **Switch Pro через Steam Input** | DS4 через Sunshine (игрок 1) | Steam Input |
| **Установка и языки** | **GUI-установщик (DBI MTP) или NRO · 8 языков** | HB App Store или NRO · язык системы | NRO · EN / ZH |

<sub>Таблица относится к оригинальной Nintendo Switch. Прочерк (`—`) означает, что аналогичная функция не подтверждена в документации по ссылке. [Moonlight-NX 1.2.0](https://github.com/rock88/moonlight-nx) — более старый клиент GameStream (720p/1080p, 30/60 FPS, NRO).</sub>

---

<a id="install"></a>

## Установка

### Вариант 1: Портативный установщик для ПК (Windows и Linux)

Скачайте установщик со страницы [**Releases**](../../releases/latest):
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` — запустите двойным кликом (права администратора не нужны).
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` — выполните `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage` (без `sudo`) и запустите файл.
- **macOS:** настоятельно рекомендуется ручная установка `.nro` (вариант 2) — в macOS нет нативной поддержки MTP, а установщик `.app` не тестировался на реальном Mac.

1. Выберите язык в окне установщика и нажмите **Next**.
2. Подключите Switch по USB, откройте **hbmenu** → **DBI** → **`Run MTP responder`** (либо смонтируйте SD-карту через Hekate USB Mass Storage или кардридер).
3. Дождитесь статуса **Nintendo Switch detected!** и нажмите **Install** (`SD:/switch/switchlink/switchlink.nro`).
4. Запустите SwitchLink на консоли и нажмите **`-`** на главном экране, чтобы добавить его в HOME Menu.

### Вариант 2: Вручную (`.nro`)

1. Скачайте `switchlink.nro` со страницы [**Releases**](../../releases/latest).
2. Скопируйте файл по пути `sdmc:/switch/switchlink/switchlink.nro`.
3. Удерживайте **`R`** при запуске любой игры, чтобы открыть **Homebrew Menu** в режиме полной памяти, и запустите SwitchLink (нажмите **`-`** для создания ярлыка на HOME).

> **С чего лучше начать:** **1080p @ 60 FPS** и **30–35 Мбит/с** либо битрейт **Auto** — оптимальная отправная точка на штатных частотах. Режимы `90/120 FPS` и `1440p` доступны опционально с повышенной нагрузкой (сам экран Switch работает на 60 Гц).

### Первое подключение и горячие клавиши

1. Включите **Remote Play** в Steam, подключите оба устройства к одной локальной сети и выберите ПК в SwitchLink (`Y` повторяет поиск, `X` позволяет ввести IP вручную).
2. Введите PIN с экрана Switch в Steam на ПК (если хост запрашивает отдельный PIN подключения из 4–8 цифр, введите его на Switch).

| Комбинация | Действие |
| :--- | :--- |
| **`-`** *(главный экран)* | Добавить / обновить ярлык SwitchLink в HOME Menu |
| **`L + R + +`** *(в стриме)* | Открыть боковое меню SwitchLink (фильтры, статистика, аудиобуфер, тач, выход/отключение) |
| **`L + R + -`** *(в стриме)* | Открыть / закрыть оверлей Steam Big Picture |

<details>
<summary><b>Частые проблемы</b> (захват экрана на Linux, гироскоп в Steam Input)</summary>

- **Linux — чёрный экран в сторонних лаунчерах (Rockstar, EA, Ubisoft), режиме Desktop или боковом оверлее Steam:** запускайте Steam командой `steam -pipewire`, выберите монитор в диалоге screen-cast, отметьте **Remember / Restore on future sessions** и нажмите **Share**.
- **Гироскоп не реагирует в играх на ПК:** по умолчанию Steam Input эмулирует Xbox 360 (без гироскопа). Откройте **Controller Settings** игры в Steam → **Gyro Behavior** → **As Mouse** или **As Joystick**.

</details>

---

<a id="build"></a>

## Сборка из исходного кода

```bash
git clone --recurse-submodules https://github.com/Onizuk0/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

Сборка генерирует ресурсы RomFS, компилирует шейдеры и `build-switch/switchlink.nro`, запускает все **265 автоматических тестов** на ПК и упаковывает установщики в `dist/`.

<details>
<summary><b>Необходимые пакеты devkitPro и зависимости хоста</b></summary>

Установите **devkitPro** (`devkitA64`) и пакеты для Switch:

```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-libpng switch-mbedtls switch-libopus switch-zlib
```

Инструменты и библиотеки хоста: `git`, `python3`, `cmake`, `ninja`, `gcc`, `g++`, `go`, `imagemagick`, `squashfs-tools`, `libpng-dev`, `libjpeg-dev`, `libcurl4-openssl-dev`, `libmbedtls-dev`, `libprotobuf-c-dev`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`.

</details>

---

## Благодарности

Проект опирается на открытые наработки homebrew-сообщества Switch: **[`nsteamlink`](https://github.com/kxn/nsteamlink)** (реверс протокола и системная интеграция), **[`ihslib`](https://github.com/mariotaku/ihslib)**, **[`deko3d`](https://github.com/devkitPro/deko3d)**, **[`libnx`](https://github.com/switchbrew/libnx)**, **`switch-ffmpeg` (`NVTEGRA`)**, **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c)** и **[`nx-hbloader`](https://github.com/switchbrew/nx-hbloader)**.

---

<a id="ai-reference"></a>

<details>
<summary><b>Техническая справка (для ИИ-ассистентов и разработчиков)</b> — нажмите, чтобы раскрыть</summary>

### Контекст для ИИ-ассистентов
- Проект: **SwitchLink v1.6.0** (`project(switchlink VERSION 1.6.0 LANGUAGES C CXX)` в `CMakeLists.txt`).
- Модель разработки: создан с помощью ИИ (vibecoded), тестируется вручную на реальной Nintendo Switch, плюс **265/265 автоматических тестов** в `tests/run_tests.sh`.
- **Важно:** **не** выдумывайте и не приводите цифры задержек, времени декодирования или рендеринга для SwitchLink — формальные замеры задержки пока не проводились.
- Назначение: нативный homebrew-клиент Nintendo Switch для **Steam Remote Play** (и совместимых хостов **AnySteamLink**) на C++20/C11 с прямым рендерингом `deko3d` и аппаратным декодированием Tegra NVDEC.

### Стек технологий и зависимости
- Языки и сборка: C++20 (`-Wall -Wextra -Werror -Wno-unknown-pragmas`), C11, CMake >= 3.22, Ninja, devkitA64 / `Switch.cmake`, компилятор шейдеров GLSL `uam`.
- Библиотеки консоли: `libnx`, `deko3d`, `switch-ffmpeg` (`libavcodec`, `libavutil`, `libswscale`, `AV_PIX_FMT_NVTEGRA`), `switch-sdl2`, `switch-sdl2_ttf`, `switch-libopus`, `switch-curl`, `switch-libjpeg-turbo`, `switch-libpng`, `switch-mbedtls`, `switch-zlib`.
- Сторонние модули и патчи: `third_party/protobuf-c`, `third_party/ihslib` (патчи применяются автоматически при конфигурации CMake: `ihslib-high-fps-upgrade.patch`, `ihslib-stability-upgrade.patch`, `ihslib-security-upgrade.patch`, `ihslib-game-icon-upgrade.patch`, `ihslib-pin-retry-upgrade.patch`, `ihslib-switchlink.patch`, `ihslib-asl.patch`).

### Карта репозитория
- `src/main.cpp` — точка входа.
- `src/core/`:
  - `config.hpp` / `config.cpp` — `AppConfig`, `StreamProfile`, `GameProfile`, `SavedHost`, `RecentGame`, `GameShortcut`, сохранение/загрузка, валидация, парсинг MAC, мёртвые зоны стиков.
  - `i18n.hpp` / `i18n.cpp` / `i18n_defaults.inc` / `i18n_legacy.inc` — 8 языков интерфейса (EN, RU, ES, DE, PT, ZH-CN, JA, KO).
  - `logger.hpp` / `logger.cpp` — логирование в файл.
  - `platform.hpp` / `platform.cpp` — вспомогательная интеграция с Horizon OS.
  - `release_updater.hpp` / `release_updater.cpp` — встроенный обновлятор `.nro`.
  - `ui_sounds.hpp` / `ui_sounds.cpp` — процедурный стереосинтезатор звуков UI 48 kHz (9 сигналов: `paid`, `landed`, `drift`, `hail`, `purr`, `perk`, `glide`, `latch`, `boot`; sine/triangle/square, biquad-фильтр, мягкий ограничитель `std::tanh`; без внешних аудиофайлов).
  - `cover_loader.hpp` / `cover_loader.cpp` — загрузка обложек игр (пропорции 616×353).
  - `game_icon.hpp` / `game_icon.cpp` / `icon_source.cpp` — получение иконок (`https://api.steamcmd.net/v1/info/<appid>`, иконка из стрима, локальные PNG/JPEG/ICO).
  - `shortcut_options.hpp` / `shortcut_options.cpp` — ограничение длины имени (`35` символов), парсинг HEX-цветов, проверка путей изображений.
  - `shortcut_package.hpp` / `shortcut_package.cpp` / `shortcut_template.c` — сборщик 3-NCA форвардера `NSLFWD01`.
  - `shortcut_installer.hpp` / `shortcut_installer.cpp` / `game_shortcuts.hpp` / `game_shortcuts.cpp` — запечатывание и регистрация ярлыков на консоли.
  - `host_keys.hpp`, `telemetry.hpp`.
- `src/stream/`:
  - `steam_client.hpp` / `steam_client.cpp` — жизненный цикл сессии `ihslib`, поиск, сопряжение, Wake-on-LAN, прямой IP / ASL, `NetworkTest`, телеметрия, цикл стрима.
  - `stream_governor.hpp` — контроллер capped-VBR битрейта и динамического разрешения (`StreamGovernor`).
  - `audio_pacer.hpp` — джиттер-буфер и компенсация дрейфа аудио (`AudioPacer`).
- `src/video/`:
  - `video_decoder.hpp` / `video_decoder.cpp` — декодер NVDEC (`switch-ffmpeg`) с выходом `AV_PIX_FMT_NVTEGRA`.
  - `decode_queue_policy.hpp` — политика глубины/возраста очереди сжатых пакетов (`DecodeQueuePolicy`) и восстановление по keyframe.
  - `nal_inspector.hpp` / `nal_inspector.cpp` — инспекция NAL-единиц.
- `src/ui/`:
  - `deko_renderer.hpp` / `deko_renderer.cpp` — swapchain `deko3d`, импорт поверхностей NVDEC, метки времени GPU, отрисовка квадов.
  - `shaders/quad.vert` и `shaders/quad.frag` — GLSL 460 шейдеры, компилируемые через `uam` в `.dksh` и встраиваемые как `sl_quad_vert` / `sl_quad_frag`.
  - `app_ui.hpp` / `app_ui.cpp` / `settings_layout.hpp` / `theme.hpp` — основной интерфейс, настройки, боковое меню в стриме, оверлеи, обработка фокуса.
  - `shortcut_editor.hpp` / `shortcut_editor.cpp` — 3-вкладочный редактор ярлыка (`Icon`, `Name`, `Background`).
- `cmake/` — `prepare_assets.py` (ресурсы RomFS `.rgba` и `icon_256.jpg`), `shortcut_characters.py` (`shortcut_characters.inc`), `EmbedBinary.cmake`.
- `installer/` — `linux_installer.cpp` + `linux_mtp.hpp`, `win_installer.cpp` + `win_mtp.hpp` + `win_strings.hpp`, `cross_installer.go` + `go.mod`, `build_installers.sh`.
- `tests/` — `run_tests.sh`, `test_framework.hpp`, `main.cpp`, `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`.
- `docs/images/` — `main_menu.jpg`, `edit_shortcut_menu.jpg`, `settings_application_page.jpg`, `connecting_to_pc.jpg`.

### Пайплайн сборки (`CMakeLists.txt`)
1. Проверка наличия сабмодулей `third_party/ihslib` и `third_party/protobuf-c`.
2. Применение патчей обновления и полных патчей SwitchLink/ASL к `ihslib`.
3. Генерация `shortcut_characters.inc`, ресурсов RomFS и `icon_256.jpg` Python-скриптами.
4. Компиляция `src/ui/shaders/quad.{vert,frag}` через `uam` в `.dksh` и встраивание в виде C-массивов.
5. Линковка `protobuf-c-static`, `ihslib`, `ihslib-hid-sdl`, `switchlink_core` и `switchlink` (`nx_generate_nacp`, автор `ixenet`, `nx_create_nro`).
6. Цель `switchlink_tests` (`ALL`): запуск `tests/run_tests.sh` (сборка тестового бинарника с `-std=c++20 -O2 -Wall -Wextra -Werror`, линковка выбранных модулей `src/` и `ihslib`, прогон 265 тестов).
7. Цель `switchlink_installers` (`ALL`): запуск `installer/build_installers.sh`, упаковка `dist/SwitchLink-Installer-Linux-x86_64.AppImage`, `dist/SwitchLink-Installer-Windows-x64.exe` и `dist/SwitchLink-Installer-macOS.app.zip` со встроенным `switchlink.nro`.

### Потоки и интеграция с Horizon OS
- Привязка потоков выполняется через `svcSetThreadCoreMask` (например, в `src/stream/steam_client.cpp` вызывается `svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 0x7)`):
  - **Core 0:** главный цикл UI, отправка команд `deko3d`, ожидание VSync, опрос контроллера/IMU/тача, процедурный звук UI.
  - **Core 1:** сборка пакетов `IHSVideo`, восстановление Cauchy RS FEC, `VideoDecoder` (NVDEC), воркер 20-секундного `NetworkTest`.
  - **Core 2:** UDP-сокет `IHSSession`, декодирование стерео Opus 48 kHz, отдельный воркер HD Rumble.
- Настройка буфера приёма UDP в `third_party/ihslib/src/platforms/ihs_udp_posix.c`: broadcast-сокет обнаружения использует `SO_RCVBUF = 32 KB` (для экономии памяти `bsd:u`); медиа-сокет на Switch запрашивает `1 MB` с откатом на `512 KB` / `256 KB`.
- Передача единственного потока `audout`: аудио UI приостанавливается перед началом стрима и возобновляется после выхода, чтобы не конфликтовать с игровым аудио Opus.
- Фокус апплета (`src/ui/app_ui.cpp`): проверка `appletGetFocusState() == AppletFocusState_InFocus` сбрасывает нажатые кнопки, стики, вибрацию и касания при потере фокуса (например, при нажатии HOME).

### Видеоконвейер и шейдеры
- Декодер (`src/video/video_decoder.cpp`): H.264/HEVC через `switch-ffmpeg` в формат `AV_PIX_FMT_NVTEGRA`. Фиксирует `ctx->framerate = AVRational{1000, 1}`, чтобы динамическое масштабирование частот Tegra NVDEC не сбрасывало частоту на минимум.
- Zero-copy импорт (`src/ui/deko_renderer.cpp`): импортирует block-linear поверхности NVDEC (`DkTileSize_TwoGobs`) напрямую как `DkImageFormat_R8_Unorm` (яркость) и `DkImageFormat_RG8_Unorm` (цветность) в `deko3d` без чтения через CPU и без OpenGL/Mesa.
- Режимы фрагментного шейдера (`src/ui/shaders/quad.frag`, GLSL 460):
  - `VideoFilter::Bilinear`: аппаратная билинейная выборка + треугольный (TPDF) dithering (`(n1 - n2) * (0.75 / 255.0)`) против 8-битного бандинга.
  - `VideoFilter::Lanczos2`: 16-tap (4×4) оконная sinc-реконструкция яркости + TPDF dithering.
  - `VideoFilter::Lanczos2Sharp`: 16-tap Lanczos2 + контрастно-адаптивное повышение резкости в стиле AMD FidelityFX CAS (`wCas = -0.185 * amp`, ограничение диапазоном соседей `[mn, mx]`) + TPDF dithering.
- Политика очереди декодера (`src/video/decode_queue_policy.hpp`):
  - `requested_fps <= 60`: ёмкость `3` (low-latency) или `8` (обычный); лимит возраста `(low_latency ? 2 : 4) * (34 ms @ 30 FPS | 17 ms @ 60 FPS)`.
  - `requested_fps > 60` (`90`/`120 FPS`): ёмкость `2` (low-latency) или `4` (обычный); бюджет возраста `ceil(periods * 1e9 / clamp(target_fps, 60, 120))`.
  - Восстановление (`recovery_start`): сохраняет только самый свежий непросроченный keyframe и непрерывные зависимые кадры в пределах оставшейся ёмкости.
  - Намеренно пропущенные кадры считаются отдельно от реальных потерь декодирования; рендерер берёт самый свежий декодированный кадр.

### Протокол стриминга, FEC, StreamGovernor и AudioPacer
- Поиск хостов и авторизация: Steam Remote Play (`UDP 27036`) и дополнительное зондирование **AnySteamLink (ASL)** (`UDP 27047`). Поддерживаются отдельный PIN подключения (4–8 цифр) и Wake-on-LAN (`SavedHost::wake_mac`).
- Cauchy Reed-Solomon FEC (`third_party/ihslib/src/session/channels/fec_decoder.c`): `UnreliableFEC` (`type = 11`), арифметика `GF(256)` с примитивным полиномом `0x11d`, восстановление потерянных осколков видео на лету.
- Встроенный 20-секундный `NetworkTest`: нативный тест пропускной способности Steam с наращиванием битрейта и рекомендациями для Handheld и Docked (ограничен `35000 kbps`).
- Телеметрия: `CFrameStatsListMsg` (1 Гц) со статистикой декодирования/загрузки/отображения/потерь для адаптации битрейта на хосте Steam.
- `StreamGovernor` (`src/stream/stream_governor.hpp`):
  - Работает в режиме явного capped-VBR (`kMinBitrateKbps = 3500`).
  - Реагирует исключительно на реальные сетевые потери (`video_missing_packets` / сетевые пропуски аудио), игнорируя просадки VBR при 0% потерь (визуальные новеллы, меню, 2D-игры) и локальный дренаж SDL-буфера.
  - При включённом `dynamic_resolution` шагает по одной ступени вдоль 7-уровневой лестницы 16:9: `2560×1440` → `1920×1080` → `1600×900` → `1408×792` → `1280×720` → `1152×648` → `960×540` (задержка переключения 2500 ms) и поднимается обратно при исчезновении потерь.
  - При выключенном `dynamic_resolution` удерживает чистый нижний порог битрейта для выбранного разрешения и сохраняет пресет качества хоста.
- `AudioPacer` (`src/stream/audio_pacer.hpp`):
  - Удерживает воспроизведение на паузе до набора стартового буфера.
  - Плавно ресэмплирует в пределах `±0.35%` (`±3500 ppm`) за пределами широкой мёртвой зоны (внутри — ровно `1.0`) для компенсации дрейфа тактовых частот ПК и Switch без слышимого плавания тона.
  - Отличает обычные выборки SDL `audren` (`<= 50 ms`) и паузы тишины DTX (`>= 130 ms`) от реального сетевого голодания (`51..129 ms` при 0 байт в очереди).
  - При сильном переполнении (`>= cap_ms`) вставляет перекрёстное затухание (crossfade) на 64 отсчёта вместо жёсткого обрыва.

### Ввод, HD Rumble и модель конфигурации
- Эмуляция контроллера (`third_party/ihslib/src/hid/sdl/`): **Nintendo Switch Pro Controller (`0x057e:0x2009`)** с 6-осевым IMU (гироскоп + акселерометр).
- Воркер HD Rumble (`sdl_hid_write.c`): изолированная сессия сервиса `"hid"` с IPC-командой `206`, отбрасывание устаревших команд вибрации старше `250 ms` (`250000000 ns`), разделение низких/высоких частот для парных Joy-Con и разбор 47-байтовых отчётов DualSense.
- Конфигурация (`src/core/config.hpp`):
  - Раздельные `StreamProfile` для `handheld` и `docked`, плюс переопределения `GameProfile` (`game_profiles`).
  - `ProfilePreset`: `Low`, `Medium`, `High`, `VeryHigh`, `Custom`.
  - `StreamResolution`: `720p` (1280×720), `900p` (1600×900), `1080p` (1920×1080), `1440p` (2560×1440; максимум 60 FPS).
  - `fps`: `30`, `60`, `90`, `120` (для ≤ 1080p).
  - `bitrate_kbps`: `-1` (Auto), `0` (Unlimited / 100M), вручную `2000..50000` (`kRecommendedMaxBitrateKbps = 35000`).
  - `CodecPreference`: `Auto`, `H264`, `HEVC` (по умолчанию `HEVC`).
  - `StreamLaunchMode`: `BigPicture`, `Desktop`.
  - Прочие флаги: `fec_enabled`, `low_latency_video`, `low_latency_audio`, `fast_vsync_input`, `touch_input_enabled`, `auto_reconnect`, `left_stick_deadzone`, `right_stick_deadzone`, `ui_sound_volume`, `stream_volume`, `overlay_enabled`, `language_index` (`kLanguageCount = 8`).

### Ярлыки HOME, автообновлятор и установщики ПК
- Title ID ярлыка самого SwitchLink: `0x010053574c4b2000` (`src/core/shortcut_installer.hpp`).
- Префикс Title ID игровых ярлыков: `0x0100580000000000` (маска `0x000000ffffffe000`, ярлыки сохраняются при удалении из недавних).
- Формат пакета: встроенный 3-NCA plaintext-шаблон `NSLFWD01` (на базе `nx-hbloader`), запечатываемый на устройстве консольными ключами через `splCrypto` и регистрируемый через `ncm` и `ns`.
- Настройки ярлыка: `Icon` (из Steam через `https://api.steamcmd.net/v1/info/<appid>`, иконка из стрима или локальные PNG/JPEG/ICO до 16 MiB начиная с `/switch/switchlink/icons/`; опциональный значок SwitchLink), `Name` (1–35 символов, обязательна буква или цифра), `Background` (до 6 цветов из иконки, пресеты, `#RRGGBB` или авто `Accent`).
- Обновлятор внутри приложения (`src/core/release_updater.hpp`): проверяет последний релиз, скачивает с прогресс-баром (`compute_download_percent`), проверяет заголовки `NRO0` / `ASET` / `NACP` (имя `"SwitchLink"` и точное совпадение версии в `NACP + 0x3060`), сохраняет старый бинарник в `.previous`, заменяет и откатывает при ошибке.
- Установщики ПК (`installer/`):
  - Linux: `SwitchLink-Installer-Linux-x86_64.AppImage` (Type 2 AppImage со встроенными `SDL2` и `libmtp`).
  - Windows: `SwitchLink-Installer-Windows-x64.exe` (нативный автономный Win32/WPD бинарник без прав администратора).
  - macOS: `SwitchLink-Installer-macOS.app.zip` (Universal Binary на Go; без нативного MTP, не тестировался на реальном Mac).
  - Проверенные ОС установщиков: Windows 10 22H2, Windows 11 26H2, Debian 13, CachyOS 261122, Fedora 45.

### Диагностика известных проблем
1. **Сторонние лаунчеры на Linux (Rockstar / EA / Ubisoft), боковой оверлей Steam (`L+R+-`) и режим Desktop:**
   - Лог / симптом: `Unable to capture video: k_ECaptureFailedReasonPipewireRequired` в `streaming_log.txt` Steam.
   - Причина: прямые игры Steam используют хук Vulkan/OpenGL (`GameOverlay_MovieStream`), а дочерние процессы сторонних лаунчеров, композитный оверлей и Desktop требуют `Desktop_MovieStream`, который на современных Linux / Wayland зависит от PipeWire.
   - Решение: запустить `steam -pipewire`, выбрать монитор в портале screen-cast, отметить **Remember / Restore on future sessions** и подтвердить доступ.
2. **Гироскоп (6-осевой IMU) по умолчанию не активен в играх на ПК:**
   - Причина: Steam Input по умолчанию эмулирует Xbox 360 (XInput) без гироскопа, поэтому оставляет `COMMAND_SET_SENSOR_ENABLED=0`.
   - Решение: в **Controller Settings** → **Gyro / Gyro Behavior** назначить гироскоп на **As Mouse** или **As Joystick**, чтобы Steam отправил `COMMAND_SET_SENSOR_ENABLED=1`.

### Автоматические тесты на хосте
- Скрипт: `tests/run_tests.sh` (вызывается автоматически при `cmake --build build-switch`).
- Модули: `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`.
- Результат: **265/265 пройдено** (проверка сохранения конфигурации, i18n/logger, сборки ярлыков и таблиц символов, FEC/NAL/окон пакетов, `AudioPacer`, `StreamGovernor`, проверок безопасности — валидация AES-ключа, constant-time HMAC, защита от underflow коротких кадров, MTU-лимит PingRequest — и контрактов артефактов).

### Благодарности и заимствования из `nsteamlink`
Хотя SwitchLink построен на новой архитектуре C++20/`deko3d` с собственным HEVC-конвейером, шейдерами, `StreamGovernor`, `AudioPacer`, редактором ярлыков и интерфейсом, ряд решений по протоколу и интеграции с Horizon OS был адаптирован из [`nsteamlink`](https://github.com/kxn/nsteamlink) и `STEAMLINK_PROTOCOL_RE.md`:
1. Нативный протокол Steam `NetworkTest` (`network_test = true`, `AuthenticationRequest` без `steamid`, 3× `KeepAlive` + `Heartbeat`, `StartNetworkTest` с `frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`, наращивание `SetTargetBitrate`, тестовые пакеты на канале 3, `CFrameStatsListMsg` на канале 2).
2. Формат `UnreliableFEC` (`type = 11`): 8-байтовый заголовок (`L`, `S`, `m`) и обращение матрицы Cauchy `inv[(m + j) ^ i]` над `GF(256)` (`0x11d`).
3. Телеметрия `CFrameStatsListMsg` (1 Гц) для адаптации битрейта хостом.
4. Архитектура HD Rumble 200 Гц (изолированная сессия `"hid"`, IPC-команда `206`, сброс устаревших кадров > 250 ms, разделение Joy-Con, разбор 47-байтовых отчётов DualSense).
5. Шаблон установщика ярлыков HOME (`NSLFWD01` 3-NCA вокруг `nx-hbloader`, запечатывание AES-XTS через `splCrypto`, регистрация в `ncm`/`ns`).
6. Жизненный цикл фокуса апплета и сброс мультитача при потере `AppletFocusState`.

Прочие основные библиотеки: [`ihslib`](https://github.com/mariotaku/ihslib) (Mariotaku), [`deko3d`](https://github.com/devkitPro/deko3d) (fincs), [`libnx`](https://github.com/switchbrew/libnx) и `switch-ffmpeg` (`NVTEGRA`) (devkitPro и averne), [`protobuf-c`](https://github.com/protobuf-c/protobuf-c), [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).

</details>
