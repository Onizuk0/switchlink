
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

$NroTemp = $env:SL_NRO_TEMP
$Str = @(
  @{Name="English"; TL="Select Installer Language"; Next="Next  ->"; TW="Connect Nintendo Switch";
    S1="1. Connect your Nintendo Switch to the PC via USB cable.";
    S2="2. Open hbmenu on Switch (Album / Applet mode works too).";
    S3="3. Launch DBI -> select 'Run MTP responder' (or mount SD card).";
    Wait="Waiting for Nintendo Switch connection..."; Found="Nintendo Switch detected!";
    Inst="Install SwitchLink"; TE="SwitchLink is Already Installed";
    ED="Delete existing 'switch/switchlink' folder completely and reinstall?";
    Re="Reinstall (Clean)"; Back="<- Back"; ErrT="Installation Failed";
    DoneT="Installation Complete!"; DoneD="Installed to SD:/switch/switchlink/switchlink.nro"; Fin="Finish"},
  @{Name="Русский"; TL="Выберите язык установщика"; Next="Далее  ->"; TW="Подключите Nintendo Switch";
    S1="1. Подключите Nintendo Switch к ПК проводом USB.";
    S2="2. Откройте hbmenu на консоли (подойдёт даже режим Альбома / апплет).";
    S3="3. Запустите DBI -> выберите «Run MTP responder» (или подключите SD-карту).";
    Wait="Ожидание подключения Nintendo Switch..."; Found="Nintendo Switch успешно обнаружен!";
    Inst="Установить"; TE="SwitchLink уже установлен";
    ED="Удалить существующую папку «switch/switchlink» полностью и переустановить?";
    Re="Переустановить"; Back="<- Назад"; ErrT="Ошибка установки";
    DoneT="Установка завершена!"; DoneD="Установлено в SD:/switch/switchlink/switchlink.nro"; Fin="Готово"},
  @{Name="Español"; TL="Seleccione el idioma"; Next="Siguiente  ->"; TW="Conecte Nintendo Switch";
    S1="1. Conecte su Nintendo Switch al PC por cable USB.";
    S2="2. Abra hbmenu en la consola (el modo Álbum también sirve).";
    S3="3. Inicie DBI -> elija 'Run MTP responder' (o conecte la tarjeta SD).";
    Wait="Esperando conexión de Nintendo Switch..."; Found="¡Nintendo Switch detectado!";
    Inst="Instalar"; TE="SwitchLink ya está instalado";
    ED="¿Eliminar la carpeta 'switch/switchlink' por completo y reinstalar?";
    Re="Reinstalar"; Back="<- Atrás"; ErrT="Error de instalación";
    DoneT="¡Instalación completada!"; DoneD="Instalado en SD:/switch/switchlink/switchlink.nro"; Fin="Finalizar"},
  @{Name="Deutsch"; TL="Sprache wählen"; Next="Weiter  ->"; TW="Nintendo Switch verbinden";
    S1="1. Verbinden Sie die Nintendo Switch per USB-Kabel mit dem PC.";
    S2="2. Öffnen Sie hbmenu (Album-/Applet-Modus reicht aus).";
    S3="3. Starten Sie DBI -> 'Run MTP responder' (oder SD-Karte verbinden).";
    Wait="Warte auf Nintendo Switch..."; Found="Nintendo Switch erkannt!";
    Inst="Installieren"; TE="Bereits installiert";
    ED="Ordner 'switch/switchlink' vollständig löschen und neu installieren?";
    Re="Neu installieren"; Back="<- Zurück"; ErrT="Installationsfehler";
    DoneT="Installation abgeschlossen!"; DoneD="Installiert unter SD:/switch/switchlink/switchlink.nro"; Fin="Fertig"}
)

function Find-SwitchTarget {
    foreach ($d in [System.IO.DriveInfo]::GetDrives()) {
        if ($d.IsReady) {
            $r = $d.RootDirectory.FullName
            if ((Test-Path (Join-Path $r "switch")) -or (Test-Path (Join-Path $r "atmosphere"))) {
                return @{Found=$true; Mode="FS"; Path=$r; Label="SD Card ($r)"}
            }
        }
    }
    try {
        $sh = New-Object -ComObject Shell.Application
        $pc = $sh.NameSpace(17)
        if ($pc) {
            foreach ($item in $pc.Items()) {
                if ($item.Name -match "Switch|Nintendo|DBI|MTP") {
                    $dev = $item.GetFolder()
                    if ($dev) {
                        foreach ($sub in $dev.Items()) {
                            if ($sub.Name -match "SD|External") {
                                return @{Found=$true; Mode="MTP"; Folder=$sub.GetFolder(); Label="MTP (DBI): $($item.Name) / $($sub.Name)"}
                            }
                        }
                    }
                }
            }
        }
    } catch {}
    return @{Found=$false}
}

function Test-ExistingInstall($t) {
    if ($t.Mode -eq "FS") { return Test-Path (Join-Path $t.Path "switch\switchlink") }
    if ($t.Mode -eq "MTP" -and $t.Folder) {
        foreach ($i in $t.Folder.Items()) {
            if ($i.Name -ieq "switch") {
                $sf = $i.GetFolder()
                foreach ($c in $sf.Items()) { if ($c.Name -ieq "switchlink") { return $true } }
            }
        }
    }
    return $false
}

function Invoke-SwitchInstall($t, $clean) {
    try {
        if ($t.Mode -eq "FS") {
            if (-not (Test-Path $t.Path)) { throw "Switch disconnected." }
            $appDir = Join-Path $t.Path "switch\switchlink"
            if ($clean -and (Test-Path $appDir)) { Remove-Item -Recurse -Force $appDir -ErrorAction Stop }
            New-Item -ItemType Directory -Force -Path $appDir | Out-Null
            $dst = Join-Path $appDir "switchlink.nro"
            Copy-Item -Force $NroTemp $dst -ErrorAction Stop
            if (-not (Test-Path $dst)) { throw "Failed to verify switchlink.nro on SD card." }
            return @{Ok=$true}
        }
        if ($t.Mode -eq "MTP") {
            $root = $t.Folder
            if (-not $root) { throw "MTP device disconnected." }
            $swItem = $null
            foreach ($i in $root.Items()) { if ($i.Name -ieq "switch") { $swItem = $i; break } }
            if (-not $swItem) { $root.NewFolder("switch"); Start-Sleep -Milliseconds 400
                foreach ($i in $root.Items()) { if ($i.Name -ieq "switch") { $swItem = $i; break } }
            }
            if (-not $swItem) { throw "Cannot access 'switch' folder over MTP." }
            $swFolder = $swItem.GetFolder()
            foreach ($c in $swFolder.Items()) {
                if ($c.Name -ieq "switchlink") {
                    if ($clean) { $c.InvokeVerb("delete"); Start-Sleep -Milliseconds 500 }
                    break
                }
            }
            $slItem = $null
            foreach ($c in $swFolder.Items()) { if ($c.Name -ieq "switchlink") { $slItem = $c; break } }
            if (-not $slItem) { $swFolder.NewFolder("switchlink"); Start-Sleep -Milliseconds 400
                foreach ($c in $swFolder.Items()) { if ($c.Name -ieq "switchlink") { $slItem = $c; break } }
            }
            if (-not $slItem) { throw "Failed to create 'switch/switchlink' over MTP." }
            $slFolder = $slItem.GetFolder()
            $slFolder.CopyHere($NroTemp, 16)
            Start-Sleep -Milliseconds 1200
            $ok = $false
            foreach ($f in $slFolder.Items()) { if ($f.Name -ieq "switchlink.nro") { $ok = $true; break } }
            if (-not $ok) { throw "MTP transfer interrupted or Switch disconnected." }
            return @{Ok=$true}
        }
    } catch { return @{Ok=$false; Err=$_.Exception.Message} }
    return @{Ok=$false; Err="Unknown target mode."}
}

$form = New-Object System.Windows.Forms.Form
$form.Text = "SwitchLink Installer"
$form.Size = New-Object System.Drawing.Size(760, 480)
$form.StartPosition = "CenterScreen"
$form.FormBorderStyle = "FixedDialog"
$form.MaximizeBox = $false
$form.BackColor = [System.Drawing.Color]::FromArgb(12, 18, 32)
$form.ForeColor = [System.Drawing.Color]::White

$lblTitle = New-Object System.Windows.Forms.Label
$lblTitle.Font = New-Object System.Drawing.Font("Segoe UI", 16, [System.Drawing.FontStyle]::Bold)
$lblTitle.Bounds = New-Object System.Drawing.Rectangle(30, 20, 680, 40)
$lblTitle.TextAlign = "MiddleCenter"
$form.Controls.Add($lblTitle)

$lblBody = New-Object System.Windows.Forms.Label
$lblBody.Font = New-Object System.Drawing.Font("Segoe UI", 11)
$lblBody.Bounds = New-Object System.Drawing.Rectangle(50, 80, 640, 150)
$form.Controls.Add($lblBody)

$lblStatus = New-Object System.Windows.Forms.Label
$lblStatus.Font = New-Object System.Drawing.Font("Segoe UI", 12, [System.Drawing.FontStyle]::Bold)
$lblStatus.Bounds = New-Object System.Drawing.Rectangle(50, 250, 640, 60)
$lblStatus.TextAlign = "MiddleCenter"
$form.Controls.Add($lblStatus)

$cmbLang = New-Object System.Windows.Forms.ComboBox
$cmbLang.Font = New-Object System.Drawing.Font("Segoe UI", 12)
$cmbLang.DropDownStyle = "DropDownList"
$cmbLang.Bounds = New-Object System.Drawing.Rectangle(230, 160, 280, 40)
foreach ($s in $Str) { [void]$cmbLang.Items.Add($s.Name) }
$cmbLang.SelectedIndex = 1
$form.Controls.Add($cmbLang)

$btnBack = New-Object System.Windows.Forms.Button
$btnBack.Font = New-Object System.Drawing.Font("Segoe UI", 11, [System.Drawing.FontStyle]::Bold)
$btnBack.Bounds = New-Object System.Drawing.Rectangle(140, 360, 210, 48)
$btnBack.FlatStyle = "Flat"
$btnBack.BackColor = [System.Drawing.Color]::FromArgb(28, 42, 68)
$form.Controls.Add($btnBack)

$btnMain = New-Object System.Windows.Forms.Button
$btnMain.Font = New-Object System.Drawing.Font("Segoe UI", 11, [System.Drawing.FontStyle]::Bold)
$btnMain.Bounds = New-Object System.Drawing.Rectangle(390, 360, 210, 48)
$btnMain.FlatStyle = "Flat"
$btnMain.BackColor = [System.Drawing.Color]::FromArgb(46, 124, 246)
$form.Controls.Add($btnMain)

$script:Screen = "Lang"
$script:Target = @{Found=$false}
$script:SpinIdx = 0
$SpinFrames = @("[ *     ]", "[  *    ]", "[   *   ]", "[    *  ]", "[     * ]", "[    *  ]", "[   *   ]", "[  *    ]")

function Update-UI {
    $L = $Str[$cmbLang.SelectedIndex]
    if ($script:Screen -eq "Lang") {
        $lblTitle.Text = $L.TL; $lblBody.Visible = $false; $lblStatus.Visible = $false
        $cmbLang.Visible = $true; $btnBack.Visible = $false
        $btnMain.Visible = $true; $btnMain.Text = $L.Next
        $btnMain.Bounds = New-Object System.Drawing.Rectangle(265, 360, 210, 48)
    } elseif ($script:Screen -eq "Wait") {
        $cmbLang.Visible = $false; $lblBody.Visible = $true; $lblStatus.Visible = $true
        $lblTitle.Text = $L.TW
        $lblBody.Text = "$($L.S1)`r`n`r`n$($L.S2)`r`n`r`n$($L.S3)"
        $btnBack.Visible = $true; $btnBack.Text = $L.Back
        $btnMain.Bounds = New-Object System.Drawing.Rectangle(390, 360, 210, 48)
        if ($script:Target.Found) {
            $lblStatus.ForeColor = [System.Drawing.Color]::FromArgb(86, 228, 138)
            $lblStatus.Text = "[OK] $($L.Found)`r`n$($script:Target.Label)"
            $btnMain.Visible = $true; $btnMain.Text = $L.Inst
            $btnMain.BackColor = [System.Drawing.Color]::FromArgb(46, 168, 98)
        } else {
            $lblStatus.ForeColor = [System.Drawing.Color]::FromArgb(130, 195, 255)
            $lblStatus.Text = "$($SpinFrames[$script:SpinIdx])  $($L.Wait)"
            $btnMain.Visible = $false
        }
    } elseif ($script:Screen -eq "Confirm") {
        $lblTitle.Text = $L.TE; $lblBody.Text = $L.ED
        $lblStatus.ForeColor = [System.Drawing.Color]::FromArgb(252, 202, 82)
        $lblStatus.Text = "SD:/switch/switchlink"
        $btnBack.Visible = $true; $btnBack.Text = $L.Back
        $btnMain.Visible = $true; $btnMain.Text = $L.Re
        $btnMain.BackColor = [System.Drawing.Color]::FromArgb(46, 124, 246)
    } elseif ($script:Screen -eq "Error") {
        $lblTitle.Text = $L.ErrT; $lblBody.Text = $script:ErrMsg
        $lblStatus.ForeColor = [System.Drawing.Color]::FromArgb(235, 85, 95)
        $lblStatus.Text = "[ERROR]"
        $btnBack.Visible = $false; $btnMain.Visible = $true; $btnMain.Text = $L.Back
        $btnMain.Bounds = New-Object System.Drawing.Rectangle(265, 360, 210, 48)
    } elseif ($script:Screen -eq "Done") {
        $lblTitle.Text = $L.DoneT; $lblBody.Text = $L.DoneD
        $lblStatus.ForeColor = [System.Drawing.Color]::FromArgb(86, 228, 138)
        $lblStatus.Text = "[OK] SD:/switch/switchlink/switchlink.nro"
        $btnBack.Visible = $false; $btnMain.Visible = $true; $btnMain.Text = $L.Fin
        $btnMain.Bounds = New-Object System.Drawing.Rectangle(265, 360, 210, 48)
    }
}

$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 350
$script:TickCnt = 0
$timer.Add_Tick({
    if ($script:Screen -eq "Wait") {
        $script:SpinIdx = ($script:SpinIdx + 1) % $SpinFrames.Count
        $script:TickCnt++
        if ($script:TickCnt % 3 -eq 1) { $script:Target = Find-SwitchTarget }
        Update-UI
    }
})
$timer.Start()

$cmbLang.Add_SelectedIndexChanged({ Update-UI })
$btnBack.Add_Click({
    if ($script:Screen -eq "Wait") { $script:Screen = "Lang" }
    elseif ($script:Screen -eq "Confirm") { $script:Screen = "Wait" }
    Update-UI
})
$btnMain.Add_Click({
    if ($script:Screen -eq "Lang") {
        $script:Target = Find-SwitchTarget; $script:Screen = "Wait"; Update-UI
    } elseif ($script:Screen -eq "Wait" -and $script:Target.Found) {
        if (Test-ExistingInstall $script:Target) { $script:Screen = "Confirm"; Update-UI }
        else {
            $res = Invoke-SwitchInstall $script:Target $false
            if ($res.Ok) { $script:Screen = "Done" } else { $script:ErrMsg = $res.Err; $script:Screen = "Error" }
            Update-UI
        }
    } elseif ($script:Screen -eq "Confirm") {
        $res = Invoke-SwitchInstall $script:Target $true
        if ($res.Ok) { $script:Screen = "Done" } else { $script:ErrMsg = $res.Err; $script:Screen = "Error" }
        Update-UI
    } elseif ($script:Screen -eq "Error") {
        $script:Target = Find-SwitchTarget; $script:Screen = "Wait"; Update-UI
    } elseif ($script:Screen -eq "Done") {
        $form.Close()
    }
})

Update-UI
[void]$form.ShowDialog()
