# Jump Desktop CN - Windows One-Click Installer
# Zero modification to official Jump Desktop files.
$ErrorActionPreference = "Stop"

$RepoRawUrl = "https://raw.githubusercontent.com/whbasbl/jumpdesktop-cn/main"
$InstallDir = "$env:USERPROFILE\.jumpdesktop-cn"

Write-Host "==============================================" -ForegroundColor Cyan
Write-Host "  Jump Desktop CN - Windows 汉化插件安装程序" -ForegroundColor Cyan
Write-Host "==============================================" -ForegroundColor Cyan
Write-Host ""

# 1. Detect Jump Desktop installation
function Find-JumpClient {
    $regPaths = @(
        "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*",
        "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*",
        "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*"
    )
    $item = Get-ItemProperty $regPaths -ErrorAction SilentlyContinue |
        Where-Object { $_.DisplayName -eq "Jump Desktop" -and $_.InstallLocation } |
        Select-Object -First 1
    if ($item) {
        $cand = Join-Path $item.InstallLocation "JumpClient.exe"
        if (Test-Path $cand) { return $cand }
    }
    $proto = (Get-ItemProperty "HKCU:\SOFTWARE\Classes\jump\shell\open\command" -ErrorAction SilentlyContinue)."(default)"
    if ($proto -and $proto -match '([A-Za-z]:\\[^"\r\n]+JumpClient\.exe)') {
        if (Test-Path $matches[1]) { return $matches[1] }
    }
    $cands = @(
        "$env:ProgramFiles\Phase Five Systems\Jump Desktop\JumpClient.exe",
        "${env:ProgramFiles(x86)}\Phase Five Systems\Jump Desktop\JumpClient.exe",
        "D:\Programs\Phase Five Systems\Jump Desktop\JumpClient.exe"
    )
    foreach ($c in $cands) {
        if (Test-Path $c) { return $c }
    }
    return $null
}

$jumpExe = Find-JumpClient
if (-not $jumpExe) {
    Write-Host "[WARN] 未自动检测到 JumpClient.exe，安装后请在 $InstallDir\config.json 中填写 jumpClientPath。" -ForegroundColor Yellow
} else {
    Write-Host "[OK] 已检测到 Jump Desktop: $jumpExe" -ForegroundColor Green
}

# 2. Check Node.js
$nodeCmd = Get-Command node -ErrorAction SilentlyContinue
if (-not $nodeCmd -and (Test-Path "$env:ProgramFiles\nodejs\node.exe")) {
    $nodeCmd = Get-Command "$env:ProgramFiles\nodejs\node.exe"
}
if (-not $nodeCmd) {
    Write-Host "未检测到 Node.js，正在尝试自动安装 Node.js LTS..." -ForegroundColor Yellow
    if (Get-Command winget -ErrorAction SilentlyContinue) {
        winget install --id OpenJS.NodeJS.LTS --source winget --silent --accept-package-agreements --accept-source-agreements
        $env:Path = [System.Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path", "User")
    } else {
        Write-Host "[ERROR] 请先安装 Node.js 18+ (https://nodejs.org/) 后重试。" -ForegroundColor Red
        exit 1
    }
}
Write-Host "[OK] Node.js 就绪" -ForegroundColor Green

# 3. Stop any running old daemon
Get-CimInstance Win32_Process -ErrorAction SilentlyContinue | Where-Object {
    $_.Name -eq "node.exe" -and $_.CommandLine -like "*jumpdesktop-cn*index.js*"
} | ForEach-Object {
    Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue
}

# 4. Copy plugin files to ~/.jumpdesktop-cn
New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null

$rootFiles = @("index.js", "i18n_zh.json", "launch-jumpdesktop.vbs", "uninstall.ps1", "package.json")
foreach ($f in $rootFiles) {
    $dst = Join-Path $InstallDir $f
    if ($PSScriptRoot -and (Test-Path (Join-Path $PSScriptRoot $f))) {
        Copy-Item (Join-Path $PSScriptRoot $f) $dst -Force
    } else {
        Invoke-WebRequest -Uri "$RepoRawUrl/$f" -OutFile $dst -UseBasicParsing
    }
}

# Preserve existing config.json if already present, otherwise copy & write detected path
$cfgDst = Join-Path $InstallDir "config.json"
if (-not (Test-Path $cfgDst)) {
    if ($PSScriptRoot -and (Test-Path (Join-Path $PSScriptRoot "config.json"))) {
        Copy-Item (Join-Path $PSScriptRoot "config.json") $cfgDst -Force
    } else {
        Invoke-WebRequest -Uri "$RepoRawUrl/config.json" -OutFile $cfgDst -UseBasicParsing
    }
    if ($jumpExe) {
        $cfg = Get-Content $cfgDst -Raw -Encoding UTF8 | ConvertFrom-Json
        $cfg.jumpClientPath = $jumpExe
        $cfg | ConvertTo-Json -Depth 4 | Set-Content $cfgDst -Encoding UTF8
    }
}

# Copy compiled binaries (jumpdesktop_zh.dll + injector.exe)
$bins = @("jumpdesktop_zh.dll", "injector.exe")
foreach ($b in $bins) {
    $dst = Join-Path $InstallDir $b
    $localDist = if ($PSScriptRoot) { Join-Path $PSScriptRoot "dist\$b" } else { "" }
    $localRoot = if ($PSScriptRoot) { Join-Path $PSScriptRoot $b } else { "" }
    if ($localDist -and (Test-Path $localDist)) {
        Copy-Item $localDist $dst -Force
    } elseif ($localRoot -and (Test-Path $localRoot)) {
        Copy-Item $localRoot $dst -Force
    } else {
        Invoke-WebRequest -Uri "$RepoRawUrl/dist/$b" -OutFile $dst -UseBasicParsing
    }
}
Write-Host "[OK] 已安装汉化插件文件至 $InstallDir" -ForegroundColor Green

# 5. Create Desktop one-click shortcut "Jump Desktop 中文.lnk"
$desktop = [Environment]::GetFolderPath("Desktop")
$ws = New-Object -ComObject WScript.Shell
$vbsPath = Join-Path $InstallDir "launch-jumpdesktop.vbs"
$iconLoc = if ($jumpExe) { "$jumpExe,0" } else { "$env:SystemRoot\System32\shell32.dll,15" }

$cnLnk = Join-Path $desktop "Jump Desktop 中文.lnk"
$lnk = $ws.CreateShortcut($cnLnk)
$lnk.TargetPath = "$env:SystemRoot\System32\wscript.exe"
$lnk.Arguments = "`"$vbsPath`""
$lnk.WorkingDirectory = $InstallDir
$lnk.IconLocation = $iconLoc
$lnk.Description = "Jump Desktop 中文版（零修改官方文件 · 守护注入 · 外置词典热重载）"
$lnk.Save()
Write-Host "[OK] 已创建桌面一键快捷方式：Jump Desktop 中文" -ForegroundColor Green

# 6. Start background auto-injection daemon immediately
& "$env:SystemRoot\System32\wscript.exe" $vbsPath /daemon-only
Start-Sleep -Seconds 1

Write-Host ""
Write-Host "==============================================" -ForegroundColor Green
Write-Host "  安装完成！官方 Jump Desktop 安装目录零修改" -ForegroundColor Green
Write-Host "==============================================" -ForegroundColor Green
Write-Host "使用方式：" -ForegroundColor Cyan
Write-Host "  1. 双击桌面「Jump Desktop 中文」一键启动（首帧即中文，零闪烁）。"
Write-Host "  2. 后台守护进程已就绪：即使直接点原版图标或 jump:// 链接也会自动热注入汉化。"
Write-Host "  3. 实时切换中/英文：node `"$InstallDir\index.js`" --toggle"
Write-Host "  4. 查看运行状态：  node `"$InstallDir\index.js`" --status"
Write-Host "  5. 修改翻译词典：  直接编辑 `"$InstallDir\i18n_zh.json`"，保存后约 1.5 秒自动热重载。"
Write-Host ""
