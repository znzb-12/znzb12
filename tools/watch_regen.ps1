# 监视 CubeMX 重新生成代码:
#   Makefile 或链接脚本被改动后,等 5 秒(等 CubeMX 写完),自动调用 fix_regen.py 修复。
# 用法: 在 VSCode 终端里运行  powershell -NoProfile -ExecutionPolicy Bypass -File tools/watch_regen.ps1
#       或加一个 tasks.json 任务(见文件末尾说明)。
$ErrorActionPreference = "SilentlyContinue"
$wsRoot = Split-Path -Parent $PSScriptRoot
Set-Location $wsRoot

$py = "python"

Write-Host "[watch] 工程: $wsRoot"
Write-Host "[watch] 启动时先检查一遍现状..."
& $py (Join-Path $PSScriptRoot "fix_regen.py") $wsRoot

$watcher = New-Object System.IO.FileSystemWatcher
$watcher.Path = $wsRoot
$watcher.Filter = "*"
$watcher.IncludeSubdirectories = $false
$watcher.NotifyFilter = [System.IO.NotifyFilters]::LastWrite

$action = {
    $name = $Event.SourceEventArgs.Name
    if ($name -eq "Makefile" -or $name -eq "STM32H723VGTx_FLASH.ld") {
        Start-Sleep -Seconds 5   # CubeMX 写文件是连续的,等它写完
        Write-Host ""
        Write-Host "[watch] >>> 检测到 $name 被修改,自动修复中..."
        & python (Join-Path $PSScriptRoot "fix_regen.py") $wsRoot
        Write-Host "[watch] >>> 继续监视中(Ctrl+C 退出)"
    }
}

Register-ObjectEvent -InputObject $watcher -EventName Changed -Action $action | Out-Null
$watcher.EnableRaisingEvents = $true

Write-Host "[watch] 监视已开启:每次 CubeMX regen 后会自动修复 Makefile 和链接脚本"
Write-Host "[watch] Ctrl+C 退出"

try {
    while ($true) { Start-Sleep -Seconds 1 }
}
finally {
    $watcher.EnableRaisingEvents = $false
    $watcher.Dispose()
    Get-EventSubscriber | Unregister-Event
    Write-Host "[watch] 已退出"
}

# 可选:在 .vscode/tasks.json 里加一个任务,一键启动监视(把这段粘进 tasks 数组):
# {
#     "label": "watch regen",
#     "type": "shell",
#     "command": "powershell -NoProfile -ExecutionPolicy Bypass -File tools/watch_regen.ps1",
#     "isBackground": true,
#     "problemMatcher": []
# }
