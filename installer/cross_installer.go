package main

import (
	_ "embed"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
)

//go:embed switchlink.nro
var embeddedNRO []byte

type uiLang struct {
	name, wait, retry, cancel, found, install, exists, reinstall, done, fail string
}

var langs = []uiLang{
	{"English", "Waiting for Nintendo Switch SD card...\n\n1. Mount SD card via Hekate USB Mass Storage or SD card reader.\n2. Once visible in /Volumes, click 'Check Again'.",
		"Check Again", "Cancel", "Nintendo Switch SD card detected:\n%s\n\nInstall SwitchLink?", "Install",
		"SwitchLink is already installed.\nDelete switch/switchlink completely and reinstall?", "Reinstall",
		"Installation complete!\nSD:/switch/switchlink/switchlink.nro", "Installation failed:\n%s"},
	{"Русский", "Ожидание SD-карты Nintendo Switch...\n\n1. Подключите SD-карту (Hekate USB Mass Storage или кардридер).\n2. Когда диск появится в /Volumes, нажмите «Проверить снова».",
		"Проверить снова", "Отмена", "Обнаружена SD-карта Nintendo Switch:\n%s\n\nУстановить SwitchLink?", "Установить",
		"SwitchLink уже установлен.\nУдалить папку switch/switchlink полностью и переустановить?", "Переустановить",
		"Установка успешно завершена!\nSD:/switch/switchlink/switchlink.nro", "Ошибка установки:\n%s"},
	{"Español", "Esperando tarjeta SD de Nintendo Switch...\n\n1. Monte la tarjeta SD (Hekate USB Mass Storage o lector SD).\n2. Cuando aparezca en /Volumes, pulse 'Reintentar'.",
		"Reintentar", "Cancelar", "Tarjeta SD de Nintendo Switch detectada:\n%s\n\n¿Instalar SwitchLink?", "Instalar",
		"SwitchLink ya está instalado.\n¿Eliminar switch/switchlink por completo y reinstalar?", "Reinstalar",
		"¡Instalación completada!\nSD:/switch/switchlink/switchlink.nro", "Error de instalación:\n%s"},
	{"Deutsch", "Warte auf Nintendo Switch SD-Karte...\n\n1. SD-Karte verbinden (Hekate USB Mass Storage oder Kartenleser).\n2. Sobald in /Volumes sichtbar, auf 'Erneut prüfen' klicken.",
		"Erneut prüfen", "Abbrechen", "Nintendo Switch SD-Karte erkannt:\n%s\n\nSwitchLink installieren?", "Installieren",
		"SwitchLink ist bereits installiert.\nOrdner switch/switchlink komplett löschen und neu installieren?", "Neu installieren",
		"Installation abgeschlossen!\nSD:/switch/switchlink/switchlink.nro", "Installationsfehler:\n%s"},
	{"Português", "Aguardando cartão SD do Nintendo Switch...\n\n1. Monte o cartão SD (Hekate USB Mass Storage ou leitor SD).\n2. Quando aparecer em /Volumes, clique em 'Verificar'.",
		"Verificar", "Cancelar", "Cartão SD do Nintendo Switch detectado:\n%s\n\nInstalar SwitchLink?", "Instalar",
		"SwitchLink já está instalado.\nExcluir switch/switchlink completamente e reinstalar?", "Reinstalar",
		"Instalação concluída!\nSD:/switch/switchlink/switchlink.nro", "Erro na instalação:\n%s"},
	{"中文 (简体)", "正在等待 Nintendo Switch SD 卡...\n\n1. 通过 Hekate USB 大容量存储或读卡器挂载 SD 卡。\n2. 在 /Volumes 中出现后点击“重新检测”。",
		"重新检测", "取消", "已检测到 Nintendo Switch SD 卡：\n%s\n\n是否安装 SwitchLink？", "安装",
		"SwitchLink 已安装。\n是否完全删除 switch/switchlink 并重新安装？", "重新安装",
		"安装成功！\nSD:/switch/switchlink/switchlink.nro", "安装失败：\n%s"},
	{"日本語", "Nintendo Switch の SD カードを待機中...\n\n1. Hekate USB Mass Storage またはカードリーダーで SD カードを接続してください。\n2. /Volumes に表示されたら「再確認」をクリックしてください。",
		"再確認", "キャンセル", "Nintendo Switch の SD カードを検出しました：\n%s\n\nSwitchLink をインストールしますか？", "インストール",
		"SwitchLink は既にインストールされています。\nswitch/switchlink を削除して再インストールしますか？", "再インストール",
		"インストール完了！\nSD:/switch/switchlink/switchlink.nro", "インストール失敗：\n%s"},
	{"한국어", "Nintendo Switch SD 카드 대기 중...\n\n1. Hekate USB Mass Storage 또는 SD 카드 리더로 연결하세요.\n2. /Volumes에 나타나면 '다시 확인'을 클릭하세요.",
		"다시 확인", "취소", "Nintendo Switch SD 카드 감지됨:\n%s\n\nSwitchLink를 설치하시겠습니까?", "설치",
		"SwitchLink가 이미 설치되어 있습니다.\nswitch/switchlink 폴더를 삭제하고 다시 설치하시겠습니까?", "다시 설치",
		"설치 완료!\nSD:/switch/switchlink/switchlink.nro", "설치 오류:\n%s"},
}

func osaQ(s string) string {
	s = strings.ReplaceAll(s, "\\", "\\\\")
	s = strings.ReplaceAll(s, "\"", "\\\"")
	s = strings.ReplaceAll(s, "\n", "\\n")
	return "\"" + s + "\""
}

func runOSA(script string) (string, error) {
	out, err := exec.Command("osascript", "-e", script).Output()
	return strings.TrimSpace(string(out)), err
}

func pickLang() (uiLang, bool) {
	items := make([]string, len(langs))
	for i, l := range langs {
		items[i] = osaQ(l.name)
	}
	sc := fmt.Sprintf(`set c to choose from list {%s} with title "SwitchLink Installer" with prompt "Select language / Выберите язык:" default items {"Русский"}
if c is false then return ""
return item 1 of c`, strings.Join(items, ", "))
	chosen, err := runOSA(sc)
	if err != nil || chosen == "" {
		return uiLang{}, false
	}
	for _, l := range langs {
		if l.name == chosen {
			return l, true
		}
	}
	return langs[0], true
}

func isSwitchRoot(p string) bool {
	for _, sub := range []string{"atmosphere", "hbmenu.nro", "switch"} {
		if _, err := os.Stat(filepath.Join(p, sub)); err == nil {
			return true
		}
	}
	return false
}

func findSwitchVolume() string {
	entries, err := os.ReadDir("/Volumes")
	if err != nil {
		return ""
	}
	for _, e := range entries {
		p := filepath.Join("/Volumes", e.Name())
		if isSwitchRoot(p) {
			return p
		}
	}
	return ""
}

func installToVolume(root string, clean bool) error {
	appDir := filepath.Join(root, "switch", "switchlink")
	if err := os.MkdirAll(appDir, 0755); err != nil {
		return err
	}
	dst := filepath.Join(appDir, "switchlink.nro")
	if err := os.Remove(dst); err != nil && !os.IsNotExist(err) {
		return err
	}
	f, err := os.OpenFile(dst, os.O_WRONLY|os.O_CREATE|os.O_EXCL, 0644)
	if err != nil {
		return err
	}
	verified := false
	defer func() {
		if !verified {
			os.Remove(dst)
		}
	}()
	if _, err := f.Write(embeddedNRO); err != nil {
		f.Close()
		return err
	}
	if err := f.Sync(); err != nil {
		f.Close()
		return err
	}
	if err := f.Close(); err != nil {
		return err
	}
	st, err := os.Stat(dst)
	if err != nil || st.Size() != int64(len(embeddedNRO)) {
		return fmt.Errorf("verification failed (incomplete write)")
	}
	verified = true
	if clean {
		entries, err := os.ReadDir(appDir)
		if err != nil {
			return fmt.Errorf("SwitchLink installed, but could not list old data: %w", err)
		}
		for _, entry := range entries {
			if entry.Name() != filepath.Base(dst) {
				if err := os.RemoveAll(filepath.Join(appDir, entry.Name())); err != nil {
					return fmt.Errorf("SwitchLink installed, but could not remove old data: %w", err)
				}
			}
		}
	}
	return nil
}

func dialog(msg, b1, b2 string) (string, bool) {
	sc := fmt.Sprintf(`button returned of (display dialog %s with title "SwitchLink Installer" buttons {%s, %s} default button %s cancel button %s)`,
		osaQ(msg), osaQ(b1), osaQ(b2), osaQ(b2), osaQ(b1))
	btn, err := runOSA(sc)
	return btn, err == nil
}

func main() {
	L, ok := pickLang()
	if !ok {
		return
	}
	for {
		root := findSwitchVolume()
		if root == "" {
			if _, ok := dialog(L.wait, L.cancel, L.retry); !ok {
				return
			}
			continue
		}
		if _, ok := dialog(fmt.Sprintf(L.found, root), L.cancel, L.install); !ok {
			return
		}
		clean := false
		if _, err := os.Stat(filepath.Join(root, "switch", "switchlink")); err == nil {
			if _, ok := dialog(L.exists, L.cancel, L.reinstall); !ok {
				return
			}
			clean = true
		}
		if err := installToVolume(root, clean); err != nil {
			if _, ok := dialog(fmt.Sprintf(L.fail, err.Error()), L.cancel, L.retry); !ok {
				return
			}
			continue
		}
		_, _ = runOSA(fmt.Sprintf(`display dialog %s with title "SwitchLink Installer" buttons {"OK"} default button "OK"`, osaQ(L.done)))
		return
	}
}
