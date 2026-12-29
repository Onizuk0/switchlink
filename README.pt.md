<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="112" height="112">
</p>

<h1 align="center">SwitchLink</h1>

<p align="center">
  <b>Cliente Steam Remote Play para Nintendo Switch</b> — faça streaming direto do Steam, personalize cada jogo e abra-o direto pelo menu HOME.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-v1.7.0--alpha-f59e0b?style=flat-square" alt="Versão v1.7.0-alpha">
  <img src="https://img.shields.io/badge/platform-Nintendo%20Switch-e60012?style=flat-square" alt="Nintendo Switch">
  <img src="https://img.shields.io/badge/host-Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
  <img src="https://img.shields.io/badge/languages-8-64748b?style=flat-square" alt="8 idiomas">
</p>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="README.ru.md">Русский</a> ·
  <a href="README.es.md">Español</a> ·
  <a href="README.de.md">Deutsch</a> ·
  <b>Português</b> ·
  <a href="README.cn.md">中文 (简体)</a> ·
  <a href="README.jp.md">日本語</a> ·
  <a href="README.kr.md">한국어</a>
</p>

<p align="center">
  <a href="../../releases"><b>Baixar</b></a> ·
  <a href="#install">Instalação</a> ·
  <a href="#comparison">Comparação</a> ·
  <a href="#build">Compilar</a> ·
  <a href="#ai-reference">Referência técnica (IA)</a>
</p>

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="Menu principal do SwitchLink" width="840">
</p>

> **Aviso:** o SwitchLink é feito com ajuda de IA (vibecoded), **mas testado manualmente em um Nintendo Switch real**. Cada compilação também executa **testes automatizados**.

---

## Jogar fora de casa com o Bridge

**O Bridge está em fase alfa.** Instale `v1.7.0-alpha` em [Releases](../../releases). Versões anteriores só encontram atualizações estáveis. Na rede local, basta usar o Steam.

1. Inicie uma transmissão do Steam pela rede local. Abra o [SwitchLink Bridge](https://github.com/Onizuk0/switchlink_bridge/releases) no mesmo PC e solicite um código.
2. Acesse **Configurações → Rede e PC → Bridge → Conectar um PC**. Leia o aviso, selecione o PC com **L/R**, escolha **Emparelhar** e digite os 32 caracteres em ordem, sem espaços.
3. Deixe o PC ligado com o Steam e o Bridge abertos. Ao iniciar o jogo, o SwitchLink procura o PC na rede local e depois tenta uma conexão UDP direta. NAT restrito ou bloqueio de UDP podem impedir a conexão.

O Bridge mostra os PCs pareados e se o Steam está visível na rede local. **Testar Bridge na LAN** verifica o túnel local. Para testar pela internet, mude de rede e procure **Internet · Bridge**. **Desvincular** mantém o pareamento com o Steam.

**Configurações → Sobre** mostra a versão, o hash do commit, o repositório e códigos QR para [Telegram](https://t.me/truesigma15) e [GitHub Issues](https://github.com/Onizuk0/switchlink/issues). **Atualizar SwitchLink** compara os números de versão. Para o mesmo número, `vX.Y.Z-alpha` < `vX.Y.Z-beta` < `vX.Y.Z`. Pressione **A** para baixar uma versão de teste ou **B** para cancelar.

---

## Por que eu criei o SwitchLink

Comecei usando o [`nsteamlink`](https://github.com/kxn/nsteamlink) e gostava de quase tudo nele — exceto que só suportava H.264. Querendo algo melhor, testei o Moonlight, mas o Moonlight exige o Sunshine, que é muito mais difícil de configurar, péssimo no Linux e me entregou uma qualidade de streaming insatisfatória. Então criei o SwitchLink: um cliente que funciona direto com o Steam normal e traz os codecs, controles e acabamento que eu queria.

---

## O que tem dentro

- **Steam Remote Play direto** — pareie com o Steam normal na rede local (com Wake-on-LAN opcional, IP manual e suporte a AnySteamLink).
- **Decodificação por hardware H.264 e HEVC** — usa Tegra NVDEC e renderização via `deko3d` em **720p / 900p / 1080p** (30/60/90/120 FPS) e **1440p** no dock (30/60 FPS).
- **Perfis de qualidade por jogo** — salve ajustes separados para **portátil** e **dock** em cada título.
- **Atalhos e editor no menu HOME** — fixe o SwitchLink ou jogos recentes no HOME do Switch e personalize ícone, nome, selo e cor de fundo direto no console.
- **Teste de rede integrado de 20 segundos** — avalia a conexão e recomenda configurações para ambos os modos.
- **Controles ao vivo durante o stream** — troque filtros (`Bilinear`, `Lanczos2`, `Lanczos2 + CAS`), exiba estatísticas, ajuste o buffer de áudio, alterne o toque na tela, feche o jogo ou desconecte na hora.
- **Giroscópio e HD Rumble** — reconhecido pelo Steam Input como Switch Pro Controller, com zonas mortas dos analógicos e volume separado para menu e stream.
- **Manutenção simples** — instalador portátil para PC, atualizador de `.nro` integrado (`Update SwitchLink`) e 8 idiomas selecionáveis.

### Fixe jogos direto no menu HOME

Depois de jogar uma vez, você pode transformar um jogo recente em um atalho próprio no menu HOME do Nintendo Switch, sem precisar de programa no PC. Pressione **`X`** no jogo para escolher o ícone (do Steam ou PNG/JPEG/ICO do cartão SD), renomear, mostrar ou ocultar o selo do SwitchLink e escolher uma cor de fundo extraída do ícone, de um preset ou em HEX.

<p align="center">
  <img src="docs/images/edit_shortcut_menu.jpg" alt="Editor de atalhos de jogos" width="760">
</p>

### Configurações limpas e atualização integrada

Pressione **`+`** para ajustar qualidade de streaming, rede e PC (incluindo Wake-on-LAN) e opções do app. Alterne entre 8 idiomas, regule separadamente o volume do menu e do stream, ajuste zonas mortas, fixe o próprio SwitchLink no HOME, limpe os logs ou instale novas versões por **Update SwitchLink**.

<p align="center">
  <img src="docs/images/settings_application_page.jpg" alt="Configurações do aplicativo" width="760">
</p>

---

## Por que vale a pena

- **Sem servidor extra no PC** — continue usando o Steam sem ter que configurar o Sunshine no Linux ou Windows.
- **Atalhos feitos no console** — qualquer jogo recente do Steam vira um ícone no HOME sem geradores externos.
- **Ajustado por jogo e modo** — portátil ou dock, cada jogo lembra seu próprio perfil.
- **Instalação e atualização fáceis** — conecte via DBI MTP, clique em **Install** e atualize por dentro do próprio app.

---

<a id="comparison"></a>

## Comparação

| Recurso | **SwitchLink v1.7.0-alpha** | [Moonlight-Switch 1.5.0](https://github.com/XITRIX/Moonlight-Switch) | [nsteamlink](https://github.com/kxn/nsteamlink/blob/main/README.md) |
| :--- | :--- | :--- | :--- |
| **Host no PC** | **Steam Remote Play** | Sunshine / GameStream | Steam Remote Play |
| **Atalhos de jogos no HOME** | **Instalados direto no Switch** | Forwarder NSP (pelo PC) | Apenas atalho do cliente |
| **Editor de atalhos** | **Ícone, nome e cor** | Gerador no PC | — |
| **Perfis de qualidade** | **Por jogo · portátil / dock** | Resolução, FPS e bitrate | Auto 720p / 1080p |
| **Vídeo e modos** | **H.264 / HEVC · até 1440p, 30–120 FPS** | H.264 / HEVC · 720p / 1080p, 30/60 FPS | H.264 · 720p / 1080p, ≤ 60 FPS |
| **Filtros e teste de rede** | **Bilinear / Lanczos2 / CAS · teste 20 s** | — | Teste e recomendações |
| **Giroscópio** | **Switch Pro via Steam Input** | DS4 via Sunshine (J1) | Steam Input |
| **Instalação e idiomas** | **Instalador GUI (DBI MTP) ou NRO · 8 idiomas** | HB App Store ou NRO · idioma do sistema | NRO · EN / ZH |

<sub>Refere-se ao Nintendo Switch original. Um traço (`—`) indica que a documentação vinculada não confirma um recurso equivalente. O [Moonlight-NX 1.2.0](https://github.com/rock88/moonlight-nx) é um cliente GameStream mais antigo (720p/1080p, 30/60 FPS, NRO).</sub>

---

<a id="install"></a>

## Instalação

### Opção 1: Instalador portátil para PC (Windows e Linux)

Baixe o instalador em [**Releases**](../../releases):
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` — dê clique duplo (sem precisar de administrador).
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` — execute `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage` (sem `sudo`) e abra.

1. Escolha seu idioma no instalador e clique em **Next**.
2. Conecte o Switch via USB, abra **hbmenu** → **DBI** → **`Run MTP responder`** (ou monte o SD via Hekate USB Mass Storage / leitor de cartão).
3. Aguarde **Nintendo Switch detected!** e clique em **Install** (`SD:/switch/switchlink/switchlink.nro`).
4. Abra o SwitchLink no console e pressione **`-`** na tela principal para adicioná-lo ao menu HOME.

### Opção 2: Manual (`.nro`)

No macOS, siga as etapas de instalação manual abaixo. Você pode acessar o cartão SD por USB com o Hekate USB Mass Storage ou usar um leitor de cartões.

1. Baixe `switchlink.nro` em [**Releases**](../../releases).
2. Copie para `sdmc:/switch/switchlink/switchlink.nro`.
3. Segure **`R`** ao abrir qualquer jogo para iniciar o **Homebrew Menu** com memória completa e abra o SwitchLink (pressione **`-`** para criar o atalho no HOME).

> **Recomendação inicial:** **1080p @ 60 FPS** com **30–35 Mbps** ou bitrate **Auto** é uma boa base em clocks de fábrica. `90/120 FPS` e `1440p` são modos opcionais de maior carga (a tela do Switch opera em 60 Hz).

### Primeira conexão e controles

1. Ative o **Remote Play** no Steam, coloque os dois dispositivos na mesma rede local e selecione seu PC no SwitchLink (`Y` busca novamente, `X` digita o IP manualmente).
2. Digite no Steam do PC o PIN mostrado no Switch (se o host pedir um PIN de conexão separado de 4–8 dígitos, digite-o no Switch).

| Atalho | Ação |
| :--- | :--- |
| **`-`** *(tela principal)* | Adicionar / atualizar o atalho do SwitchLink no HOME |
| **`L + R + +`** *(no stream)* | Abrir menu lateral do SwitchLink (filtros, estatísticas, buffer de áudio, toque, sair/desconectar) |
| **`L + R + -`** *(no stream)* | Abrir / fechar overlay do Steam Big Picture |

<details>
<summary><b>Soluções comuns</b> (captura no Linux, giroscópio no Steam Input)</summary>

- **Linux — tela preta com launchers de terceiros (Rockstar, EA, Ubisoft), modo Desktop ou overlay lateral do Steam:** inicie o Steam com `steam -pipewire`, escolha seu monitor no portal de captura, marque **Remember / Restore on future sessions** e clique em **Share**.
- **Giroscópio não responde nos jogos de PC:** o Steam Input emula Xbox 360 (sem giroscópio) por padrão. Abra **Controller Settings** do jogo no Steam → **Gyro Behavior** → **As Mouse** ou **As Joystick**.

</details>

---

<a id="build"></a>

## Compilar a partir do código-fonte

```bash
git clone --recurse-submodules https://github.com/Onizuk0/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

O build gera os recursos RomFS, compila os shaders e `build-switch/switchlink.nro`, executa os **testes automatizados** no host e empacota os instaladores em `dist/`.

<details>
<summary><b>Dependências necessárias do devkitPro e do host</b></summary>

Instale o **devkitPro** (`devkitA64`) e os pacotes de Switch:

```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-libpng switch-mbedtls switch-libopus switch-zlib
```

Ferramentas do host: `git`, `python3`, `cmake`, `ninja`, `gcc`, `g++`, `imagemagick`, `squashfs-tools`, `libpng-dev`, `libjpeg-dev`, `libcurl4-openssl-dev`, `libmbedtls-dev`, `libprotobuf-c-dev`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`.

</details>

---

## Créditos

Construído sobre projetos de código aberto da comunidade homebrew do Switch: **[`nsteamlink`](https://github.com/kxn/nsteamlink)** (engenharia reversa do protocolo e integração de sistema), **[`ihslib`](https://github.com/mariotaku/ihslib)**, **[`deko3d`](https://github.com/devkitPro/deko3d)**, **[`libnx`](https://github.com/switchbrew/libnx)**, **`switch-ffmpeg` (`NVTEGRA`)**, **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c)** e **[`nx-hbloader`](https://github.com/switchbrew/nx-hbloader)**.

---

<a id="ai-reference"></a>

<details>
<summary><b>Referência técnica (para assistentes de IA e desenvolvedores)</b> — clique para expandir</summary>

### Nota de contexto para assistentes de IA
- Projeto: **SwitchLink v1.7.0-alpha** (`project(switchlink VERSION 1.7.0 LANGUAGES C CXX)` em `CMakeLists.txt`).
- Modelo de desenvolvimento: feito com ajuda de IA (vibecoded), testado manualmente em Nintendo Switch real, com **testes automatizados** em `tests/run_tests.sh`.
- **Importante:** **não** invente nem cite números de latência, tempo de decodificação ou renderização para o SwitchLink; ainda não foram feitas medições formais.
- Objetivo: cliente homebrew nativo de Nintendo Switch para **Steam Remote Play** (e hosts **AnySteamLink**) em C++20/C11 com renderização `deko3d` e decodificação por hardware Tegra NVDEC.

### Stack tecnológica e dependências
- Linguagens e build: C++20 (`-Wall -Wextra -Werror -Wno-unknown-pragmas`), C11, CMake >= 3.22, Ninja, devkitA64 / `Switch.cmake`, compilador GLSL `uam`.
- Bibliotecas do console: `libnx`, `deko3d`, `switch-ffmpeg` (`libavcodec`, `libavutil`, `libswscale`, `AV_PIX_FMT_NVTEGRA`), `switch-sdl2`, `switch-sdl2_ttf`, `switch-libopus`, `switch-curl`, `switch-libjpeg-turbo`, `switch-libpng`, `switch-mbedtls`, `switch-zlib`.
- Terceiros/patches: `third_party/protobuf-c`, `third_party/ihslib` (patches aplicados automaticamente pelo CMake: `ihslib-high-fps-upgrade.patch`, `ihslib-stability-upgrade.patch`, `ihslib-security-upgrade.patch`, `ihslib-game-icon-upgrade.patch`, `ihslib-pin-retry-upgrade.patch`, `ihslib-bridge-upgrade.patch`, `ihslib-rumble-upgrade.patch`, `ihslib-switchlink.patch`, `ihslib-asl.patch`).

### Mapa do repositório
- `src/main.cpp` — ponto de entrada.
- `src/core/`:
  - `config.hpp` / `config.cpp` — `AppConfig`, `StreamProfile`, `GameProfile`, `SavedHost`, `RecentGame`, `GameShortcut`, persistência, validação, MAC e zonas mortas.
  - `i18n.hpp` / `i18n.cpp` / `i18n_defaults.inc` / `i18n_legacy.inc` — 8 idiomas (EN, RU, ES, DE, PT, ZH-CN, JA, KO).
  - `logger.hpp` / `logger.cpp` — log em arquivo.
  - `platform.hpp` / `platform.cpp` — utilitários de Horizon OS.
  - `release_updater.hpp` / `release_updater.cpp` / `github_releases.hpp` — atualizador `.nro` integrado.
  - `ui_sounds.hpp` / `ui_sounds.cpp` — sintetizador procedural estéreo de 48 kHz (9 efeitos: `paid`, `landed`, `drift`, `hail`, `purr`, `perk`, `glide`, `latch`, `boot`; sine/triangle/square, filtro biquad, limitador `std::tanh`; sem arquivos externos).
  - `cover_loader.hpp` / `cover_loader.cpp` — capas de jogos (proporção 616×353).
  - `game_icon.hpp` / `game_icon.cpp` / `icon_source.cpp` — ícones (`https://api.steamcmd.net/v1/info/<appid>`, ícone do stream, PNG/JPEG/ICO locais).
  - `shortcut_options.hpp` / `shortcut_options.cpp` — limite de título (`35` caracteres), HEX e validação de caminhos.
  - `shortcut_package.hpp` / `shortcut_package.cpp` / `shortcut_template.c` — construtor do forwarder `NSLFWD01` de 3 NCA.
  - `shortcut_installer.hpp` / `shortcut_installer.cpp` / `game_shortcuts.hpp` / `game_shortcuts.cpp` — selagem e registro no console.
  - `host_keys.hpp`, `telemetry.hpp`.
- `src/stream/`:
  - `steam_client.hpp` / `steam_client.cpp` — ciclo de sessão `ihslib`, descoberta, pareamento, Wake-on-LAN, IP direto / ASL, `NetworkTest`, telemetria, loop de stream.
  - `stream_governor.hpp` — controlador capped-VBR de bitrate e resolução dinâmica (`StreamGovernor`).
  - `audio_pacer.hpp` — buffer de jitter e reamostragem de drift (`AudioPacer`).
- `src/video/`:
  - `video_decoder.hpp` / `video_decoder.cpp` — decodificador NVDEC (`switch-ffmpeg`) em `AV_PIX_FMT_NVTEGRA`.
  - `decode_queue_policy.hpp` — política de profundidade/idade da fila (`DecodeQueuePolicy`) e recuperação por keyframe.
  - `nal_inspector.hpp` / `nal_inspector.cpp` — inspeção NAL.
- `src/ui/`:
  - `deko_renderer.hpp` / `deko_renderer.cpp` — swapchain `deko3d`, importação NVDEC, timestamps GPU, renderização de quads.
  - `shaders/quad.vert` e `shaders/quad.frag` — GLSL 460 via `uam` para `.dksh`, embutidos como `sl_quad_vert` / `sl_quad_frag`.
  - `app_ui.hpp` / `app_ui.cpp` / `settings_layout.hpp` / `theme.hpp` — interface principal, ajustes, menu lateral, overlays e foco.
  - `shortcut_editor.hpp` / `shortcut_editor.cpp` — editor de 3 abas (`Icon`, `Name`, `Background`).
- `cmake/` — `prepare_assets.py` (RomFS `.rgba` e `icon_256.jpg`), `shortcut_characters.py` (`shortcut_characters.inc`), `EmbedBinary.cmake`.
- `installer/` — `linux_installer.cpp` + `linux_mtp.hpp`, `win_installer.cpp` + `win_mtp.hpp` + `win_strings.hpp`, `build_installers.sh`.
- `tests/` — `run_tests.sh`, `test_framework.hpp`, `main.cpp`, `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`, `test_bridge.cpp`, `test_release.cpp`, `test_settings.py`.
- `docs/images/` — `main_menu.jpg`, `edit_shortcut_menu.jpg`, `settings_application_page.jpg`, `connecting_to_pc.jpg`.

### Pipeline de build (`CMakeLists.txt`)
1. Verifica submódulos `third_party/ihslib` e `third_party/protobuf-c`.
2. Aplica patches de atualização e patches completos SwitchLink/ASL ao `ihslib`.
3. Gera `shortcut_characters.inc`, assets de RomFS e `icon_256.jpg` via Python.
4. Compila `src/ui/shaders/quad.{vert,frag}` com `uam` para `.dksh` e embute como arrays C.
5. Liga `protobuf-c-static`, `ihslib`, `ihslib-hid-sdl`, `switchlink_core` e `switchlink` (`nx_generate_nacp`, autor `ixenet`, `nx_create_nro`).
6. Alvo `switchlink_tests` (`ALL`): roda `tests/run_tests.sh` (`-std=c++20 -O2 -Wall -Wextra -Werror`).
7. Alvo `switchlink_installers` (`ALL`): roda `installer/build_installers.sh` gerando `dist/SwitchLink-Installer-Linux-x86_64.AppImage` e `dist/SwitchLink-Installer-Windows-x64.exe`.

### Threads e integração com Horizon OS
- Fixação de núcleos via `svcSetThreadCoreMask` (ex.: `svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 0x7)` em `src/stream/steam_client.cpp`):
  - **Core 0:** loop principal da UI, submissão `deko3d`, espera de VSync, polling de controle/IMU/toque e áudio procedural da UI.
  - **Core 1:** remontagem `IHSVideo`, recuperação Cauchy RS FEC, `VideoDecoder` (NVDEC) e `NetworkTest` de 20 s.
  - **Core 2:** socket UDP `IHSSession`, decodificação Opus 48 kHz estéreo e worker dedicado de HD Rumble.
- Buffer UDP (`third_party/ihslib/src/platforms/ihs_udp_posix.c`): descoberta broadcast usa `SO_RCVBUF = 32 KB` (preserva memória `bsd:u`); socket de mídia no Switch tenta `1 MB`, com fallback `512 KB` / `256 KB`.
- Handover único de `audout`: áudio da UI é suspenso antes do stream e retomado ao sair para não colidir com o áudio Opus.
- Foco do applet (`src/ui/app_ui.cpp`): verifica `appletGetFocusState() == AppletFocusState_InFocus` para zerar botões, analógicos, vibração e toques ao perder foco (ex.: botão HOME).

### Pipeline de vídeo e shaders
- Decodificador (`src/video/video_decoder.cpp`): H.264/HEVC via `switch-ffmpeg` para `AV_PIX_FMT_NVTEGRA`. Fixa `ctx->framerate = AVRational{1000, 1}` para evitar queda de clock dinâmico do Tegra NVDEC.
- Importação zero-copy (`src/ui/deko_renderer.cpp`): importa superfícies block-linear NVDEC (`DkTileSize_TwoGobs`) diretamente como `DkImageFormat_R8_Unorm` (luma) e `DkImageFormat_RG8_Unorm` (croma) no `deko3d`, sem cópia por CPU nem OpenGL/Mesa.
- Modos do shader (`src/ui/shaders/quad.frag`, GLSL 460):
  - `VideoFilter::Bilinear`: amostragem bilinear + dithering TPDF (`(n1 - n2) * (0.75 / 255.0)`) contra banding de 8 bits.
  - `VideoFilter::Lanczos2`: reconstrução sinc janelada 16-tap (4×4) em luma + dithering TPDF.
  - `VideoFilter::Lanczos2Sharp`: 16-tap Lanczos2 + nitidez adaptativa estilo AMD FidelityFX CAS (`wCas = -0.185 * amp`, limitada a `[mn, mx]`) + dithering TPDF.
- Política de fila (`src/video/decode_queue_policy.hpp`):
  - `requested_fps <= 60`: capacidade `3` (baixa latência) ou `8`; limite `(low_latency ? 2 : 4) * (34 ms @ 30 FPS | 17 ms @ 60 FPS)`.
  - `requested_fps > 60` (`90`/`120 FPS`): capacidade `2` (baixa latência) ou `4`; orçamento `ceil(periods * 1e9 / clamp(target_fps, 60, 120))`.
  - Recuperação (`recovery_start`): mantém apenas o keyframe mais recente não expirado e quadros dependentes contíguos dentro da capacidade restante.
  - Quadros pulados intencionalmente são contados à parte de perdas de decodificação; o renderizador exibe o quadro mais recente.

### [SwitchLink Bridge · SLB1](README.md#switchlink-bridge)

Conexão direta pela internet com SwitchLink Bridge. O cliente é experimental e o aplicativo de PC é desenvolvido separadamente.

### Protocolo, FEC, StreamGovernor e AudioPacer
- Descoberta e autenticação: Steam Remote Play (`UDP 27036`) e sondagem **AnySteamLink (ASL)** (`UDP 27047`). Suporta PIN opcional (4–8 dígitos) e Wake-on-LAN (`SavedHost::wake_mac`).
- Cauchy Reed-Solomon FEC (`third_party/ihslib/src/session/channels/fec_decoder.c`): `UnreliableFEC` (`type = 11`), `GF(256)` com polinômio `0x11d`.
- `NetworkTest` nativo de 20 s: eleva gradualmente o bitrate e recomenda perfis Handheld e Docked (teto `35000 kbps`).
- Telemetria: `CFrameStatsListMsg` a 1 Hz para adaptação de bitrate no Steam.
- `StreamGovernor` (`src/stream/stream_governor.hpp`):
  - Modo explícito capped-VBR (`kMinBitrateKbps = 3500`).
  - Reage somente a perda real de pacotes (`video_missing_packets` / descartes de áudio de rede), ignorando quedas VBR com 0% de perda (visual novels, menus, 2D) e drenagens locais SDL.
  - Com `dynamic_resolution` ligado: escada 16:9 de 7 degraus (`2560×1440` → `1920×1080` → `1600×900` → `1408×792` → `1280×720` → `1152×648` → `960×540`, cooldown de 2500 ms) com recuperação gradual.
  - Com `dynamic_resolution` desligado: impõe piso limpo de bitrate e preserva o preset de qualidade do host.
- `AudioPacer` (`src/stream/audio_pacer.hpp`):
  - Mantém reprodução pausada até preencher o buffer inicial.
  - Reamostragem suave até `±0.35%` (`±3500 ppm`) fora de uma ampla zona morta (`1.0` exato dentro) para absorver drift sem distorcer o tom.
  - Distingue leituras normais do SDL `audren` (`<= 50 ms`) e pausas DTX (`>= 130 ms`) de falta real de rede (`51..129 ms` com fila vazia).
  - Em overflow extremo (`>= cap_ms`), aplica crossfade de 64 amostras em vez de corte seco.

### Entrada, HD Rumble e configuração
- Emulação (`third_party/ihslib/src/hid/sdl/`): **Nintendo Switch Pro Controller (`0x057e:0x2009`)** com IMU de 6 eixos.
- Worker HD Rumble (`sdl_hid_write.c`): sessão `"hid"` isolada com IPC `206`, descarta frames > `250 ms` (`250000000 ns`), divide frequências para Joy-Con pareados e interpreta relatórios DualSense de 47 bytes.
- Configuração (`src/core/config.hpp`):
  - `StreamProfile` separados para `handheld` e `docked`, além de `GameProfile` por jogo (`game_profiles`).
  - `ProfilePreset`: `Low`, `Medium`, `High`, `VeryHigh`, `Custom`.
  - `StreamResolution`: `720p` (1280×720), `900p` (1600×900), `1080p` (1920×1080), `1440p` (2560×1440; máx. 60 FPS).
  - `fps`: `30`, `60`, `90`, `120` (até 1080p).
  - `bitrate_kbps`: `-1` (Auto), `0` (Unlimited / 100M), manual `2000..50000` (`kRecommendedMaxBitrateKbps = 35000`).
  - `CodecPreference`: `Auto`, `H264`, `HEVC` (padrão `HEVC`).
  - `StreamLaunchMode`: `BigPicture`, `Desktop`.
  - Outros: `fec_enabled`, `low_latency_video`, `low_latency_audio`, `fast_vsync_input`, `touch_input_enabled`, `auto_reconnect`, `left_stick_deadzone`, `right_stick_deadzone`, `ui_sound_volume`, `stream_volume`, `overlay_enabled`, `language_index` (`kLanguageCount = 8`).

### Atalhos HOME, atualizador e instaladores
- Title ID principal: `0x010053574c4b2000` (`src/core/shortcut_installer.hpp`).
- Prefixo dos jogos: `0x0100580000000000` (máscara `0x000000ffffffe000`, sobrevive à remoção dos recentes).
- Formato: template `NSLFWD01` de 3 NCA (`nx-hbloader`), selado no console via `splCrypto` e registrado por `ncm` / `ns`.
- Opções: `Icon` (Steam via `https://api.steamcmd.net/v1/info/<appid>`, ícone do stream ou PNG/JPEG/ICO até 16 MiB partindo de `/switch/switchlink/icons/`; selo opcional), `Name` (1–35 caracteres, exige alfanumérico), `Background` (até 6 cores extraídas, presets, `#RRGGBB` ou `Accent`).
- Atualizador (`src/core/release_updater.hpp`): compara versões e canais, progresso (`compute_download_percent`), verifica `NRO0` / `ASET` / `NACP` (`"SwitchLink"` e semver em `NACP + 0x3060`), backup `.previous`, troca atômica e rollback.
- Instaladores (`installer/`):
  - Linux: `SwitchLink-Installer-Linux-x86_64.AppImage` (Type 2 AppImage com `SDL2` e `libmtp`).
  - Windows: `SwitchLink-Installer-Windows-x64.exe` (Win32/WPD autônomo, sem admin).
  - OS verificados: Windows 10 22H2, Windows 11 26H2, Debian 13, CachyOS 261122, Fedora 45.

### Diagnóstico de problemas conhecidos
1. **Launchers externos no Linux (Rockstar / EA / Ubisoft), overlay lateral (`L+R+-`) e Desktop:**
   - Log: `Unable to capture video: k_ECaptureFailedReasonPipewireRequired` em `streaming_log.txt`.
   - Causa: jogos diretos usam `GameOverlay_MovieStream`; processos filhos, overlay lateral e Desktop dependem de `Desktop_MovieStream` (PipeWire).
   - Correção: rodar `steam -pipewire`, escolher monitor, marcar **Remember / Restore on future sessions** e compartilhar.
2. **Giroscópio (IMU 6 eixos) inativo por padrão:**
   - Causa: Steam Input emula Xbox 360 (XInput) sem giroscópio (`COMMAND_SET_SENSOR_ENABLED=0`).
   - Correção: em **Controller Settings** → **Gyro / Gyro Behavior**, mapear para **As Mouse** ou **As Joystick** (`COMMAND_SET_SENSOR_ENABLED=1`).

### Suíte de testes no host
- Runner: `tests/run_tests.sh` (executado em `cmake --build build-switch`).
- Módulos: `test_client.cpp`, `test_config.cpp`, `test_i18n_logger.cpp`, `test_video_fec.cpp`, `test_shortcuts.cpp`, `test_artifacts_contracts.cpp`, `test_stability.cpp`, `test_bridge.cpp`, `test_release.cpp`, `test_settings.py`.

### Créditos e adaptações de `nsteamlink`
Embora o SwitchLink use arquitetura C++20/`deko3d` própria, pipeline HEVC, shaders, `StreamGovernor`, `AudioPacer`, editor de atalhos e nova UI, vários padrões de protocolo e Horizon OS foram adaptados de [`nsteamlink`](https://github.com/kxn/nsteamlink) e `STEAMLINK_PROTOCOL_RE.md`:
1. Protocolo nativo `NetworkTest` (`network_test = true`, `AuthenticationRequest` sem `steamid`, 3× `KeepAlive` + `Heartbeat`, `StartNetworkTest` com `frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`, rampa `SetTargetBitrate`, canal 3 e `CFrameStatsListMsg` no canal 2).
2. Cabeçalho `UnreliableFEC` (`type = 11`) de 8 bytes (`L`, `S`, `m`) e inversão Cauchy `inv[(m + j) ^ i]` em `GF(256)` (`0x11d`).
3. Telemetria `CFrameStatsListMsg` a 1 Hz.
4. HD Rumble 200 Hz (sessão `"hid"`, IPC `206`, descarte > 250 ms, split Joy-Con, DualSense 47 bytes).
5. Template `NSLFWD01` de 3 NCA (`nx-hbloader`, selagem AES-XTS via `splCrypto`, registro `ncm`/`ns`).
6. Ciclo de foco do applet e reset multitoque em `AppletFocusState`.

Outras bibliotecas: [`ihslib`](https://github.com/mariotaku/ihslib) (Mariotaku), [`deko3d`](https://github.com/devkitPro/deko3d) (fincs), [`libnx`](https://github.com/switchbrew/libnx) e `switch-ffmpeg` (`NVTEGRA`) (devkitPro e averne), [`protobuf-c`](https://github.com/protobuf-c/protobuf-c), [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).

</details>
