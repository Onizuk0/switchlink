<p align="center">
  <img src="assets/ico_512x512.png" alt="SwitchLink Logo" width="112" height="112">
</p>

<h1 align="center">SwitchLink</h1>

<p align="center">
  <b>Nintendo Switch 向け Steam Remote Play クライアント</b> — Steam から直接ストリーミングし、ゲームごとに設定して HOME メニューからすぐ起動できます。
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-v1.7.0--alpha-f59e0b?style=flat-square" alt="バージョン v1.7.0-alpha">
  <img src="https://img.shields.io/badge/platform-Nintendo%20Switch-e60012?style=flat-square" alt="Nintendo Switch">
  <img src="https://img.shields.io/badge/host-Steam%20Remote%20Play-1b2838?style=flat-square" alt="Steam Remote Play">
  <img src="https://img.shields.io/badge/languages-8-64748b?style=flat-square" alt="8言語">
</p>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="README.ru.md">Русский</a> ·
  <a href="README.es.md">Español</a> ·
  <a href="README.de.md">Deutsch</a> ·
  <a href="README.pt.md">Português</a> ·
  <a href="README.cn.md">中文 (简体)</a> ·
  <b>日本語</b> ·
  <a href="README.kr.md">한국어</a>
</p>

<p align="center">
  <a href="../../releases"><b>ダウンロード</b></a> ·
  <a href="#install">インストール</a> ·
  <a href="#comparison">比較</a> ·
  <a href="#build">ビルド</a> ·
  <a href="#ai-reference">技術リファレンス（AI）</a>
</p>

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink メインメニュー" width="840">
</p>

> **補足：** SwitchLink は AI の支援を受けて開発されていますが（vibecoded）、**実機の Nintendo Switch で手動テストしています**。さらに毎回のビルドで **件の自動テスト** が実行されます。

---

## Bridge で外出先からプレイ

**Bridge はアルファテスト中です。** [Releases](../../releases) から `v1.7.0-alpha` をインストールしてください。旧版の更新機能で見つかるのは安定版のみです。自宅の LAN では Steam だけで遊べます。

1. 自宅の LAN で Steam の配信を一度開始します。同じ PC で [SwitchLink Bridge](https://github.com/Onizuk0/switchlink_bridge/releases) を開き、ペアリングコードを取得します。
2. Switch で **設定 → ネットワークとPC → Bridge → PC を接続** を開きます。注意事項を読み、**L/R** で PC を選択して **ペアリング** を押します。32 文字を順にスペースなしで入力してください。
3. PC がスリープしないようにして、Steam と Bridge を起動したままにします。ゲーム開始時に LAN 内を検索し、見つからない場合は UDP で直接接続を試みます。NAT や UDP の制限により接続できない場合があります。

Bridge 画面では登録済みの PC と LAN 内の Steam の検出状況を確認できます。**LAN で Bridge をテスト** でローカルのトンネルを確認できます。外部接続は別のネットワークで **Internet · Bridge** の表示を確認してください。**解除** しても Steam のペアリングは残ります。

**設定 → このアプリについて** にバージョン、コミットハッシュ、リポジトリ、[Telegram](https://t.me/truesigma15) と [GitHub Issues](https://github.com/Onizuk0/switchlink/issues) の QR コードがあります。**SwitchLinkを更新** は番号を比較し、同じ番号なら `vX.Y.Z-alpha` < `vX.Y.Z-beta` < `vX.Y.Z` の順に扱います。テスト版のダウンロードは **A** で承認、**B** でキャンセルできます。

---

## SwitchLink を作った理由

最初は [`nsteamlink`](https://github.com/kxn/nsteamlink) を使っていて、ほぼすべてに満足していましたが、H.264 にしか対応していませんでした。もう少し欲張って Moonlight も試しましたが、Moonlight には Sunshine が必要で、設定がずっと難しく Linux では扱いづらいうえに、自分の環境では画質にも満足できませんでした。そこで、通常の Steam にそのままつながり、欲しかったコーデック・操作性・仕上がりを備えた SwitchLink を作りました。

---

## 主な機能

- **Steam Remote Play に直接接続** — ローカルネットワーク上の通常 Steam とペアリング（任意の Wake-on-LAN、IP 直接入力、AnySteamLink にも対応）。
- **H.264 / HEVC ハードウェアデコード** — Tegra NVDEC と `deko3d` で描画し、**720p / 900p / 1080p**（30/60/90/120 FPS）とドック時 **1440p**（30/60 FPS）に対応。
- **ゲームごとの画質プロファイル** — タイトルごとに**携帯モード**と**ドックモード**の設定を個別に保存。
- **HOME メニューショートカットとエディター** — SwitchLink 本体や最近遊んだゲームを Switch の HOME メニューに追加し、アイコン・名前・バッジ・背景色を本体上で編集可能。
- **20 秒ネットワークテスト** — 回線を診断し、携帯・ドック両モード向けの設定を推奨。
- **配信中のリアルタイム操作** — スケーリングフィルター（`Bilinear`、`Lanczos2`、`Lanczos2 + CAS`）、統計オーバーレイ、音声バッファ、タッチ入力、ゲーム終了、切断をその場で切り替え。
- **ジャイロ & HD 振動** — Steam Input には Switch Pro コントローラーとして認識され、スティックのデッドゾーンやメニュー／配信の個別音量調整に対応。
- **手軽なメンテナンス** — ポータブル PC インストーラー、アプリ内 `.nro` アップデーター（`Update SwitchLink`）、8 言語の UI 切り替えに対応。

### ゲームを HOME メニューに直接ピン留め

一度遊んだゲームは、PC 側ツールなしで「最近のゲーム」リストからそのまま Nintendo Switch の HOME メニュー用ショートカットにできます。ゲーム上で **`X`** を押すと、アイコン（Steam のアートワークまたは SD カードの PNG/JPEG/ICO）、名前、SwitchLink バッジの表示有無、アイコンから抽出した色やプリセット・HEX 指定の背景色を選べます。

<p align="center">
  <img src="docs/images/edit_shortcut_menu.jpg" alt="ゲームショートカットエディター" width="760">
</p>

### すっきりした設定画面と内蔵アップデート

**`+`** を押すと、画質、ネットワークと PC（Wake-on-LAN 含む）、アプリ設定を調整できます。8 言語の切り替え、メニュー音と配信音の個別調整、スティックのデッドゾーン、SwitchLink 本体の HOME 追加、ログ削除、そして **Update SwitchLink** からの最新版インストールまで一か所で完結します。

<p align="center">
  <img src="docs/images/settings_application_page.jpg" alt="アプリ設定" width="760">
</p>

---

## ここが便利

- **PC 側に余計なサーバーが不要** — Linux でも Windows でも Sunshine を組まずに、普段の Steam のまま使えます。
- **本体だけで完結するショートカット** — 外部のフォワーダー作成ツールなしで最近の Steam ゲームを HOME タイル化できます。
- **ゲーム・モード別に自動記憶** — 携帯でもドックでも、タイトルごとに好みの設定をそのまま呼び出せます。
- **導入も更新もラクラク** — DBI MTP でつないで **Install** を押すだけ。以降はアプリ内から更新できます。

---

<a id="comparison"></a>

## 比較

| 機能 | **SwitchLink v1.7.0-alpha** | [Moonlight-Switch 1.5.0](https://github.com/XITRIX/Moonlight-Switch) | [nsteamlink](https://github.com/kxn/nsteamlink/blob/main/README.md) |
| :--- | :--- | :--- | :--- |
| **PC ホスト** | **Steam Remote Play** | Sunshine / GameStream | Steam Remote Play |
| **HOME のゲーム起動** | **Switch 本体で直接作成** | NSP フォワーダー（PC 作成） | クライアント起動のみ |
| **ショートカット編集** | **アイコン・名前・背景色** | PC 用生成ツール | — |
| **画質プロファイル** | **ゲーム別 · 携帯 / ドック** | 解像度・FPS・ビットレート | 自動 720p / 1080p |
| **映像とモード** | **H.264 / HEVC · 最大 1440p, 30–120 FPS** | H.264 / HEVC · 720p / 1080p, 30/60 FPS | H.264 · 720p / 1080p, ≤ 60 FPS |
| **フィルター / 通信診断** | **Bilinear / Lanczos2 / CAS · 20秒テスト** | — | テストと推奨設定 |
| **ジャイロ** | **Steam Input 経由 Switch Pro** | Sunshine で DS4 擬似化 (1P) | Steam Input |
| **導入と言語** | **PC インストーラー (DBI MTP) / NRO · 8言語** | HB App Store / NRO · 本体言語 | NRO · 英語 / 中国語 |

<sub>初代 Nintendo Switch を対象としています。ダッシュ（`—`）はリンク先のドキュメントで同等機能が確認できないことを示します。[Moonlight-NX 1.2.0](https://github.com/rock88/moonlight-nx) は旧来の GameStream クライアントです（720p/1080p、30/60 FPS、NRO）。</sub>

---

<a id="install"></a>

## インストール

### 方法 1: ポータブル PC インストーラー（Windows / Linux）

[**Releases**](../../releases) からお使いの OS 用インストーラーをダウンロードしてください：
- **Windows:** `SwitchLink-Installer-Windows-x64.exe` — ダブルクリックで起動（管理者権限は不要）。
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage` — `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage`（`sudo` なし）を実行してから起動。

1. インストーラーで言語を選び **Next** をクリック。
2. Switch を USB 接続し、**hbmenu** → **DBI** → **`Run MTP responder`** を開く（または Hekate USB Mass Storage / カードリーダーで SD カードをマウント）。
3. **Nintendo Switch detected!** が表示されたら **Install** をクリック（`SD:/switch/switchlink/switchlink.nro`）。
4. SwitchLink を起動し、メイン画面で **`-`** を押して HOME メニューに追加します。

### 方法 2: 手動インストール（`.nro`）

macOS では以下の手順で手動インストールしてください。Hekate USB Mass Storage を使って USB 経由で SD カードをマウントするか、カードリーダーを使用できます。

1. [**Releases**](../../releases) から `switchlink.nro` をダウンロード。
2. `sdmc:/switch/switchlink/switchlink.nro` にコピー。
3. 任意のゲーム起動時に **`R`** を押し続けてフルメモリモードの **Homebrew Menu** を開き、SwitchLink を起動（**`-`** で HOME ショートカットを作成）。

> **おすすめの初期設定：** 定格動作では **1080p @ 60 FPS**、**30–35 Mbps** または **Auto** ビットレートが無難です。`90/120 FPS` と `1440p` は高負荷なオプションです（Switch 本体の画面は 60 Hz）。

### 初回接続とショートカットキー

1. Steam で **Remote Play** を有効にし、両機器を同じローカルネットワークに接続して SwitchLink で PC を選びます（`Y` で再検索、`X` で IP 手動入力）。
2. Switch に表示される PIN を PC の Steam に入力します（別途 4〜8 桁の接続 PIN が求められた場合は Switch 側に入力）。

| 操作 | 動作 |
| :--- | :--- |
| **`-`** *（メイン画面）* | HOME メニューに SwitchLink ショートカットを追加 / 更新 |
| **`L + R + +`** *（配信中）* | SwitchLink サイドメニューを開く（フィルター、統計、音声バッファ、タッチ、終了/切断） |
| **`L + R + -`** *（配信中）* | Steam Big Picture オーバーレイを開閉 |

<details>
<summary><b>よくあるトラブル対処</b>（Linux 画面キャプチャ、Steam Input ジャイロ）</summary>

- **Linux で外部ランチャー（Rockstar / EA / Ubisoft）・デスクトップモード・Steam サイドオーバーレイが真っ暗：** `steam -pipewire` で Steam を起動し、共有ダイアログでモニターを選択して **Remember / Restore on future sessions** にチェックを入れ **Share** を押してください。
- **PC ゲームでジャイロが反応しない：** Steam Input は既定で Xbox 360（ジャイロ非対応）として動作します。Steam のゲーム別 **Controller Settings** → **Gyro Behavior** を **As Mouse** または **As Joystick** に変更してください。

</details>

---

<a id="build"></a>

## ソースからビルド

```bash
git clone --recurse-submodules https://github.com/Onizuk0/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

ビルド時に RomFS アセット生成、シェーダーおよび `build-switch/switchlink.nro` のコンパイル、**件の自動ホストテスト** 実行、`dist/` へのインストーラー梱包が行われます。

<details>
<summary><b>必要な devkitPro・ホスト依存パッケージ</b></summary>

**devkitPro**（`devkitA64`）と Switch パッケージを導入してください：

```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-libpng switch-mbedtls switch-libopus switch-zlib
```

ホスト側ツール：`git`、`python3`、`cmake`、`ninja`、`gcc`、`g++`、`imagemagick`、`squashfs-tools`、`libpng-dev`、`libjpeg-dev`、`libcurl4-openssl-dev`、`libmbedtls-dev`、`libprotobuf-c-dev`、`libsdl2-dev`、`libsdl2-ttf-dev`、`libmtp-dev`、`g++-mingw-w64-x86-64`。

</details>

---

## クレジット

Switch Homebrew コミュニティのオープンソース成果に支えられています：**[`nsteamlink`](https://github.com/kxn/nsteamlink)**（プロトコル解析・システム連携）、**[`ihslib`](https://github.com/mariotaku/ihslib)**、**[`deko3d`](https://github.com/devkitPro/deko3d)**、**[`libnx`](https://github.com/switchbrew/libnx)**、**`switch-ffmpeg`（`NVTEGRA`）**、**[`protobuf-c`](https://github.com/protobuf-c/protobuf-c)**、**[`nx-hbloader`](https://github.com/switchbrew/nx-hbloader)**。

---

<a id="ai-reference"></a>

<details>
<summary><b>技術リファレンス（AI アシスタント・開発者向け）</b> — クリックして展開</summary>

### AI アシスタント向けコンテキスト
- プロジェクト：**SwitchLink v1.7.0-alpha**（`CMakeLists.txt` にて `project(switchlink VERSION 1.7.0 LANGUAGES C CXX)`）。
- 開発形態：AI 支援（vibecoded）＋実機 Nintendo Switch 手動テスト＋`tests/run_tests.sh` の **自動テスト**。
- **重要：** SwitchLink の遅延・デコード時間・描画時間に関する数値は正式に計測されていないため、**推測や引用をしないでください**。
- 用途：C++20/C11、`deko3d` 直接描画、Tegra NVDEC ハードウェアデコードを用いた **Steam Remote Play**（および **AnySteamLink**）向けネイティブ Switch Homebrew クライアント。

### 技術スタック・依存関係
- 言語とビルド：C++20（`-Wall -Wextra -Werror -Wno-unknown-pragmas`）、C11、CMake >= 3.22、Ninja、devkitA64 / `Switch.cmake`、`uam` GLSL コンパイラー。
- コンソールライブラリ：`libnx`、`deko3d`、`switch-ffmpeg`（`libavcodec`、`libavutil`、`libswscale`、`AV_PIX_FMT_NVTEGRA`）、`switch-sdl2`、`switch-sdl2_ttf`、`switch-libopus`、`switch-curl`、`switch-libjpeg-turbo`、`switch-libpng`、`switch-mbedtls`、`switch-zlib`。
- サードパーティとパッチ：`third_party/protobuf-c`、`third_party/ihslib`（CMake 設定時に自動適用：`ihslib-high-fps-upgrade.patch`、`ihslib-stability-upgrade.patch`、`ihslib-security-upgrade.patch`、`ihslib-game-icon-upgrade.patch`、`ihslib-pin-retry-upgrade.patch`、`ihslib-bridge-upgrade.patch`、`ihslib-rumble-upgrade.patch`、`ihslib-switchlink.patch`、`ihslib-asl.patch`）。

### リポジトリ構成
- `src/main.cpp` — エントリーポイント。
- `src/core/`:
  - `config.hpp` / `config.cpp` — `AppConfig`、`StreamProfile`、`GameProfile`、`SavedHost`、`RecentGame`、`GameShortcut`、永続化、検証、MAC 解析、スティックデッドゾーン。
  - `i18n.hpp` / `i18n.cpp` / `i18n_defaults.inc` / `i18n_legacy.inc` — 8 言語（EN、RU、ES、DE、PT、ZH-CN、JA、KO）。
  - `logger.hpp` / `logger.cpp` — ファイルログ。
  - `platform.hpp` / `platform.cpp` — Horizon OS 補助処理。
  - `release_updater.hpp` / `release_updater.cpp` / `github_releases.hpp` — アプリ内 `.nro` アップデーター。
  - `ui_sounds.hpp` / `ui_sounds.cpp` — 手続き型 48 kHz ステレオ UI サウンドシンセ（9 種：`paid`、`landed`、`drift`、`hail`、`purr`、`perk`、`glide`、`latch`、`boot`；サイン/三角/矩形波、Biquad フィルター、`std::tanh` リミッター；外部音声ファイル不要）。
  - `cover_loader.hpp` / `cover_loader.cpp` — カバー取得（616×353 比率）。
  - `game_icon.hpp` / `game_icon.cpp` / `icon_source.cpp` — アイコン取得（`https://api.steamcmd.net/v1/info/<appid>`、配信中アイコン、ローカル PNG/JPEG/ICO）。
  - `shortcut_options.hpp` / `shortcut_options.cpp` — 名前長上限（`35` 文字）、HEX 解析、パス検証。
  - `shortcut_package.hpp` / `shortcut_package.cpp` / `shortcut_template.c` — `NSLFWD01` 3-NCA フォワーダー生成。
  - `shortcut_installer.hpp` / `shortcut_installer.cpp` / `game_shortcuts.hpp` / `game_shortcuts.cpp` — 実機での封止と登録。
  - `host_keys.hpp`、`telemetry.hpp`。
- `src/stream/`:
  - `steam_client.hpp` / `steam_client.cpp` — `ihslib` セッション管理、検出、ペアリング、Wake-on-LAN、直接 IP / ASL、`NetworkTest`、テレメトリ、配信ループ。
  - `stream_governor.hpp` — capped-VBR ビットレート & 動的解像度制御（`StreamGovernor`）。
  - `audio_pacer.hpp` — ジッターバッファ & ドリフトリサンプラー（`AudioPacer`）。
- `src/video/`:
  - `video_decoder.hpp` / `video_decoder.cpp` — `AV_PIX_FMT_NVTEGRA` 出力の NVDEC デコーダー（`switch-ffmpeg`）。
  - `decode_queue_policy.hpp` — 圧縮パケットキューの深さ/経過時間制限（`DecodeQueuePolicy`）とキーフレーム復旧。
  - `nal_inspector.hpp` / `nal_inspector.cpp` — NAL 検査。
- `src/ui/`:
  - `deko_renderer.hpp` / `deko_renderer.cpp` — `deko3d` スワップチェーン、NVDEC サーフェス取り込み、GPU タイムスタンプ、クアッド描画。
  - `shaders/quad.vert` & `shaders/quad.frag` — GLSL 460 を `uam` で `.dksh` 化し `sl_quad_vert` / `sl_quad_frag` として埋め込み。
  - `app_ui.hpp` / `app_ui.cpp` / `settings_layout.hpp` / `theme.hpp` — メイン UI、設定、サイドメニュー、オーバーレイ、フォーカス制御。
  - `shortcut_editor.hpp` / `shortcut_editor.cpp` — 3 タブエディター（`Icon`、`Name`、`Background`）。
- `cmake/` — `prepare_assets.py`（RomFS `.rgba` & `icon_256.jpg`）、`shortcut_characters.py`（`shortcut_characters.inc`）、`EmbedBinary.cmake`。
- `installer/` — `linux_installer.cpp` + `linux_mtp.hpp`、`win_installer.cpp` + `win_mtp.hpp` + `win_strings.hpp`、`build_installers.sh`。
- `tests/` — `run_tests.sh`、`test_framework.hpp`、`main.cpp`、`test_client.cpp`、`test_config.cpp`、`test_i18n_logger.cpp`、`test_video_fec.cpp`、`test_shortcuts.cpp`、`test_artifacts_contracts.cpp`、`test_stability.cpp`、`test_bridge.cpp`、`test_release.cpp`、`test_settings.py`。
- `docs/images/` — `main_menu.jpg`、`edit_shortcut_menu.jpg`、`settings_application_page.jpg`、`connecting_to_pc.jpg`。

### ビルドパイプライン（`CMakeLists.txt`）
1. `third_party/ihslib` と `third_party/protobuf-c` サブモジュールの確認。
2. `ihslib` へのアップグレードおよび SwitchLink/ASL パッチ適用。
3. Python による `shortcut_characters.inc`、RomFS アセット、`icon_256.jpg` の生成。
4. `uam` で `src/ui/shaders/quad.{vert,frag}` を `.dksh` にコンパイルし C 配列として埋め込み。
5. `protobuf-c-static`、`ihslib`、`ihslib-hid-sdl`、`switchlink_core`、`switchlink` をリンク（`nx_generate_nacp`、作者 `ixenet`、`nx_create_nro`）。
6. `switchlink_tests`（`ALL`）：`tests/run_tests.sh` を実行（`-std=c++20 -O2 -Wall -Wextra -Werror`）。
7. `switchlink_installers`（`ALL`）：`installer/build_installers.sh` により `dist/SwitchLink-Installer-Linux-x86_64.AppImage` と `dist/SwitchLink-Installer-Windows-x64.exe` を生成。

### スレッド設計と Horizon OS 連携
- `svcSetThreadCoreMask` によるコア固定（例：`src/stream/steam_client.cpp` の `svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 0x7)`）：
  - **Core 0：** UI ループ、`deko3d` 発行、VSync 待機、コントローラー/IMU/タッチ取得、手続き型 UI 音。
  - **Core 1：** `IHSVideo` 再構築、Cauchy RS FEC 復旧、`VideoDecoder`（NVDEC）、20 秒 `NetworkTest`。
  - **Core 2：** `IHSSession` UDP I/O、Opus 48 kHz ステレオデコード、専用 HD 振動ワーカー。
- UDP 受信バッファ（`third_party/ihslib/src/platforms/ihs_udp_posix.c`）：ブロードキャスト探索ソケットは `SO_RCVBUF = 32 KB`（`bsd:u` メモリ節約）。Switch メディアソケットは `1 MB` を要求し、`512 KB` / `256 KB` へフォールバック。
- 単一 `audout` の引き継ぎ：配信開始前に UI 音声を停止し、終了後に再開して Opus 音声との衝突を回避。
- Applet フォーカス制御（`src/ui/app_ui.cpp`）：`appletGetFocusState() == AppletFocusState_InFocus` を監視し、フォーカス喪失時（HOME ボタン等）にボタン・スティック・振動・タッチをリセット。

### 映像パイプラインとシェーダー
- デコーダー（`src/video/video_decoder.cpp`）：`switch-ffmpeg` で H.264/HEVC を `AV_PIX_FMT_NVTEGRA` へ。`ctx->framerate = AVRational{1000, 1}` を固定して Tegra NVDEC の動的クロック低下を防止。
- ゼロコピー取り込み（`src/ui/deko_renderer.cpp`）：NVDEC の block-linear サーフェス（`DkTileSize_TwoGobs`）を `DkImageFormat_R8_Unorm`（輝度）と `DkImageFormat_RG8_Unorm`（色差）として CPU コピーや OpenGL/Mesa なしで `deko3d` へ直接登録。
- フラグメントシェーダー（`src/ui/shaders/quad.frag`、GLSL 460）：
  - `VideoFilter::Bilinear`：ハードウェアバイリニア + TPDF ディザリング（`(n1 - n2) * (0.75 / 255.0)`）。
  - `VideoFilter::Lanczos2`：16 タップ（4×4）窓付き sinc 輝度補間 + TPDF ディザリング。
  - `VideoFilter::Lanczos2Sharp`：16 タップ Lanczos2 + AMD FidelityFX 風 CAS（`wCas = -0.185 * amp`、近傍 `[mn, mx]` クランプ）+ TPDF ディザリング。
- デコードキュー方針（`src/video/decode_queue_policy.hpp`）：
  - `requested_fps <= 60`：容量 `3`（低遅延）または `8`；経過上限 `(low_latency ? 2 : 4) * (34 ms @ 30 FPS | 17 ms @ 60 FPS)`。
  - `requested_fps > 60`（`90`/`120 FPS`）：容量 `2`（低遅延）または `4`；予算 `ceil(periods * 1e9 / clamp(target_fps, 60, 120))`。
  - 復旧（`recovery_start`）：空き容量に収まる最新の未期限切れキーフレームと連続依存フレームのみ保持。
  - 意図的スキップはデコードドロップと分けて計測し、レンダラーは最新のデコード済みフレームを表示。

### [SwitchLink Bridge · SLB1](README.md#switchlink-bridge)

SwitchLink Bridge のインターネット直接接続は実験段階です。PC 側は別プロジェクトです。

### 配信プロトコル、FEC、StreamGovernor、AudioPacer
- 検出と認証：Steam Remote Play（`UDP 27036`）と **AnySteamLink (ASL)**（`UDP 27047`）プローブ。任意の 4〜8 桁接続 PIN および Wake-on-LAN（`SavedHost::wake_mac`）に対応。
- Cauchy Reed-Solomon FEC（`third_party/ihslib/src/session/channels/fec_decoder.c`）：`UnreliableFEC`（`type = 11`）、原始多項式 `0x11d` 上の `GF(256)` 演算。
- 20 秒ネイティブ `NetworkTest`：ビットレートを段階的に引き上げ、携帯・ドック両プロファイルを推奨（上限 `35000 kbps`）。
- テレメトリ：1 Hz `CFrameStatsListMsg` により Steam ホスト側ビットレート調整へフィードバック。
- `StreamGovernor`（`src/stream/stream_governor.hpp`）：
  - 明示的 capped-VBR モード（`kMinBitrateKbps = 3500`）。
  - 実際のネットワーク損失（`video_missing_packets` / ネットワーク音声破棄）にのみ反応し、0% ロス時の VBR 低下（ノベルゲーム、メニュー、2D）やローカル SDL 消費は無視。
  - `dynamic_resolution` 有効時は 7 段の 16:9 ラダー（`2560×1440` → `1920×1080` → `1600×900` → `1408×792` → `1280×720` → `1152×648` → `960×540`、クールダウン 2500 ms）を 1 段ずつ増減。
  - 無効時は解像度に応じた下限ビットレートとホスト画質プリセットを維持。
- `AudioPacer`（`src/stream/audio_pacer.hpp`）：
  - 初期バッファが溜まるまで再生を一時停止。
  - 広いデッドゾーン外で `±0.35%`（`±3500 ppm`）の範囲に滑らかリサンプリング（内部は厳密に `1.0`）。
  - 通常の SDL `audren` 引き抜き（`<= 50 ms`）や DTX 無音（`>= 130 ms`）と、実ネットワーク飢餓（空キューで `51..129 ms`）を区別。
  - 極端なオーバーフロー（`>= cap_ms`）では 64 サンプルのクロスフェードで接続。

### 入力・HD 振動・設定モデル
- 偽装コントローラー（`third_party/ihslib/src/hid/sdl/`）：**Nintendo Switch Pro Controller（`0x057e:0x2009`）**（6 軸 IMU 付き）。
- HD 振動ワーカー（`sdl_hid_write.c`）：独立 `"hid"` セッション IPC `206`、`250 ms`（`250000000 ns`）超の古い指令を破棄、Joy-Con 帯域分割、47 バイト DualSense レポート解析。
- 設定（`src/core/config.hpp`）：
  - `handheld` / `docked` 別 `StreamProfile`、およびゲーム別 `GameProfile`（`game_profiles`）。
  - `ProfilePreset`：`Low`、`Medium`、`High`、`VeryHigh`、`Custom`。
  - `StreamResolution`：`720p`、`900p`、`1080p`、`1440p`（最大 60 FPS）。
  - `fps`：`30`、`60`、`90`、`120`（≤ 1080p）。
  - `bitrate_kbps`：`-1`（Auto）、`0`（Unlimited / 100M）、手動 `2000..50000`（`kRecommendedMaxBitrateKbps = 35000`）。
  - `CodecPreference`：`Auto`、`H264`、`HEVC`（既定 `HEVC`）。
  - `StreamLaunchMode`：`BigPicture`、`Desktop`。
  - その他：`fec_enabled`、`low_latency_video`、`low_latency_audio`、`fast_vsync_input`、`touch_input_enabled`、`auto_reconnect`、`left_stick_deadzone`、`right_stick_deadzone`、`ui_sound_volume`、`stream_volume`、`overlay_enabled`、`language_index`（`kLanguageCount = 8`）。

### HOME ショートカット・アップデーター・PC インストーラー
- 本体 Title ID：`0x010053574c4b2000`（`src/core/shortcut_installer.hpp`）。
- ゲーム用プレフィックス：`0x0100580000000000`（マスク `0x000000ffffffe000`、履歴削除後も保持）。
- パッケージ：`nx-hbloader` ベースの平文 3-NCA テンプレート `NSLFWD01` を `splCrypto` で実機封止し、`ncm` / `ns` へ登録。
- カスタマイズ：`Icon`（`https://api.steamcmd.net/v1/info/<appid>`、配信アイコン、`/switch/switchlink/icons/` 始点の PNG/JPEG/ICO 最大 16 MiB；バッジ任意）、`Name`（1〜35 文字、英数字必須）、`Background`（抽出最大 6 色、プリセット、`#RRGGBB`、自動 `Accent`）。
- アップデーター（`src/core/release_updater.hpp`）：バージョンとチャンネルの比較、進捗計算（`compute_download_percent`）、`NRO0` / `ASET` / `NACP` 検証（名前 `"SwitchLink"` と `NACP + 0x3060` の semver 一致）、`.previous` バックアップ、アトミック置換とロールバック。
- インストーラー（`installer/`）：
  - Linux：`SwitchLink-Installer-Linux-x86_64.AppImage`（`SDL2`・`libmtp` 同梱 Type 2 AppImage）。
  - Windows：`SwitchLink-Installer-Windows-x64.exe`（管理者不要 Win32/WPD 単体バイナリ）。
  - 検証済み OS：Windows 10 22H2、Windows 11 26H2、Debian 13、CachyOS 261122、Fedora 45。

### 既知問題の技術診断
1. **Linux 外部ランチャー（Rockstar / EA / Ubisoft）、Steam サイドオーバーレイ（`L+R+-`）、Desktop モード：**
   - ログ：`streaming_log.txt` に `Unable to capture video: k_ECaptureFailedReasonPipewireRequired`。
   - 原因：直接起動ゲームは `GameOverlay_MovieStream`（Vulkan/OpenGL）を使う一方、外部ランチャー子プロセス・サイドオーバーレイ・Desktop は PipeWire 必須の `Desktop_MovieStream` に依存。
   - 対処：`steam -pipewire` で起動し、モニター選択後に **Remember / Restore on future sessions** を有効化して共有。
2. **PC ゲームでジャイロ（6 軸 IMU）が既定で無効：**
   - 原因：Steam Input が既定で Xbox 360（XInput）をエミュレートするため `COMMAND_SET_SENSOR_ENABLED=0` のまま。
   - 対処：**Controller Settings** → **Gyro / Gyro Behavior** を **As Mouse** / **As Joystick** に設定（`COMMAND_SET_SENSOR_ENABLED=1`）。

### ホスト自動テスト
- ランナー：`tests/run_tests.sh`（`cmake --build build-switch` で自動実行）。
- モジュール：`test_client.cpp`、`test_config.cpp`、`test_i18n_logger.cpp`、`test_video_fec.cpp`、`test_shortcuts.cpp`、`test_artifacts_contracts.cpp`、`test_stability.cpp`、`test_bridge.cpp`、`test_release.cpp`、`test_settings.py`。

### クレジットと `nsteamlink` からの流用・参考箇所
SwitchLink は独自の C++20/`deko3d` 構成、HEVC パイプライン、シェーダー、`StreamGovernor`、`AudioPacer`、エディター、UI を持ちますが、以下のプロトコル／Horizon OS 設計は [`nsteamlink`](https://github.com/kxn/nsteamlink) と `STEAMLINK_PROTOCOL_RE.md` を参考にしています：
1. ネイティブ Steam `NetworkTest`（`network_test = true`、`steamid` なし `AuthenticationRequest`、3× `KeepAlive` + `Heartbeat`、`StartNetworkTest`：`frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`、`SetTargetBitrate` ランプアップ、チャネル 3 テストパケット、チャネル 2 `CFrameStatsListMsg`）。
2. `UnreliableFEC`（`type = 11`）8 バイトヘッダー（`L`、`S`、`m`）と `GF(256)`（`0x11d`）での Cauchy 逆行列 `inv[(m + j) ^ i]`。
3. 1 Hz `CFrameStatsListMsg` によるホスト側ビットレート適応。
4. 200 Hz HD 振動構成（独立 `"hid"` セッション、IPC `206`、250 ms 超破棄、Joy-Con 分割、47 バイト DualSense レポート解析）。
5. HOME フォワーダーテンプレート（`nx-hbloader` ベース `NSLFWD01` 3-NCA、`splCrypto` AES-XTS 封止、`ncm`/`ns` 登録）。
6. Applet フォーカス遷移と `AppletFocusState` 喪失時のマルチタッチ・入力リセット。

その他の主要ライブラリ：[`ihslib`](https://github.com/mariotaku/ihslib)（Mariotaku）、[`deko3d`](https://github.com/devkitPro/deko3d)（fincs）、[`libnx`](https://github.com/switchbrew/libnx) & `switch-ffmpeg`（`NVTEGRA`）（devkitPro & averne）、[`protobuf-c`](https://github.com/protobuf-c/protobuf-c)、[`nx-hbloader`](https://github.com/switchbrew/nx-hbloader)。

</details>
