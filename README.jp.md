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
  <b>日本語</b> ·
  <a href="README.kr.md">한국어</a>
</p>

# SwitchLink

**SwitchLink** は、ハードウェアアクセラレーションによる **HEVC (H.265)** デコード、**ゼロコピーの `deko3d`** による直接 GPU レンダリング、**Late Latching**、**16 タップ Lanczos2 + AMD FidelityFX CAS** アップスケーリング、**Cauchy Reed-Solomon FEC**、そしてコンソール品質のモダンなダッシュボード UI を中核に据えてゼロから構築された、**Steam Remote Play（In-Home Streaming）** 向けの高性能ネイティブ Nintendo Switch 自作ソフト（`.nro`）クライアントです。 [AnySteamLink](https://github.com/Onizuk0/anysteamlink)を使えば、Steam以外のゲームやアプリもストリーミングできます。

> **開発に関する注記（AI / Vibe-Coded プロジェクト）:**
> SwitchLink は AI の支援を受けながら反復的に開発されたバイブコーディングプロジェクトであり、Nintendo Switch（Tegra X1）上での実機プロファイリングと、ビルドごとに実行される **223 個の厳格なユニットテストおよびバイナリコントラクトテスト**からなる自動ホストテストスイートによって支えられています。

<p align="center">
  <img src="docs/images/main_menu.jpg" alt="SwitchLink Main Menu" width="860">
</p>

---

## ハイライトと実機パフォーマンス

市販の Nintendo Switch 実機（Horizon OS、Tegra X1 + BCM4356 5 GHz Wi-Fi、NVIDIA RTX 2080 搭載ホストからストリーミング）で計測した結果です：

- **1080p @ 60 FPS（HEVC、30～40 Mbps）:** NVDEC によるハードウェアデコードが **2.4～3.7 ms**、`deko3d` GPU レンダリング（16 タップ Lanczos2 + AMD CAS + ディザリング）が **約 1.3～1.4 ms**、フレームドロップゼロで **60.0 FPS** を固定。
- **720p @ 60 FPS（HEVC）:** NVDEC によるハードウェアデコードが **0.7～1.7 ms**、**60.0 FPS** を固定。
- **スーパーサンプリング対応:** **Handheld** モードでは **900p / 1080p** のスーパーサンプリング（16 タップ Lanczos2 で 720p にダウンサンプリング）、**Docked** モードでは **1440p** のスーパーサンプリング（1080p にダウンサンプリング、最大 60 FPS、日常利用には非推奨）に対応。
- ゲームタイルは **616 × 353** のカバー画像の元のアスペクト比を維持し、PC タイルのサイズは変更されません。

### 高フレームレートストリーミング（v1.5.0）

SwitchLink は **30、60、90、120 FPS** のストリーミングを要求できます（1080p まで。1440p は 30/60 FPS に制限されます）。Switch の画面は引き続き 60 Hz で動作しますが、ストリーミングのフレームレートを上げることで、画面更新ごとにより新しいフレームを表示し、遅延を減らせる場合があります。90/120 FPS ではデコードキューを待機中のパケット 4 個（低遅延モードでは 2 個）に制限し、ホストの目標フレームレートに応じてパケットの待機時間にも上限を設けます。レンダラーは最新のデコード済みフレームを使用し、意図的にスキップしたフレームと実際のドロップを別々に集計します。

予備テストでは、両方の画面にタイマーを表示し、Google Pixel 8 の 1/8 倍速スローモーションで撮影しました。PC モニターに対する映像の遅延は以下のとおりです（各モード 3 回測定）。

| ストリーミングモード | 平均映像遅延 |
| :--- | ---: |
| 1080p @ 60 FPS | 53.7 ms |
| 1080p @ 120 FPS | 38.7 ms |
| 720p @ 120 FPS | 40.3 ms |

これは 2 つの画面の表示時刻の差を推定したものであり、入力から表示までの総遅延を測定したものではありません。結果はホスト、ネットワーク、デコード負荷に依存します。

### 推奨ストリーミング設定

- 携帯モードと TV モードのどちらでも、まずは **1080p @ 60 FPS、30～35 Mbps または自動ビットレート**を推奨します。
- **90/120 FPS：** デコードやネットワークへの負荷が増える、遅延低減用のオプションです。カクつきや遅延の増加が見られる場合は、ビットレートを下げるか 60 FPS に戻してください。1080p/120 FPS のテストでは、35 Mbps の方がそれ以上のビットレートより大幅に安定していました。
- **35 Mbps 超：** 標準クロックの本体では非推奨です。より高い値はオーバークロックした本体向けに残していますが、高速なネットワークでもコマ落ちすることがあります。
- **1440p：** TV モードでのオプションのスーパーサンプリング設定です。負荷が高いため日常利用には推奨しません。**最高**プリセットは両モードとも 1080p/60 FPS、35 Mbps になり、内蔵プリセットはこれらの高負荷設定を必要としません。
- 設定画面には高負荷の選択肢ごとの警告、完全な説明、フッターには現在のプロファイルの概要が表示されます。ネットワークテストは平均遅延を表示し、推奨プロファイルのビットレートを 35 Mbps 以下に制限します。

---

## 主要なエンジニアリングソリューション

1. **ゼロコピー NVDEC -> `deko3d` 映像パイプライン（OpenGL 不使用 / Mesa 不使用 / CPU コピーなし）:**
   - `switch-ffmpeg` を介して H.265（HEVC）および H.264（AVC）を `AV_PIX_FMT_NVTEGRA` ハードウェアサーフェスへ直接デコードします。
   - `ctx->framerate = {1000, 1}` を固定することで、Tegra NVDEC の動的周波数スケーリングが 180 MHz まで低下するのを防ぎます。
   - NVDEC のブロックリニアサーフェス（`DkTileSize_TwoGobs`）を、CPU リードバックや VIC DMA コピーなしで `deko3d`（`DkImage` の輝度 `R8_Unorm` ＋ 色差 `RG8_Unorm`）へ直接インポートします。
2. **3 種類の独自 `deko3d` GLSL スケーリング／再構成モード（`quad.frag`）:**
   - **Bilinear:** アンチバンディングディザリング付きのハードウェアバイリニアサンプリング。
   - **Lanczos2:** 真の 16 タップ（$4 \times 4$ カーネル）ウィンドウドシンク輝度再構成。
   - **Lanczos2 + Sharp（AMD FidelityFX CAS）:** 16 タップ Lanczos2 にコントラスト適応シャープニング（中間コントラストのテクスチャを動的に強調しつつ、高コントラストのテキストやエッジのリンギングを抑制）と**三角分布（TPDF）ディザリング**を組み合わせ、暗部グラデーションの 8 ビットカラーバンディングを排除します。
3. **VSync Late Latching と 125～200 Hz の全入力ポーリング:**
   - VSync 直後に即座にレンダリングしてフレームをスワップチェーンキュー内で約 15 ms 遊ばせるのではなく、Core 0 は 1.4 ms の `deko3d` GPU パスを発行する直前に、条件変数上で最大 **10 ms** 待機して最も新しい NVDEC フレームを取得します。これによりモーション・トゥ・フォトンのレイテンシを **7～12 ms** 削減します。
   - Late Latching の待機ウィンドウ中、SwitchLink はボタン、アナログスティック、**6 軸 IMU（ジャイロスコープ＋加速度計）**を **125～200 Hz** でポーリングし、コントローラ入力のレイテンシを半減させます。
4. **Horizon OS における厳格な 3 コアのスレッドアフィニティ（`svcSetThreadCoreMask`）:**
   - **Core 0:** メイン UI ループ、`deko3d` コマンドバッファの発行、VSync Late Latching、125～200 Hz のコントローラ／IMU／タッチポーリング、プロシージャル UI オーディオ。
   - **Core 1:** `IHSVideo` パケットの再構築、Cauchy Reed-Solomon FEC 復元、`VideoDecoder`（NVDEC ワーカー）、20 秒間のネットワークベンチマークワーカー。
   - **Core 2:** `IHSSession` の UDP ソケット I/O（`SO_RCVBUF = 1 MB`）、Opus 48 kHz ステレオオーディオのデコード、専用の **200 Hz（5 ms）HD 振動ワーカー**。
5. **Cauchy Reed-Solomon FEC（`type = 11`）とネイティブ 20 秒ネットワークベンチマーク:**
   - 完全な `GF(256)`（原始多項式 `0x11d`）Cauchy 行列デコーダにより、ネットワーク再送を待たずに失われた UDP 映像シャードをオンザフライで復元します。
   - 内蔵の 20 秒間ネイティブ Steam `NetworkTest` は、ホストのビットレートを Switch の Wi-Fi チップの物理的上限（約 48～61 Mbps）まで引き上げ、バッファブロートの起きていないフェーズで RTT／ジッタを厳密にサンプリングし、最適な **Handheld**／**Docked** プロファイルを自動的に推奨します。
   - `CFrameStatsListMsg` を介してリアルタイムのフレームテレメトリ（`DecodeBegin/End`、`UploadBegin/End`、`Displayed/Dropped`）を報告し、Steam の **Auto Bitrate** モードが動的に適応できるようにします。
6. **プロシージャル PolyBLEP UI シンセサイザーと単一ストリーム `audout` の受け渡し:**
   - 起動時に純粋な C++ で、PolyBLEP オシレーター、バイカッドローパスフィルター、指数エンベロープ、ソフトな `tanh` リミッティングを用いて 9 種類のステレオ 48 kHz UI 効果音を合成します。外部の `.wav`／`.ogg` ファイルは一切不要です。
   - ストリーム開始前に UI オーディオデバイスを自動的に一時停止し、終了時に再開することで、20 ms（960 サンプル）の Opus ゲームオーディオとの Horizon OS `audout` 単一ストリーム競合を回避します。
7. **ワンクリック Switch HOME メニューフォワーダーインストーラー:**
   - メイン画面で `[-]` を押すと、`NSLFWD01` の 3-NCA パッケージ（`0x010053574c4b2000`）を生成し、`splCrypto` を用いて本体のキーで NCA ヘッダーをオンデバイスで封印し、`ncm` と `ns` を介してショートカットを Nintendo Switch の HOME メニューへ直接登録します。

<p align="center">
  <img src="docs/images/settings_handled_page.jpg" alt="SwitchLink Handheld Settings" width="860">
</p>

---

## 比較: SwitchLink vs. nsteamlink vs. Moonlight-NX

| 機能 | **SwitchLink** | **nsteamlink** | **Moonlight-NX** |
| :--- | :--- | :--- | :--- |
| **ストリーミングプロトコル** | **ネイティブ Steam Remote Play**（追加のホストソフト不要） | **ネイティブ Steam Remote Play**（追加のホストソフト不要） | **GameStream / Sunshine**（PC に Sunshine/Apollo のインストールが必要） |
| **Steam以外のゲーム** | **対応。[AnySteamLink](https://github.com/Onizuk0/anysteamlink)経由** | 標準では非対応 | 対応。Sunshine/Apollo経由 |
| **ホストの互換性** | Steam、およびSteam以外のゲームやアプリ向けの **AnySteamLink** | Steam | Sunshine/Apollo |
| **PCとのペアリング管理** | ペアリング済みPCを削除し、PINで再ペアリング可能。ホストが要求する場合は接続PIN（4〜8桁）を入力 | バージョンによる | Sunshine/Apolloで管理 |
| **映像コーデック** | Tegra NVDEC による **HEVC (H.265)** ＆ **H.264 (AVC)** | H.264 (AVC) のみ | Tegra NVDEC による HEVC (H.265) ＆ H.264 (AVC) |
| **GPU レンダラー** | **ダイレクトゼロコピー `deko3d`**（`AV_PIX_FMT_NVTEGRA`） | ゼロコピー `deko3d` | OpenGL / `deko3d`（ブランチ依存） |
| **アップスケーリング／ダウンサンプリングシェーダー** | **3 モード:** Bilinear、**16 タップ Lanczos2**、**Lanczos2 + AMD CAS + TPDF ディザリング** | Bilinear のみ | Bilinear |
| **スーパーサンプリング解像度** | **720p、900p、1080p、1440p** | 720p、1080p | 720p、1080p、1440p |
| **Handheld / Docked 個別プロファイル** | **あり**（ドック接続／切断時に自動切替、各 5 プリセット） | なし（単一のグローバルプロファイル） | なし（単一のアクティブプロファイル） |
| **VSync Late Latching と 125～200 Hz 入力** | **あり**（最大 10 ms の Late Latching ＋ 125～200 Hz の IMU／ボタン） | 標準的な 60 Hz フレームループ | 標準的なフレームペーシング |
| **ストリーミング中のライブサイドメニュー（`L+R++`）** | **あり**（ライブフィルター切替、オーバーレイ、オーディオバッファ、125 Hz 入力、ゲーム終了） | なし | オーバーレイ統計のみ |
| **20 秒ビジュアルネットワークベンチマーク** | **あり**（ライブスペクトラムチャート ＋ Handheld／Docked の自動推奨） | 基本的なネットワークテスト | 内蔵ビジュアルベンチマークなし |
| **ワンクリック HOME メニューショートカット（`[-]`）** | **あり**（オンデバイスの `splCrypto` ＋ `ncm`／`ns` インストーラー） | あり | 外部の NSP フォワーダーツールが必要 |
| **ワンクリック PC GUI インストーラー** | **あり**（DBI MTP 対応のポータブル `.AppImage`、`.exe`、`.app`） | なし | なし |

---

## クレジットと他プロジェクトからの取り込み

SwitchLink は Nintendo Switch 自作ソフトコミュニティと、オープンソースのリバースエンジニアリングの取り組みの成果の上に成り立っています。

### [`nsteamlink`](https://github.com/kxn/nsteamlink) から取り込み・適応したもの
SwitchLink は新しい C++20／deko3d アーキテクチャ、HEVC パイプライン、独自シェーダー、UI を備えてゼロから書かれましたが、いくつかの重要なプロトコルおよびシステム統合のソリューションは **`nsteamlink`** とそのプロトコルリバースエンジニアリング文書（`STEAMLINK_PROTOCOL_RE.md`）から直接研究・適応しています：
1. **ネイティブ Steam `NetworkTest` プロトコル仕様:** `network_test = true` でのハンドシェイク、`steamid` なしの `AuthenticationRequest`、$3\times$ 回の `KeepAlive` ＋ `Heartbeat` による起動、`StartNetworkTest`（`frames=1200, framerate=60, bitrate_kbps=15000, bandwidth_test=true`）、`SetTargetBitrate` のランプアップ処理、チャネル 3 でのテストパケット受信、チャネル 2 での `CFrameStatsListMsg` 報告。
2. **`UnreliableFEC`（`type = 11`）のワイヤーフォーマットと Cauchy RS 演算:** 8 バイトの FEC ヘッダーレイアウト（`L`、`S`、`m`）と、原始多項式 `0x11d` を持つ `GF(256)` 上での Cauchy 行列逆行列 `inv[(m + j) ^ i]`。
3. **1 Hz の `CFrameStatsListMsg` テレメトリ:** Steam のホスト側自動ビットレート適応を駆動するための、映像フレーム各段階の報告。
4. **200 Hz HD 振動アーキテクチャ:** 分離された `"hid"` サービスセッションと IPC コマンド `206` の使用、`250 ms` より古い振動フレームの破棄、ペアの Joy-Con 間での低周波／高周波の分割、47 バイトの Sony DualSense 振動レポートの解析。
5. **オンデバイス HOME メニューショートカットインストーラー:** `NSLFWD01` プレーンテキスト 3-NCA テンプレート構造（`nx-hbloader` を基盤）、`splCrypto` による実行時 AES-XTS ヘッダー封印、`ncm` と `ns`（IPC `16`）による登録。
6. **アプレットフォーカスのライフサイクルとマルチタッチ:** Switch の `HOME` ボタン押下でフォーカス（`AppletFocusState`）を失った際に、コントローラのボタン、スティック、振動モーター、アクティブなタッチポイントをリセット。

### その他の主要ライブラリとツール
- **[`ihslib`](https://github.com/mariotaku/ihslib)（Mariotaku 作）:** Steam In-Home Streaming の基盤となる C ライブラリ（SwitchLink では FEC `type = 11`、`NetworkTest`、直接 IP 検出ピング、`CQuitRequest`、Switch の 6 軸 IMU／HD 振動などで大幅に拡張）。
- **[`deko3d`](https://github.com/devkitPro/deko3d)（fincs 作）:** Nintendo Switch 向けの低レベル Maxwell GPU グラフィックス API。
- **[`libnx`](https://github.com/switchbrew/libnx) ＆ `switch-ffmpeg`（`NVTEGRA`）（devkitPro ＆ averne 作）:** Horizon OS のシステムライブラリと、ハードウェアアクセラレーションによる NVDEC デコード。
- **[`protobuf-c`](https://github.com/protobuf-c/protobuf-c) ＆ [`nx-hbloader`](https://github.com/switchbrew/nx-hbloader).**

---

## インストールガイド

<p align="center">
  <img src="docs/images/connecting_to_pc.jpg" alt="Connecting to PC" width="860">
</p>

### 方法 1: ワンクリックのポータブル PC GUI インストーラー（Linux および Windows で推奨）

お使いの OS 用のポータブルインストーラーを [**Releases**](../../releases) ページからダウンロードしてください：
- **Linux:** `SwitchLink-Installer-Linux-x86_64.AppImage`（`SDL2` と `libmtp` を同梱した真の Type 2 AppImage — GNOME、KDE、Hyprland、Cosmic、XFCE などで追加パッケージなしに動作します）
- **Windows:** `SwitchLink-Installer-Windows-x64.exe`（ネイティブなスタンドアロンの Win32／WPD バイナリ — PowerShell 不要、`.NET` 不要、管理者権限も不要）
- **macOS:** `SwitchLink-Installer-macOS.app` *（Universal Binary。**注:** このインストーラーは実際の macOS ハードウェアではテストされておらず、macOS にはネイティブな MTP サポートがありません — macOS では **方法 2（`.nro` の手動インストール）**を強く推奨します）*

> **テスト済み・検証済みのインストーラー動作環境:**
> Windows 10 22H2 · Windows 11 26H2 · Debian 13 · CachyOS 261122 · Fedora 45

**手順:**
1. **インストーラーの起動:**
   - **Linux:** `chmod +x SwitchLink-Installer-Linux-x86_64.AppImage` を実行し（小文字の `+x` を使用し、**`sudo` は付けないでください**）、ダブルクリックまたは `./SwitchLink-Installer-Linux-x86_64.AppImage` で起動します。
   - **Windows:** `SwitchLink-Installer-Windows-x64.exe` をダブルクリックするだけです（管理者権限は必要ありません）。
   - **macOS:** 代わりに手動インストール（**方法 2**）を推奨します。それでも `.app` を試したい場合は、右クリック -> **開く**（または `xattr -cr SwitchLink-Installer-macOS.app` を実行）し、Hekate の USB マスストレージまたは SD カードリーダー経由で Switch の SD カードをマウントしてください。
2. インストーラーの画面で希望の言語を選択し、**Next** をクリックします。
3. USB ケーブルで Nintendo Switch を PC に接続し、Switch で **hbmenu** を起動して（アルバム／アプレットモードでも可）、**DBI** を起動し、**`Run MTP responder`** を選択します（または Hekate の USB マスストレージ／SD カードリーダーで SD カードをマウント）。
4. 緑色のインジケーターが **Nintendo Switch detected!** を示したら、**Install** をクリックします。インストーラーが `SD:/switch/switchlink/switchlink.nro` を自動的に作成します。
5. 本体で **SwitchLink** を起動し、メイン画面で **`[-]`** を押すと、**SwitchLink** のアイコンが Nintendo Switch の HOME メニューに直接追加されます！

---

### 方法 2: `.nro` の手動インストール

1. [**Releases**](../../releases) ページから `switchlink.nro` をダウンロードします。
2. `switchlink.nro` を Nintendo Switch の SD カードの次の場所にコピーします：
   ```text
   sdmc:/switch/switchlink/switchlink.nro
   ```
3. Nintendo Switch で、インストール済みの任意のゲームを起動する際に **`[R]`** を押し続けて **Homebrew Menu** をフルメモリ（Title Override）モードで開き、**SwitchLink** を起動します。
4. *（任意）* SwitchLink のメイン画面で **`[-]`** を押すと、Switch の HOME メニューにネイティブショートカットを直接インストールできます。

---

### 方法 3: ソースからのビルド

#### 前提条件
次の Switch パッケージを含む **devkitPro**（`devkitA64`）と、ホスト側のビルドツール（`cmake`、`ninja`、`gcc`、`g++`、`go`、`imagemagick`、`squashfs-tools`、`libsdl2-dev`、`libsdl2-ttf-dev`、`libmtp-dev`、`g++-mingw-w64-x86-64`）をインストールしてください：
```bash
sudo dkp-pacman -S switch-dev switch-deko3d switch-ffmpeg switch-sdl2 switch-sdl2_ttf switch-curl switch-libjpeg-turbo switch-mbedtls switch-libopus switch-zlib
```

#### ビルドコマンド
```bash
git clone --recurse-submodules https://github.com/ixenet/switchlink.git
cd switchlink
cmake -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake
cmake --build build-switch
```

`cmake --build build-switch` の実行中、CMake は自動的に次の処理を行います：
1. `assets/` から RomFS 用 `.rgba` アセットと、Switch 準拠の `icon_256.jpg` を生成します。
2. `uam` を介して GLSL シェーダー（`quad.vert`、`quad.frag`）をコンパイルし、**`build-switch/switchlink.nro`** をビルドします。
3. **223 件のテストからなる自動ホスト検証スイート**（`tests/run_tests.sh`）をコンパイルして実行します。
4. ビルドした最新の `switchlink.nro` を埋め込んだ、Linux／Windows／macOS 用のポータブルインストーラーを **`dist/`** にパッケージします。

---

## 操作とストリーミング中のホットキー

- **`[L] + [R] + [-]`（ストリーミング中）:** ホスト PC 上の **Steam Big Picture オーバーレイ**を開閉します。
- **`[L] + [R] + [+]`（ストリーミング中）:** **SwitchLink のストリーミング中サイドメニュー**を開きます（パフォーマンスオーバーレイの切替、スケーリングフィルターを Bilinear / Lanczos2 / Lanczos2 + Sharp で切替、60 ms / 125 ms のオーディオバッファ切替、125 Hz 入力ポーリングの切替、タッチスクリーンの切替、実行中の PC ゲームの終了、または切断）。
- **`[-]`（SwitchLink のメイン画面）:** Nintendo Switch の HOME メニューにある SwitchLink のショートカットをインストール／更新します。

---

## 既知の問題と解決策

1. **サードパーティ製ゲームランチャー（例: GTA V / Rockstar Launcher）、Steam サイドオーバーレイ（`[L] + [R] + [-]`）、および Linux ホストでの Desktop モード:**
   - **症状:** Linux ホストでは、外部ランチャー経由で起動したゲーム（*GTA V Enhanced Edition* を Rockstar Games Launcher、EA App、Ubisoft Connect 経由で起動した場合など）が、ゲームウィンドウが開いた後でも Switch に映像が表示されないことがあります（Steam の `streaming_log.txt` に `Unable to capture video: k_ECaptureFailedReasonPipewireRequired` と記録されます）。同様に、`[L] + [R] + [-]` を押しても Steam Big Picture のクイックアクセスサイドメニューが表示されない場合や、**Desktop** 起動モードで接続しても映像ストリームが開始されない場合があります。
   - **原因:** Steam の直接起動ゲームは Vulkan/OpenGL のゲームオーバーレイフック（`GameOverlay_MovieStream`）を使用しており、これらはデスクトップキャプチャなしで動作します。しかし、サードパーティ製ランチャーの子プロセスとして起動されたゲーム、合成された Steam サイドオーバーレイ、Desktop モードは、いずれも Steam のデスクトップ／ウィンドウキャプチャパイプライン（`Desktop_MovieStream`）に依存しており、これは最近の Linux／Wayland セッションでは PipeWire を必要とします。
   - **解決策:** Linux PC で `-pipewire` フラグを付けて Steam を起動します：
     ```bash
     steam -pipewire
     ```
     システムの画面キャストポータルのダイアログでモニターを選択し、**Remember / Restore on future sessions** にチェックを入れて **Share** をクリックします。これにより、サードパーティ製ランチャーのゲーム、`[L] + [R] + [-]` の Steam サイドオーバーレイ、Desktop モードが即座に修正されます。

2. **PC ゲームでジャイロスコープ（6 軸 IMU）がデフォルトで反応しない:**
   - **症状:** SwitchLink は完全な 6 軸ジャイロスコープと加速度計のデータをネイティブの **Nintendo Switch Pro Controller（`0x057e:0x2009`）**としてストリーミングしますが、多くの PC ゲームは初期状態では本体を傾けても反応しません。
   - **原因:** デフォルトでは、ホスト PC の **Steam Input** が PC ゲーム向けに標準の **Xbox 360 Controller（XInput）**をエミュレートします。Xbox 360 コントローラーの仕様にはジャイロスコープの軸が存在しないため、ゲームの Steam Input プロファイルでジャイロマッピングを有効にしない限り、Steam はセンサーを無効のままにします（`COMMAND_SET_SENSOR_ENABLED=0`）。
   - **解決策:** PC の Steam でゲームの **Controller Settings** を開き -> **Gyro / Gyro Behavior** に進み、ジャイロスコープを **As Mouse (Gyro to Mouse)** または **As Joystick** に設定します。Steam Input でマウスまたはジョイスティックにマッピングされると、Steam は直ちにセンサーストリームを有効化し（`COMMAND_SET_SENSOR_ENABLED=1`）、本体の動きを滑らかなエイミングへ変換します。
