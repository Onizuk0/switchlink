package main

import (
	_ "embed"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
)

//go:embed switchlink.nro
var embeddedNRO []byte

//go:embed win_gui.ps1
var winGuiScript string

func runMacInstaller(nroTemp string) {
	script := fmt.Sprintf(`
set langList to {"Русский", "English", "Español", "Deutsch"}
set chosenLang to choose from list langList with title "SwitchLink Installer" with prompt "Выберите язык / Select language:" default items {"Русский"}
if chosenLang is false then return
set isRu to (item 1 of chosenLang is "Русский")

repeat
	set foundRoot to ""
	tell application "System Events"
		repeat with v in (POSIX path of every disk)
			try
				do shell script "test -d " & quoted form of (v & "/switch") & " -o -d " & quoted form of (v & "/atmosphere")
				set foundRoot to v
				exit repeat
			end try
		end repeat
	end tell

	if foundRoot is "" then
		set msg to "⏳ Ожидание подключения Nintendo Switch...\n\n1. Подключите консоль к Mac (или вставьте SD-карту / Hekate USB Mass Storage / Android File Transfer).\n2. Когда карта появится в /Volumes, нажмите «Проверить снова»."
		if not isRu then set msg to "⏳ Waiting for Nintendo Switch...\n\n1. Connect Switch SD card (Hekate USB Mass Storage or SD reader).\n2. Once mounted in /Volumes, click 'Check Again'."
		set bRetry to "Проверить снова"
		set bCancel to "Отмена"
		if not isRu then
			set bRetry to "Check Again"
			set bCancel to "Cancel"
		end if
		display dialog msg with title "SwitchLink Installer" buttons {bCancel, bRetry} default button bRetry
	else
		set bBack to "Назад"
		set bInst to "Установить"
		set msgOk to "✅ Nintendo Switch обнаружен:\n" & foundRoot & "\n\nУстановить SwitchLink?"
		if not isRu then
			set bBack to "Back"
			set bInst to "Install"
			set msgOk to "✅ Nintendo Switch detected:\n" & foundRoot & "\n\nInstall SwitchLink?"
		end if
		set r to button returned of (display dialog msgOk with title "SwitchLink Installer" buttons {bBack, bInst} default button bInst)
		if r is bInst then
			set appDir to foundRoot & "/switch/switchlink"
			set existsCode to (do shell script "test -d " & quoted form of appDir & " && echo YES || echo NO")
			if existsCode is "YES" then
				set msgRe to "SwitchLink уже установлен.\nУдалить папку switch/switchlink полностью и переустановить?"
				set bRe to "Переустановить"
				if not isRu then
					set msgRe to "SwitchLink is already installed.\nDelete switch/switchlink completely and reinstall?"
					set bRe to "Reinstall"
				end if
				set r2 to button returned of (display dialog msgRe with title "SwitchLink Installer" buttons {bBack, bRe} default button bRe)
				if r2 is bBack then
					set foundRoot to ""
				end if
			end if
			if foundRoot is not "" then
				try
					do shell script "rm -rf " & quoted form of appDir & " && mkdir -p " & quoted form of appDir & " && cp -f " & quoted form of %q & " " & quoted form of (appDir & "/switchlink.nro") & " && sync"
					set msgDone to "✅ Установка успешно завершена!\nSD:/switch/switchlink/switchlink.nro"
					if not isRu then set msgDone to "✅ Installation complete!\nSD:/switch/switchlink/switchlink.nro"
					display dialog msgDone with title "SwitchLink Installer" buttons {"OK"} default button "OK"
					return
				on error errMsg
					set msgErr to "❌ Ошибка установки:\n" & errMsg
					if not isRu then set msgErr to "❌ Installation failed:\n" & errMsg
					display dialog msgErr with title "SwitchLink Installer" buttons {bBack} default button bBack
				end try
			end if
		end if
	end if
end repeat
`, nroTemp)
	_ = exec.Command("osascript", "-e", script).Run()
}

func main() {
	tmpFile, err := os.CreateTemp("", "switchlink_payload_*.nro")
	if err != nil {
		os.Exit(1)
	}
	nroPath := tmpFile.Name()
	defer os.Remove(nroPath)
	if _, err := tmpFile.Write(embeddedNRO); err != nil {
		tmpFile.Close()
		os.Exit(1)
	}
	tmpFile.Close()

	if runtime.GOOS == "windows" {
		psFile := filepath.Join(os.TempDir(), "switchlink_installer_ui.ps1")
		_ = os.WriteFile(psFile, []byte("\uFEFF"+winGuiScript), 0600)
		defer os.Remove(psFile)
		cmd := exec.Command("powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-STA", "-WindowStyle", "Hidden", "-File", psFile)
		cmd.Env = append(os.Environ(), "SL_NRO_TEMP="+nroPath)
		_ = cmd.Run()
	} else {
		runMacInstaller(nroPath)
	}
}
