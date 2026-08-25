# 不用按 F5,一键在终端里看 printf/RTT 日志
# 用法:
#   1. 改完代码:运行任务 "build task" 编译、"download dap" 烧录(这俩本来就不用调试)
#   2. 运行任务 "rtt print",程序里的 printf/LOGINFO 直接打印到当前终端
#   - 已有 OpenOCD 在跑(比如 F5 调试中)则直接复用,只开查看器
#   - 没有则后台起一个纯 RTT 服务的 OpenOCD(不接 GDB、不暂停、不复位程序)
#   - 查看器退出时会把自己启动的 OpenOCD 一起关掉
$ErrorActionPreference = "SilentlyContinue"

$wsRoot = Split-Path -Parent $PSScriptRoot   # tools/ 的上一级 = 工程根目录
Set-Location $wsRoot

$mine = $null
$proc = Get-Process -Name "openocd" -ErrorAction SilentlyContinue
if ($proc) {
    Write-Host "[rtt print] 检测到 OpenOCD 已在运行,直接复用。" -ForegroundColor DarkGray
} else {
    Write-Host "[rtt print] 后台启动 OpenOCD(仅 RTT 服务,不进入调试)..." -ForegroundColor DarkGray
    $stdout = Join-Path $PSScriptRoot "openocd_rtt.log"
    $stderr = Join-Path $PSScriptRoot "openocd_rtt_err.log"
    $p = Start-Process openocd -ArgumentList '-f','openocd_dap.cfg' `
        -WorkingDirectory $wsRoot -WindowStyle Minimized `
        -RedirectStandardOutput $stdout -RedirectStandardError $stderr -PassThru
    $mine = $p.Id
}

# 等 9090 端口就绪(OpenOCD 连不上 DAP 时会自己退出)
$ready = $false
for ($i = 1; $i -le 40; $i++) {
    if (Get-NetTCPConnection -State Listen -LocalPort 9090 -ErrorAction SilentlyContinue) { $ready = $true; break }
    if ($mine -and -not (Get-Process -Id $mine -ErrorAction SilentlyContinue)) { break }
    Start-Sleep -Milliseconds 250
}
if (-not $ready) {
    Write-Host "[rtt print] OpenOCD 启动失败,请检查 DAP 是否插好。日志尾部:" -ForegroundColor Red
    if ($stderr -and (Test-Path $stderr)) { Get-Content $stderr -Tail 10 }
    if ($stdout -and (Test-Path $stdout)) { Get-Content $stdout -Tail 10 }
    exit 1
}

try {
    & (Join-Path $PSScriptRoot "rtt_view.ps1")
} finally {
    if ($mine -and (Get-Process -Id $mine -ErrorAction SilentlyContinue)) {
        Stop-Process -Id $mine -Force
        Write-Host "[rtt print] 已关闭后台 OpenOCD。" -ForegroundColor DarkGray
    }
}
