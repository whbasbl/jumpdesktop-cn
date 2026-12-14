# Jump Desktop CN - Windows Clean Uninstaller
$ErrorActionPreference = "SilentlyContinue"

$InstallDir = "$env:USERPROFILE\.jumpdesktop-cn"
$Desktop = [Environment]::GetFolderPath("Desktop")
$CnLnk = Join-Path $Desktop "Jump Desktop 中文.lnk"

Write-Host "==============================================" -ForegroundColor Cyan
Write-Host "  Jump Desktop CN - Windows 卸载程序" -ForegroundColor Cyan
Write-Host "==============================================" -ForegroundColor Cyan

# 1. Stop background daemon
Get-CimInstance Win32_Process -ErrorAction SilentlyContinue | Where-Object {
    $_.Name -eq "node.exe" -and $_.CommandLine -like "*jumpdesktop-cn*index.js*"
} | ForEach-Object {
    Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue
}
Write-Host "[OK] 已停止后台汉化守护进程" -ForegroundColor Green

# 2. Remove Desktop shortcut
if (Test-Path $CnLnk) {
    Remove-Item $CnLnk -Force
    Write-Host "[OK] 已删除桌面快捷方式：Jump Desktop 中文.lnk" -ForegroundColor Green
}

# 3. Remove plugin directory
if (Test-Path $InstallDir) {
    Remove-Item $InstallDir -Recurse -Force -ErrorAction SilentlyContinue
    if (Test-Path $InstallDir) {
        Write-Host "[WARN] 若 Jump Desktop 正在运行中，请先完全退出 Jump Desktop 后再手动删除 $InstallDir。" -ForegroundColor Yellow
    } else {
        Write-Host "[OK] 已清理插件目录：$InstallDir" -ForegroundColor Green
    }
}

Write-Host ""
Write-Host "卸载完成！官方 Jump Desktop 文件从未被修改，可继续正常使用。" -ForegroundColor Green
