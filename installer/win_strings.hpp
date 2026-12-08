#pragma once
#include <windows.h>
#include <string>

struct UiStrings {
    const char *lang_name, *title_lang, *btn_next, *title_wait, *step1, *step2, *step3;
    const char *status_waiting, *status_found, *status_installing, *btn_install;
    const char *title_exists, *exists_desc, *btn_reinstall, *btn_back;
    const char *title_error, *title_done, *done_desc, *btn_finish;
};

static const UiStrings kStr[8] = {
    {"English", "Select Installer Language", "Next  ->", "Connect Nintendo Switch",
     "1. Connect your Nintendo Switch to the PC via USB cable.",
     "2. Open hbmenu on Switch (Album / Applet mode works too).",
     "3. Launch DBI -> select 'Run MTP responder' (or mount SD card).",
     "Waiting for Nintendo Switch...", "Nintendo Switch detected!", "Installing SwitchLink...", "Install SwitchLink",
     "SwitchLink is Already Installed", "Delete existing 'switch/switchlink' folder completely and reinstall?",
     "Reinstall (Clean)", "<- Back", "Installation Failed",
     "Installation Complete!", "SwitchLink has been installed to SD:/switch/switchlink/switchlink.nro", "Finish"},
    {"Русский", "Выберите язык установщика", "Далее  ->", "Подключите Nintendo Switch",
     "1. Подключите Nintendo Switch к ПК проводом USB.",
     "2. Откройте hbmenu на консоли (подойдёт даже режим Альбома / апплет).",
     "3. Запустите DBI -> выберите «Run MTP responder» (или подключите SD-карту).",
     "Ожидание подключения Nintendo Switch...", "Nintendo Switch успешно обнаружен!", "Установка SwitchLink...", "Установить",
     "SwitchLink уже установлен", "Удалить существующую папку «switch/switchlink» полностью и переустановить?",
     "Переустановить", "<- Назад", "Ошибка установки",
     "Установка завершена!", "SwitchLink успешно установлен по пути SD:/switch/switchlink/switchlink.nro", "Готово"},
    {"Español", "Seleccione el idioma", "Siguiente  ->", "Conecte Nintendo Switch",
     "1. Conecte su Nintendo Switch al PC por cable USB.",
     "2. Abra hbmenu en la consola (el modo Álbum también sirve).",
     "3. Inicie DBI -> elija 'Run MTP responder' (o conecte la tarjeta SD).",
     "Esperando conexión de Nintendo Switch...", "¡Nintendo Switch detectado!", "Instalando SwitchLink...", "Instalar",
     "SwitchLink ya está instalado", "¿Eliminar la carpeta 'switch/switchlink' por completo y reinstalar?",
     "Reinstalar", "<- Atrás", "Error de instalación",
     "¡Instalación completada!", "Instalado en SD:/switch/switchlink/switchlink.nro", "Finalizar"},
    {"Deutsch", "Sprache wählen", "Weiter  ->", "Nintendo Switch verbinden",
     "1. Verbinden Sie die Nintendo Switch per USB-Kabel mit dem PC.",
     "2. Öffnen Sie hbmenu auf der Konsole (Album-/Applet-Modus reicht aus).",
     "3. Starten Sie DBI -> 'Run MTP responder' wählen (oder SD-Karte verbinden).",
     "Warte auf Nintendo Switch...", "Nintendo Switch erkannt!", "Installiere SwitchLink...", "Installieren",
     "Bereits installiert", "Ordner 'switch/switchlink' vollständig löschen und neu installieren?",
     "Neu installieren", "<- Zurück", "Installationsfehler",
     "Installation abgeschlossen!", "Installiert unter SD:/switch/switchlink/switchlink.nro", "Fertig"},
    {"Português", "Selecione o idioma", "Avançar  ->", "Conecte o Nintendo Switch",
     "1. Conecte o Nintendo Switch ao PC via cabo USB.",
     "2. Abra o hbmenu no console (o modo Álbum também funciona).",
     "3. Abra o DBI -> selecione 'Run MTP responder' (ou monte o cartão SD).",
     "Aguardando conexão do Nintendo Switch...", "Nintendo Switch detectado!", "Instalando SwitchLink...", "Instalar",
     "SwitchLink já instalado", "Excluir a pasta 'switch/switchlink' completamente e reinstalar?",
     "Reinstalar", "<- Voltar", "Erro na instalação",
     "Instalação concluída!", "Instalado em SD:/switch/switchlink/switchlink.nro", "Concluir"},
    {"中文 (简体)", "选择安装语言", "下一步  ->", "连接 Nintendo Switch",
     "1. 使用 USB 数据线将 Nintendo Switch 连接到电脑。",
     "2. 在主机上打开 hbmenu（相册 / 小程序模式均可）。",
     "3. 启动 DBI -> 选择 “Run MTP responder”（或挂载 SD 卡）。",
     "正在等待 Nintendo Switch 连接...", "已检测到 Nintendo Switch！", "正在安装 SwitchLink...", "开始安装",
     "SwitchLink 已安装", "是否完全删除现有的 switch/switchlink 文件夹并重新安装？",
     "重新安装", "<- 返回", "安装失败",
     "安装成功！", "已安装至 SD:/switch/switchlink/switchlink.nro", "完成"},
    {"日本語", "言語を選択してください", "次へ  ->", "Nintendo Switch を接続",
     "1. Nintendo Switch を USB ケーブルで PC に接続します。",
     "2. 本体の hbmenu を開きます（アルバムモードでもOK）。",
     "3. DBI を起動 ->「Run MTP responder」を選択（またはSDカード接続）。",
     "Nintendo Switch の接続を待機中...", "Nintendo Switch を検出しました！", "インストール中...", "インストール",
     "既にインストールされています", "既存の switch/switchlink フォルダを完全に削除して再インストールしますか？",
     "再インストール", "<- 戻る", "インストール失敗",
     "インストール完了！", "SD:/switch/switchlink/switchlink.nro にインストールされました", "完了"},
    {"한국어", "설치 언어 선택", "다음  ->", "Nintendo Switch 연결",
     "1. USB 케이블로 Nintendo Switch를 PC에 연결하세요.",
     "2. 콘솔에서 hbmenu를 엽니다 (앨범 모드도 가능).",
     "3. DBI 실행 -> 'Run MTP responder' 선택 (또는 SD 카드 연결).",
     "Nintendo Switch 연결 대기 중...", "Nintendo Switch 감지됨!", "설치 중...", "설치하기",
     "이미 설치되어 있습니다", "기존 'switch/switchlink' 폴더를 완전히 삭제하고 다시 설치하시겠습니까?",
     "다시 설치", "<- 뒤로", "설치 오류",
     "설치 완료!", "SD:/switch/switchlink/switchlink.nro 경로에 설치되었습니다", "완료"}
};

inline std::wstring u8w(const char* s) {
    if (!s || !*s) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 1) return L"";
    std::wstring w(static_cast<size_t>(n - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    return w;
}
