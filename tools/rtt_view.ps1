# RTT 日志查看器(自动发现 OpenOCD 端口版)
# 用法:
#   1. F5 启动 DAPlink 调试
#   2. 再按一次 F5(继续),让程序跑起来(程序要执行过 BSPLogInit() 才会创建 RTT 控制块)
#   3. 运行 VSCode 任务 "rtt log"
#   4. Ctrl+C 退出查看
$ErrorActionPreference = "SilentlyContinue"

# 0) 找到 OpenOCD 进程,否则提示并退出
$proc = Get-Process -Name "openocd" -ErrorAction SilentlyContinue
if (-not $proc) {
    Write-Host "[rtt_view] 未检测到 OpenOCD 进程。请先 F5 启动 DAPlink 调试。" -ForegroundColor Yellow
    exit 1
}

# 1) 找出 OpenOCD 的监听端口(9090 是 RTT 数据口,cortex-debug 会把控制口开在别的端口)
$ports = @(Get-NetTCPConnection -State Listen -ErrorAction SilentlyContinue |
           Where-Object { $_.OwningProcess -in $proc.Id } |
           ForEach-Object { $_.LocalPort })
if ($ports -notcontains 9090) {
    Write-Host "[rtt_view] OpenOCD 没有监听 9090 端口,检查 openocd_dap.cfg 里的 rtt server 配置。" -ForegroundColor Yellow
    exit 1
}

# 2) 找出"会先说话"的控制端口(telnet 口连接后立刻有 banner;gdb 口是沉默的,不能碰)
$ctlPort = $null
foreach ($p in $ports) {
    if ($p -eq 9090) { continue }
    try {
        $t = New-Object System.Net.Sockets.TcpClient
        $t.Connect("127.0.0.1", $p)
        $ts = $t.GetStream()
        $ts.ReadTimeout = 300
        $bb = New-Object byte[] 256
        $n = 0
        try { $n = $ts.Read($bb, 0, 256) } catch {}
        $t.Close()
        if ($n -gt 0) { $ctlPort = $p; break }
    }
    catch {}
}
Write-Host "[rtt_view] OpenOCD 端口:$($ports -join ', '),控制口:$ctlPort" -ForegroundColor DarkGray

# 3) 连接 9090,反复尝试直到有数据(没数据时对控制口补发 rtt start)
$c = New-Object System.Net.Sockets.TcpClient
try { $c.Connect("127.0.0.1", 9090) }
catch {
    Write-Host "[rtt_view] 无法连接 9090 端口。" -ForegroundColor Yellow
    exit 1
}
$s = $c.GetStream()
$s.ReadTimeout = 600
$buf = New-Object byte[] 1024
Write-Host "[rtt_view] 已连接 9090,等待日志数据..." -ForegroundColor Green

$started = $false
for ($i = 1; $i -le 50; $i++) {
    try {
        $n = $s.Read($buf, 0, 1024)
        if ($n -gt 0) {
            Write-Host -NoNewline ([System.Text.Encoding]::UTF8.GetString($buf, 0, $n))
            $started = $true
            break
        }
    }
    catch {
        # Ctrl+C 不能吞掉:需要向外传播,让 rtt_print.ps1 有机会清理后台 OpenOCD
        if ($_.Exception -is [System.Management.Automation.PipelineStoppedException]) { throw }
    }
    if ($ctlPort) {
        try {
            $t = New-Object System.Net.Sockets.TcpClient
            $t.Connect("127.0.0.1", $ctlPort)
            $ts = $t.GetStream()
            $w = New-Object System.IO.StreamWriter($ts)
            $w.AutoFlush = $true
            $w.WriteLine("rtt start")
            Start-Sleep -Milliseconds 150
            $t.Close()
        }
        catch {}
    }
    if ($i -eq 1 -or $i % 10 -eq 0) {
        Write-Host "[rtt_view] 还没有数据 ($i/50)。若程序停在断点,请在调试界面再按 F5 让它运行。" -ForegroundColor DarkGray
    }
    Start-Sleep -Milliseconds 300
}
if (-not $started) {
    Write-Host "[rtt_view] 50 次重试后仍未收到数据,请确认程序已运行过 BSPLogInit()" -ForegroundColor Yellow
}

# 4) 持续接收并打印日志
Write-Host "[rtt_view] 开始接收日志。Ctrl+C 退出。" -ForegroundColor Green
$s.ReadTimeout = 3000
$idleHintShown = $false
$first = $true
while ($true) {
    try {
        $n = $s.Read($buf, 0, 1024)
    }
    catch {
        # Ctrl+C 不能吞掉:需要向外传播,让 rtt_print.ps1 有机会清理后台 OpenOCD
        if ($_.Exception -is [System.Management.Automation.PipelineStoppedException]) { throw }
        if (-not $idleHintShown -and -not $first) {
            Write-Host "[rtt_view] 3 秒无新数据:若程序被暂停请按 F5 继续;若刚重新烧录过,请重新执行本任务" -ForegroundColor Yellow
            $idleHintShown = $true
        }
        continue
    }
    if ($n -le 0) {
        Write-Host "`n[rtt_view] RTT 连接已断开。" -ForegroundColor Red
        break
    }
    $first = $false
    $idleHintShown = $false
    Write-Host -NoNewline ([System.Text.Encoding]::UTF8.GetString($buf, 0, $n))
}
