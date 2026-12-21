<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="120" height="120">
</p>

<h1 align="center">SwitchLink</h1>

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

# SwitchLink

**SwitchLink** é um cliente homebrew nativo de alto desempenho para Nintendo Switch (`.nro`) voltado ao **Steam Remote Play (In-Home Streaming)**, construído do zero em torno de decodificação **HEVC (H.265)** acelerada por hardware, renderização direta na GPU com **`deko3d` zero-copy**, **Late Latching**, upscaling com **Lanczos2 de 16 taps + AMD FidelityFX CAS**, **FEC Cauchy Reed-Solomon** e uma interface de dashboard moderna no padrão de console. Com o [AnySteamLink](https://github.com/Onizuk0/anysteamlink), também é possível transmitir jogos e aplicativos que não estão na Steam.

> **Nota sobre o Desenvolvimento (Projeto com IA / Vibe-Coded):**
> O SwitchLink é um projeto vibe-coded, desenvolvido iterativamente com o auxílio de IA, aliado à criação de perfis em hardware real no Nintendo Switch (Tegra X1) e protegido por uma suíte automatizada de testes no host com **223 testes rígidos de unidade e de contrato binário**, executados a cada build.

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink Main Menu" width="860">
</p>

---

## Destaques e Desempenho em Hardware Real

Medido em hardware de varejo do Nintendo Switch (Horizon OS, Tegra X1 + Wi-Fi BCM4356 de 5 GHz, com streaming a partir de um host NVIDIA RTX 2080):

- **1080p @ 60 FPS (HEVC, 30–40 Mbps):** decodificação por hardware no NVDEC em **2,4–3,7 ms**, renderização na GPU `deko3d` (Lanczos2 de 16 taps + AMD CAS + dithering) em **~1,3–1,4 ms**, **60,0 FPS** travados sem nenhuma queda de quadros.
- **720p @ 60 FPS (HEVC):** decodificação por hardware no NVDEC em **0,7–1,7 ms**, **60,0 FPS** travados.
- **Suporte a Supersampling:** supersampling **900p / 1080p** no modo Handheld (reduzido para 720p via Lanczos2 de 16 taps) e **1440p** no modo Docked (reduzido para 1080p; até 60 FPS; não recomendado para uso cotidiano).
- Os cartões de jogos preservam a proporção original das capas de **616 × 353**; os cartões de computadores mantêm o tamanho original.

### Streaming com alta taxa de quadros (v1.5.0)

O SwitchLink permite solicitar streams de **30, 60, 90 e 120 FPS** (até 1080p; 1440p é limitado a 30/60 FPS). A tela do Switch continua operando a 60 Hz: uma taxa de streaming mais alta pode fornecer um quadro mais recente a cada atualização e reduzir a latência. Em 90/120 FPS, a fila de decodificação é limitada a quatro pacotes em espera (dois no modo de baixa latência), com um limite de idade que depende da taxa de quadros alvo do host. O renderizador usa o quadro decodificado mais recente e contabiliza os quadros pulados intencionalmente separadamente das perdas reais.

Em um teste preliminar com um cronômetro nas duas telas, filmadas com um Google Pixel 8 em câmera lenta (1/8 da velocidade), foram observados os atrasos de imagem abaixo em relação ao monitor do PC (três medições por modo):

| Modo de streaming | Atraso médio de imagem |
| :--- | ---: |
| 1080p @ 60 FPS | 53,7 ms |
| 1080p @ 120 FPS | 38,7 ms |
| 720p @ 120 FPS | 40,3 ms |

São estimativas da diferença entre as duas telas, e não medições da latência total entre a entrada e a exibição. Os resultados dependem do host, da rede e da carga de decodificação.

### Configurações de streaming recomendadas

- **1080p @ 60 FPS, 30–35 Mbps ou bitrate automático** são as configurações iniciais recomendadas tanto para o modo portátil quanto para o modo dock.
- **90/120 FPS:** modos opcionais para reduzir a latência, com maior carga de decodificação e de rede. Se houver travamentos ou aumento da latência, reduza o bitrate ou volte a 60 FPS. Nos testes a 1080p/120 FPS, a estabilidade a 35 Mbps foi consideravelmente melhor do que com bitrates mais altos.
- **Acima de 35 Mbps:** não recomendado em consoles com frequências de fábrica; valores maiores continuam disponíveis para consoles com overclock, mas podem causar perdas de quadros mesmo em redes rápidas.
- **1440p:** supersampling opcional no dock, não recomendado para uso cotidiano devido à maior carga. A predefinição **Muito alto** agora usa 1080p/60 FPS a 35 Mbps nos dois modos; nenhuma predefinição integrada requer essas configurações exigentes.
- As configurações mostram avisos específicos, descrições completas e um resumo do perfil atual no rodapé. O teste de rede mostra o ping médio e limita o bitrate dos perfis recomendados a 35 Mbps.

---

## Principais Soluções de Engenharia

1. **Pipeline de Vídeo NVDEC -> `deko3d` Zero-Copy (Sem OpenGL / Sem Mesa / Sem Cópias na CPU):**
   - Decodifica H.265 (HEVC) e H.264 (AVC) diretamente em superfícies de hardware `AV_PIX_FMT_NVTEGRA` por meio de `switch-ffmpeg`.
   - Impede que o escalonamento dinâmico de frequência do NVDEC do Tegra reduza o clock para 180 MHz, fixando `ctx->framerate = {1000, 1}`.
   - Importa superfícies block-linear do NVDEC (`DkTileSize_TwoGobs`) diretamente para o `deko3d` (`DkImage` luma `R8_Unorm` + chroma `RG8_Unorm`) sem readback na CPU nem cópias DMA via VIC.
2. **3 Modos Personalizados de Escalonamento e Reconstrução GLSL no `deko3d` (`quad.frag`):**
   - **Bilinear:** amostragem bilinear por hardware com dithering anti-banding.
   - **Lanczos2:** reconstrução de luma por sinc janelado com 16 taps (kernel $4 \times 4$).
   - **Lanczos2 + Sharp (AMD FidelityFX CAS):** combina o Lanczos2 de 16 taps com Contrast-Adaptive Sharpening (realçando dinamicamente texturas de médio contraste e protegendo textos e bordas de alto contraste contra ringing) além de **dithering triangular (TPDF)** para eliminar o banding de cor de 8 bits em gradientes escuros.
3. **Late Latching no VSync e Polling Completo de Entrada a 125–200 Hz:**
   - Em vez de renderizar imediatamente após o VSync e deixar os quadros ociosos na fila da swapchain por ~15 ms, o Core 0 aguarda até **10 ms** em uma variável de condição pelo quadro NVDEC mais recente, imediatamente antes de enviar o passe de GPU `deko3d` de 1,4 ms — reduzindo **7–12 ms** da latência motion-to-photon.
   - Durante a janela de Late Latching, o SwitchLink faz polling de botões, analógicos e da **IMU de 6 eixos (giroscópio + acelerômetro)** a **125–200 Hz**, cortando pela metade a latência de entrada do controle.
4. **Afinidade Estrita de Threads em 3 Núcleos no Horizon OS (`svcSetThreadCoreMask`):**
   - **Core 0:** loop principal da UI, envio de command buffers do `deko3d`, Late Latching no VSync, polling de controle/IMU/touch a 125–200 Hz e áudio procedural da UI.
   - **Core 1:** remontagem de pacotes `IHSVideo`, recuperação FEC Cauchy Reed-Solomon, `VideoDecoder` (worker do NVDEC) e o worker do Network Benchmark de 20 segundos.
   - **Core 2:** I/O do socket UDP do `IHSSession` (`SO_RCVBUF = 1 MB`), decodificação de áudio Opus 48 kHz estéreo e um worker dedicado de **HD Rumble a 200 Hz (5 ms)**.
5. **FEC Cauchy Reed-Solomon (`type = 11`) e Network Benchmark Nativo de 20 Segundos:**
   - O decodificador de matriz Cauchy `GF(256)` completo (polinômio `0x11d`) recupera fragmentos de vídeo UDP perdidos em tempo real, sem aguardar retransmissão da rede.
   - O `NetworkTest` nativo de 20 segundos integrado ao Steam eleva o bitrate do host até o teto físico do chip Wi-Fi do Switch (~48–61 Mbps), amostra RTT/jitter estritamente durante fases sem bufferbloat e recomenda automaticamente os perfis ideais para **Handheld** e **Docked**.
   - Reporta telemetria de quadros em tempo real (`DecodeBegin/End`, `UploadBegin/End`, `Displayed/Dropped`) via `CFrameStatsListMsg`, para que o modo **Auto Bitrate** do Steam se adapte dinamicamente.
6. **Sintetizador de UI Procedural PolyBLEP e Handover de Fluxo Único no `audout`:**
   - Sintetiza 9 efeitos sonoros de UI estéreo a 48 kHz em C++ puro na inicialização, usando osciladores PolyBLEP, filtros passa-baixa biquad, envelopes exponenciais e limitação suave por `tanh` — sem necessidade de nenhum arquivo `.wav`/`.ogg` externo.
   - Suspende automaticamente o dispositivo de áudio da UI antes de entrar em um stream e o retoma na saída, evitando conflitos de fluxo único do `audout` do Horizon OS com o áudio do jogo em Opus de 20 ms (960 amostras).
7. **Instalador de Atalho no Menu HOME do Switch em 1 Clique:**
   - Ao pressionar `[-]` na tela principal, um pacote `NSLFWD01` de 3 NCAs (`0x010053574c4b2000`) é materializado, os cabeçalhos NCA são selados no próprio dispositivo com as chaves do console via `splCrypto`, e o atalho é registrado diretamente no Menu HOME do Nintendo Switch via `ncm` e `ns`.

<p align="center">
  <img src="docs/images/settings_handled_page.jpg" alt="SwitchLink Handheld Settings" width="860">
</p>

---

## Comparação: SwitchLink vs. nsteamlink vs. Moonlight-NX

| Recurso | **SwitchLink** | **nsteamlink** | **Moonlight-NX** |
| :--- | :--- | :--- | :--- |
| **Protocolo de Streaming** | **Steam Remote Play Nativo** (Sem software extra no host) | **Steam Remote Play Nativo** (Sem software extra no host) | **GameStream / Sunshine** (Requer instalar Sunshine/Apollo no PC) |
| **Jogos fora da Steam** | **Sim, com [AnySteamLink](https://github.com/Onizuk0/anysteamlink)** | Sem suporte integrado | Sim, com Sunshine/Apollo |
| **Compatibilidade do host** | Steam e **AnySteamLink** para jogos e aplicativos fora da Steam | Steam | Sunshine/Apollo |
| **Gerenciamento de pareamento** | Esquecer um PC pareado e pareá-lo novamente com um PIN; informe o PIN de conexão do host (4–8 dígitos) quando exigido | Depende da versão | Gerenciado no Sunshine/Apollo |
| **Codecs de Vídeo** | **HEVC (H.265)** e **H.264 (AVC)** via NVDEC do Tegra | Apenas H.264 (AVC) | HEVC (H.265) e H.264 (AVC) via NVDEC do Tegra |
| **Renderer de GPU** | **`deko3d` Zero-Copy Direto** (`AV_PIX_FMT_NVTEGRA`) | `deko3d` Zero-Copy | OpenGL / `deko3d` (depende do branch) |
| **Shaders de Upscaling / Downsampling** | **3 Modos:** Bilinear, **Lanczos2 de 16 taps**, **Lanczos2 + AMD CAS + Dithering TPDF** | Apenas Bilinear | Bilinear |
| **Resoluções de Supersampling** | **720p, 900p, 1080p, 1440p** | 720p, 1080p | 720p, 1080p, 1440p |
| **Perfis Separados para Handheld / Docked** | **Sim** (Troca automática ao acoplar/desacoplar, com 5 presets cada) | Não (Perfil global único) | Não (Perfil ativo único) |
| **Late Latching no VSync e Entrada a 125–200 Hz** | **Sim** (Late Latching de até 10 ms + IMU/botões a 125–200 Hz) | Loop de quadros padrão de 60 Hz | Frame pacing padrão |
| **Menu Lateral ao Vivo no Stream (`L+R++`)** | **Sim** (troca de filtro ao vivo, overlay, buffer de áudio, entrada a 125 Hz, sair do jogo) | Não | Apenas overlay de estatísticas |
| **Network Benchmark Visual de 20s** | **Sim** (gráfico de espectro ao vivo + recomendações automáticas de Handheld/Docked) | Teste de rede básico | Sem benchmark visual integrado |
| **Atalho no Menu HOME em 1 Clique (`[-]`)** | **Sim** (instalador no dispositivo via `splCrypto` + `ncm`/`ns`) | Sim | Requer ferramenta externa de forwarder NSP |
| **Instalador de GUI para PC em 1 Clique** | **Sim** (`.AppImage`, `.exe`, `.app` portáteis com suporte a MTP via DBI) | Não | Não |

---

## Créditos e o Que Foi Aproveitado de Outros Projetos

O SwitchLink está apoiado nos ombros da comunidade homebrew do Nintendo Switch e dos esforços de engenharia reversa de código aberto:

### O Que Foi Aproveitado e Adaptado do [`nsteamlink`](https://github.com/kxn/nsteamlink)
Embora o SwitchLink tenha sido escrito do zero, com uma nova arquitetura C++20/deko3d, pipeline HEVC, shaders personalizados e UI, várias soluções críticas de protocolo e de integração com o sistema foram estudadas e adaptadas diretamente do **`nsteamlink`** e de sua documentação de engenharia reversa do protocolo (`STEAMLINK_PROTOCOL_RE.md`):
1. **Especificação do Protocolo `NetworkTest` Nativo do Steam:** handshake com `network_test = true`, `AuthenticationRequest` sem `steamid`, inicialização com $3\times$ `KeepAlive` + `Heartbeat`, `StartNetworkTest` (`frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`), tratamento da subida gradual de `SetTargetBitrate`, recepção dos pacotes de teste no canal 3 e reporte de `CFrameStatsListMsg` no canal 2.
2. **Formato de Transmissão do `UnreliableFEC` (`type = 11`) e Matemática do RS de Cauchy:** layout do cabeçalho FEC de 8 bytes (`L`, `S`, `m`) e inversão da matriz de Cauchy `inv[(m + j) ^ i]` sobre `GF(256)` com polinômio primitivo `0x11d`.
3. **Telemetria `CFrameStatsListMsg` a 1 Hz:** reporte dos estágios dos quadros de vídeo para alimentar a adaptação automática de bitrate do lado do host no Steam.
4. **Arquitetura de HD Rumble a 200 Hz:** uso de uma sessão isolada do serviço `"hid"` com o comando IPC `206`, descarte de quadros de vibração obsoletos com mais de `250 ms`, divisão das frequências baixa e alta entre Joy-Cons emparelhados e análise de relatórios de rumble de 47 bytes do Sony DualSense.
5. **Instalador de Atalho no Menu HOME no Próprio Dispositivo:** estrutura do template `NSLFWD01` de 3 NCAs em texto claro (construída em torno do `nx-hbloader`), selagem de cabeçalho AES-XTS em tempo de execução via `splCrypto` e registro via `ncm` e `ns` (IPC `16`).
6. **Ciclo de Vida de Foco do Applet e Multi-Touch:** redefinição de botões do controle, analógicos, motores de rumble e pontos de toque ativos ao perder o foco (`AppletFocusState`) quando o botão `HOME` do Switch é pressionado.

### Outras Bibliotecas e Ferramentas Essenciais
- **[`ihslib`](https://github.com/mariotaku/ihslib) por Mariotaku:** biblioteca C fundamental para o Steam In-Home Streaming (amplamente estendida no SwitchLink com FEC `type = 11`, `NetworkTest`, ping direto de descoberta de IP, `CQuitRequest` e IMU de 6 eixos/HD Rumble do Switch).
- **[`deko3d`](https://github.com/devkitPro/deko3d) por fincs:** API gráfica de baixo nível para a GPU Maxwell do Nintendo Switch.
- **[`libnx`](https://github.com/switchbrew/libnx) e `switch-ffmpeg` (`NVTEGRA`) por devkitPro e averne:** bibliotecas de sistema do Horizon OS e decodificação NVDEC acelerada por hardware.
- **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c) e [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).**

---

## Guia de Instalação

<p align="center">
  <img src="docs/images/connecting_to_pc.jpg" alt="Connecting to PC" width="860">
</p>

### Método 1: Instalador Portátil de GUI para PC em 1 Clique (Recomendado para Linux e Windows)

Baixe o instalador portátil para o seu sistema operacional na página de [**Releases**](../../releases):
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` (AppImage Type 2 de verdade, com `SDL2` e `libmtp` embutidos — funciona em GNOME, KDE, Hyprland, Cosmic, XFCE etc. sem necessidade de nenhum pacote extra)
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` (binário Win32/WPD nativo e autônomo — sem PowerShell, sem `.NET`, sem necessidade de direitos de administrador)
- **macOS:** `SwitchLink-Installer-macOS.app` *(Universal Binary; **observação:** este instalador não foi testado em hardware macOS real, e o macOS não possui suporte nativo a MTP — o **Método 2 (Instalação Manual do `.nro`)** é fortemente preferível no macOS)*

> **Plataformas de Instalação Testadas e Verificadas:**
> Windows 10 22H2 · Windows 11 26H2 · Debian 13 · CachyOS 261122 · Fedora 45

**Passos:**
1. **Iniciar o instalador:**
   - **Linux:** execute `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage` (com `+x` minúsculo, **sem `sudo`**) e inicie-o com um duplo clique ou `./SwitchLink-Installer-Linux-x86_64.AppImage`.
   - **Windows:** basta dar um duplo clique em `SwitchLink-Installer-Windows-x64.exe` (privilégios de administrador não são necessários).
   - **macOS:** recomenda-se a instalação manual (**Método 2**). Se ainda quiser tentar o `.app`, clique com o botão direito -> **Abrir** (ou execute `xattr -cr SwitchLink-Installer-macOS.app`) e monte o cartão SD do Switch via Hekate USB Mass Storage ou um leitor de cartão SD.
2. Selecionar o idioma desejado na janela do instalador e clicar em **Next**.
3. Conectar o Nintendo Switch ao PC por cabo USB, abrir o **hbmenu** no Switch (o modo Álbum / Applet também funciona), iniciar o **DBI** e selecionar **`Run MTP responder`** (ou montar o cartão SD via Hekate USB Mass Storage / leitor de cartão SD).
4. Quando o indicador verde confirmar **Nintendo Switch detected!**, clicar em **Install** — o instalador cria automaticamente `SD:/switch/switchlink/switchlink.nro`.
5. Iniciar o **SwitchLink** no console e pressionar **`[-]`** na tela principal para adicionar o ícone do **SwitchLink** diretamente ao Menu HOME do Nintendo Switch!

---

### Método 2: Instalação Manual do `.nro`

1. Baixar `switchlink.nro` na página de [**Releases**](../../releases).
2. Copiar `switchlink.nro` para o cartão SD do Nintendo Switch em:
   ```text
   sdmc:/switch/switchlink/switchlink.nro
   ```
3. No Nintendo Switch, manter **`[R]`** pressionado ao iniciar qualquer jogo instalado para abrir o **Homebrew Menu** no modo de memória total (Title Override), e iniciar o **SwitchLink**.
4. *(Opcional)* Pressionar **`[-]`** na tela principal do SwitchLink para instalar um atalho nativo diretamente no Menu HOME do Switch.

---

### Método 3: Compilação a Partir do Código-Fonte

#### Pré-requisitos
Instalar o **devkitPro** (`devkitA64`) com os seguintes pacotes para Switch, além das ferramentas de build no host (`cmake`, `ninja`, `gcc`, `g++`, `go`, `imagemagick`, `squashfs-tools`, `libsdl2-dev`, `libsdl2-ttf-dev`, `libmtp-dev`, `g++-mingw-w64-x86-64`):
```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-mbedtls switch-libopus switch-zlib
```

#### Comando de Build
```bash
git clone --recurse-submodules https://github.com/ixenet/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

Durante `cmake --build build-switch`, o CMake executa automaticamente:
1. Gera os assets RomFS `.rgba` e o `icon_256.jpg` compatível com o Switch a partir de `assets/`.
2. Compila os shaders GLSL (`quad.vert`, `quad.frag`) via `uam` e monta **`build-switch/switchlink.nro`**.
3. Compila e executa a **suíte automatizada de verificação no host com 223 testes** (`tests/run_tests.sh`).
4. Empacota os instaladores portáteis para Linux, Windows e macOS em **`dist/`**, com o `switchlink.nro` recém-compilado embutido.

---

## Controles e Atalhos Durante o Stream

- **`[L] + [R] + [-]` (durante o stream):** abre / fecha o **overlay do Steam Big Picture** no PC host.
- **`[L] + [R] + [+]` (durante o stream):** abre o **menu lateral do SwitchLink durante o stream** (alternar o overlay de desempenho, trocar o filtro de escalonamento entre Bilinear / Lanczos2 / Lanczos2 + Sharp, alternar o buffer de áudio entre 60 ms / 125 ms, alternar o polling de entrada a 125 Hz, alternar o touchscreen, encerrar o jogo de PC em execução ou desconectar).
- **`[-]` (na tela principal do SwitchLink):** instala / atualiza o atalho do SwitchLink no Menu HOME do Nintendo Switch.

---

## Problemas Conhecidos e Soluções

1. **Lançadores de Jogos de Terceiros (ex.: GTA V / Rockstar Launcher), Overlay Lateral do Steam (`[L] + [R] + [-]`) e Modo Desktop em Hosts Linux:**
   - **Sintoma:** em hosts Linux, jogos iniciados por lançadores externos (como *GTA V Enhanced Edition* via Rockstar Games Launcher, EA App ou Ubisoft Connect) podem não exibir vídeo no Switch mesmo depois de a janela do jogo abrir (`Unable to capture video: k_ECaptureFailedReasonPipewireRequired` no `streaming_log.txt` do Steam). Da mesma forma, pressionar `[L] + [R] + [-]` pode não exibir o menu lateral de acesso rápido do Steam Big Picture, e a conexão no modo de inicialização **Desktop** pode falhar ao iniciar o stream de vídeo.
   - **Causa:** jogos diretos do Steam usam hooks de game-overlay Vulkan/OpenGL (`GameOverlay_MovieStream`), que funcionam sem captura de desktop. Porém, jogos gerados como processos filhos de lançadores de terceiros, o overlay lateral compositado do Steam e o modo Desktop dependem do pipeline de captura de desktop/janela do Steam (`Desktop_MovieStream`), que exige PipeWire em sessões Linux / Wayland modernas.
   - **Solução:** iniciar o Steam no PC Linux com a flag `-pipewire`:
     ```bash
     steam -pipewire
     ```
     Selecionar o monitor na caixa de diálogo do portal de screen-cast do sistema, marcar **Remember / Restore on future sessions** e clicar em **Share**. Isso corrige imediatamente os jogos de lançadores de terceiros, o overlay lateral `[L] + [R] + [-]` do Steam e o modo Desktop.

2. **Giroscópio (IMU de 6 Eixos) sem Resposta em Jogos de PC por Padrão:**
   - **Sintoma:** embora o SwitchLink transmita dados completos de giroscópio e acelerômetro de 6 eixos como um **Nintendo Switch Pro Controller (`0x057e:0x2009`)** nativo, a maioria dos jogos de PC não reage à inclinação do console sem configuração adicional.
   - **Causa:** por padrão, o **Steam Input** no PC host emula um **Xbox 360 Controller (XInput)** padrão para os jogos de PC. Como a especificação do controle Xbox 360 não possui eixos de giroscópio, o Steam mantém o sensor desativado (`COMMAND_SET_SENSOR_ENABLED=0`) a menos que o mapeamento de giroscópio seja ativado no perfil do Steam Input do jogo.
   - **Solução:** no Steam do PC, abrir **Controller Settings** do jogo -> **Gyro / Gyro Behavior** e definir o giroscópio como **As Mouse (Gyro to Mouse)** ou **As Joystick**. Depois de mapeado para Mouse ou Joystick no Steam Input, o Steam ativa imediatamente o fluxo do sensor (`COMMAND_SET_SENSOR_ENABLED=1`) e converte o movimento do console em mira suave.
