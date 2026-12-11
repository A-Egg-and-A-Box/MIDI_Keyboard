<#
  串口自测脚本 —— 绕开串口助手，直接发一帧给 STM32 并检查有没有回 ACK
  ------------------------------------------------------------------
  用法（串口助手必须先关掉，否则端口被占用）：
     右键本文件 → "使用 PowerShell 运行"
  或者命令行：
     powershell -ExecutionPolicy Bypass -File .\uart_test.ps1

  可选参数：
     -Port COM8
     -Hex  "A5 5A 01 0B 00 00 FA"     默认发 HELLO 握手帧
#>
param(
    [string]$Port = "COM8",
    [string]$Hex  = "A5 5A 01 0B 00 00 FA",
    [int]$ListenMs = 1500
)

function Get-Crc8([byte[]]$d) {
    [int]$c = 0
    foreach ($x in $d) {
        $c = $c -bxor $x
        for ($i = 0; $i -lt 8; $i++) {
            if ($c -band 0x80) { $c = (($c -shl 1) -band 0xFF) -bxor 0x07 }
            else               { $c = ($c -shl 1) -band 0xFF }
        }
    }
    return $c
}

Write-Host "==== 可用串口 ====" -ForegroundColor Cyan
[System.IO.Ports.SerialPort]::GetPortNames() | ForEach-Object { Write-Host "  $_" }

$bytes = $Hex -split '\s+' | Where-Object { $_ } | ForEach-Object { [Convert]::ToByte($_, 16) }
Write-Host ""
Write-Host ("将发送 {0} 字节: {1}" -f $bytes.Length, (($bytes | ForEach-Object { "{0:X2}" -f $_ }) -join ' ')) -ForegroundColor Yellow

$sp = New-Object System.IO.Ports.SerialPort
$sp.PortName  = $Port
$sp.BaudRate  = 115200
$sp.Parity    = [System.IO.Ports.Parity]::None
$sp.DataBits  = 8
$sp.StopBits  = [System.IO.Ports.StopBits]::One
$sp.ReadTimeout = 200
$sp.WriteTimeout = 500

try {
    $sp.Open()
} catch {
    Write-Host "打不开 $Port ：$($_.Exception.Message)" -ForegroundColor Red
    Write-Host "→ 先关掉串口助手，或者改 -Port 参数" -ForegroundColor Red
    return
}

Write-Host "已打开 $Port ，开始接收..." -ForegroundColor Green
Start-Sleep -Milliseconds 150
$sp.DiscardInBuffer()
$sp.Write($bytes, 0, $bytes.Length)
Write-Host "发送完成，监听 $ListenMs ms" -ForegroundColor Green

$buf = New-Object 'System.Collections.Generic.List[byte]'
$deadline = (Get-Date).AddMilliseconds($ListenMs)
while ((Get-Date) -lt $deadline) {
    try {
        $n = $sp.BytesToRead
        if ($n -gt 0) {
            $tmp = New-Object 'byte[]' $n
            $null = $sp.Read($tmp, 0, $n)
            $buf.AddRange($tmp)
        }
    } catch { }
    Start-Sleep -Milliseconds 15
}
$sp.Close()
$sp.Dispose()

$b = $buf.ToArray()
Write-Host ""
Write-Host ("收到 {0} 字节" -f $b.Count) -ForegroundColor Cyan

if ($b.Count -eq 0) {
    Write-Host "一帧都没收到 —— 板子没在跑，或者 TX 线断了" -ForegroundColor Red
    return
}

# 逐帧解析
$frames = @()
$bad = 0
$i = 0
while ($i -lt $b.Count - 2) {
    if ($b[$i] -eq 0xA5 -and $b[$i + 1] -eq 0x5A) {
        $len = $b[$i + 5]
        $total = 7 + $len
        if ($i + $total -gt $b.Count) { break }
        $crc = Get-Crc8 ([byte[]]$b[($i + 2)..($i + 5 + $len)])
        $ok = ($crc -eq $b[$i + $total - 1])
        if (-not $ok) { $bad++ }
        $frames += [pscustomobject]@{
            Seq = $b[$i + 4]; Type = $b[$i + 3]; Len = $len; Ok = $ok
            Raw = (($b[$i..($i + $total - 1)] | ForEach-Object { "{0:X2}" -f $_ }) -join ' ')
        }
        $i += $total
    } else { $i++ }
}

Write-Host ("解析出 {0} 帧，CRC 失败 {1} 帧" -f $frames.Count, $bad)
Write-Host "类型分布:" -ForegroundColor Cyan
$frames | Group-Object Type | Sort-Object Name | ForEach-Object {
    $name = switch ([int]$_.Name) {
        0x01 { "MIDI_RAW" } 0x02 { "NOTE" } 0x03 { "PARAM_SET" }
        0x04 { "PARAM_RPT" } 0x05 { "STATE" } 0x06 { "TRANSPORT" }
        0x0B { "HELLO" } 0x7F { "ACK" } default { "未知" }
    }
    Write-Host ("   0x{0:X2} {1,-10} {2} 帧" -f [int]$_.Name, $name, $_.Count)
}

$ack = $frames | Where-Object Type -eq 0x7F
Write-Host ""
if ($ack) {
    Write-Host "★ 收到 ACK，接收方向通了！" -ForegroundColor Green
    $ack | ForEach-Object { Write-Host ("   {0}" -f $_.Raw) -ForegroundColor Green }
    Write-Host "   → 说明 CH340 的 TXD 到 PB11 这根线是好的，命令也被正确解析了" -ForegroundColor Green
} else {
    Write-Host "✗ 没有 ACK —— 字节没进到 STM32 的 PB11" -ForegroundColor Red
    Write-Host "   1) CH340 的 TXD 有没有接到 PB11（右列第 5 脚）？" -ForegroundColor Red
    Write-Host "   2) 是不是接到 PB10（第 6 脚）去了？" -ForegroundColor Red
    Write-Host "   3) 量一下 PB11 对 GND：稳定 3.3V/5V 才算接上，飘忽就是悬空" -ForegroundColor Red
}

Write-Host ""
Write-Host "原始数据（前 400 字节）:" -ForegroundColor DarkGray
Write-Host (($b | Select-Object -First 400 | ForEach-Object { "{0:X2}" -f $_ }) -join ' ') -ForegroundColor DarkGray
