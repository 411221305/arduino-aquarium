$ErrorActionPreference = 'Stop'
$launcher = $PSScriptRoot
$boardRoot = '/home/arduino/smart-aquarium-ide'
$urls = New-Object 'System.Collections.Generic.List[string]'

function Add-AquariumUrl([string]$url) {
    if ($url -match '^http://[0-9.]+:8080$' -and -not $urls.Contains($url)) {
        $urls.Add($url)
    }
}

function Test-AquariumUrl([string]$url) {
    try {
        $state = Invoke-RestMethod "$url/api/state" -TimeoutSec 3 -UseBasicParsing
        return ($null -ne $state.owned_mask -and $null -ne $state.fishing_phase)
    } catch { return $false }
}

try {
    Write-Host '正在尋找 UNO Q…'
    $adb = $null
    $adbRoot = Join-Path $env:LOCALAPPDATA 'Arduino15\packages\arduino\tools\adb'
    if (Test-Path $adbRoot) {
        $candidate = Get-ChildItem $adbRoot -Filter adb.exe -Recurse -File |
            Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if ($candidate) { $adb = $candidate.FullName }
    }
    if (-not $adb) {
        $command = Get-Command adb.exe -ErrorAction SilentlyContinue
        if ($command) { $adb = $command.Source }
    }

    $boardFound = $false
    if ($adb) {
        $devices = & $adb devices
        foreach ($line in $devices) {
            if ($line -notmatch '^(\S+)\s+device\s*$') { continue }
            $serial = $Matches[1]
            $installed = & $adb -s $serial shell "test -f $boardRoot/server.py && echo aquarium"
            if ($installed -notcontains 'aquarium') { continue }
            $boardFound = $true
            Write-Host '已透過 USB 找到水族箱，正在啟動服務…'
            & $adb -s $serial shell "mkdir -p $boardRoot/launcher"
            if ($LASTEXITCODE -ne 0) { throw '無法建立 UNO Q 啟動目錄。' }
            $hasLauncher = & $adb -s $serial shell "test -f $boardRoot/launcher/start.sh -a -f $boardRoot/launcher/supervise.sh -a -f $boardRoot/launcher/install-autostart.sh && echo ready"
            if ($hasLauncher -notcontains 'ready') {
                foreach ($file in @('start.sh', 'supervise.sh', 'install-autostart.sh')) {
                    & $adb -s $serial push (Join-Path $launcher $file) "$boardRoot/launcher/$file"
                    if ($LASTEXITCODE -ne 0) { throw "無法傳送 $file。" }
                }
            }
            $auto = & $adb -s $serial shell "crontab -l 2>/dev/null | grep -F smart-aquarium-autostart"
            if (-not $auto) {
                & $adb -s $serial shell "/bin/bash $boardRoot/launcher/install-autostart.sh"
                if ($LASTEXITCODE -ne 0) { throw '無法設定 UNO Q 開機啟動。' }
            } else {
                & $adb -s $serial shell "/bin/bash $boardRoot/launcher/start.sh"
                if ($LASTEXITCODE -ne 0) { throw '無法啟動 UNO Q 服務。' }
            }
            $addresses = & $adb -s $serial shell 'ip -4 -o addr show scope global'
            foreach ($interface in @('wlan0', 'eth0', 'usb0')) {
                foreach ($address in $addresses) {
                    if ($address -match ('^\d+:\s+' + $interface + '\s+inet\s+([0-9.]+)/')) {
                        Add-AquariumUrl ("http://" + $Matches[1] + ":8080")
                    }
                }
            }
            break
        }
    }
    $cache = Join-Path $launcher 'last-url.txt'
    if (Test-Path $cache) { Add-AquariumUrl ((Get-Content $cache -Raw).Trim()) }
    if (-not $boardFound -and $urls.Count -eq 0) {
        $entered = Read-Host '請輸入 UNO Q 網頁網址，例如 http://192.168.1.10:8080，或接上 USB 後重試'
        Add-AquariumUrl $entered
        if ($urls.Count -eq 0) { throw '請接上 UNO Q 的 USB，或輸入有效的 IPv4 網頁網址。' }
    }
    Write-Host '等待水族箱網頁就緒…'
    $limit = if ($boardFound) { 90 } else { 60 }
    $timer = [System.Diagnostics.Stopwatch]::StartNew()
    while ($timer.Elapsed.TotalSeconds -lt $limit) {
        foreach ($url in $urls) {
            if (Test-AquariumUrl $url) {
                try { Set-Content -Path $cache -Value $url -Encoding ASCII } catch {}
                Write-Host "水族箱已就緒，正在開啟 $url"
                Start-Process $url
                exit 0
            }
        }
        Start-Sleep -Seconds 2
    }
    if (-not $boardFound) {
        throw '找不到可連線的水族箱。請確認 UNO Q 已上電，並連接 USB 或與電腦位於同一網路。'
    }
    throw 'UNO Q 已連線，但網頁服務尚未就緒。請查看 launcher/launcher.log。'
} catch {
    Write-Host $_.Exception.Message -ForegroundColor Red
    exit 1
}
