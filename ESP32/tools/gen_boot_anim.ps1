# 从 ESP32/web/boot/ 生成 ESP32/MIDI_Bridge/boot_anim.h
#
# 开机动画资源：预抠像奶蛙帧序列的 WebP 雪碧图（带 alpha）+ 一段 Opus 笑声。
# 全部内嵌固件 app 分区，不占 FFat 曲库盘。真源是 ESP32/web/boot/ 下的
# sheet_0..N.webp（每张 5 列 x 4 行，每格 300x480）和 audio.opus。
# 替换素材后运行：
#     powershell -ExecutionPolicy Bypass -File ESP32\tools\gen_boot_anim.ps1

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $root) { $root = (Get-Location).Path }

$dir = Join-Path $root 'ESP32\web\boot'
$dst = Join-Path $root 'ESP32\MIDI_Bridge\boot_anim.h'

$sheets = @(Get-ChildItem -LiteralPath $dir -Filter 'sheet_*.webp' |
    Sort-Object { [int]($_.BaseName -replace '^sheet_', '') })
$audioPath = Join-Path $dir 'audio.opus'
if ($sheets.Count -eq 0) { throw "找不到雪碧图 $dir\sheet_*.webp" }
if (-not (Test-Path -LiteralPath $audioPath)) { throw "找不到 $audioPath" }

$nl = "`r`n"
$sb = New-Object System.Text.StringBuilder

function Add-Hex([byte[]]$bytes) {
    for ($i = 0; $i -lt $bytes.Length; $i += 16) {
        $end = [Math]::Min($i + 16, $bytes.Length)
        $parts = for ($j = $i; $j -lt $end; $j++) { '0x{0:X2}' -f $bytes[$j] }
        $tail = if ($end -lt $bytes.Length) { ',' } else { '' }
        [void]$sb.Append('    ' + ($parts -join ',') + $tail + $nl)
    }
}

$lens = @()
$offs = @()
$all = New-Object System.Collections.Generic.List[byte]
$total = 0
foreach ($s in $sheets) {
    $b = [System.IO.File]::ReadAllBytes($s.FullName)
    $lens += $b.Length
    $offs += $total
    $all.AddRange($b)
    $total += $b.Length
}
$audio = [System.IO.File]::ReadAllBytes($audioPath)

[void]$sb.Append('#ifndef BOOT_ANIM_H' + $nl)
[void]$sb.Append('#define BOOT_ANIM_H' + $nl)
[void]$sb.Append('#include <stdint.h>' + $nl + $nl)
[void]$sb.Append('/* generated file, do not edit. source: ESP32/web/boot/ (webp sheets + audio.opus)' + $nl)
[void]$sb.Append('   5 cols x 4 rows per sheet, 300x480 per frame, 91 frames @12fps, alpha WebP */' + $nl + $nl)
[void]$sb.Append(('#define BOOT_SHEET_N {0}' + $nl + $nl) -f $sheets.Count)

[void]$sb.Append('static const uint32_t BOOT_SHEET_LEN[' + $sheets.Count + '] = { ' + ($lens -join ',') + ' };' + $nl)
[void]$sb.Append('static const uint32_t BOOT_SHEET_OFF[' + $sheets.Count + '] = { ' + ($offs -join ',') + ' };' + $nl + $nl)
[void]$sb.Append('static const uint8_t BOOT_SHEET_DATA[] PROGMEM = {' + $nl)
Add-Hex $all.ToArray()
[void]$sb.Append('};' + $nl + $nl)

[void]$sb.Append(('static const uint32_t BOOT_AUDIO_LEN = {0};' + $nl) -f $audio.Length)
[void]$sb.Append('static const uint8_t BOOT_AUDIO[] PROGMEM = {' + $nl)
Add-Hex $audio
[void]$sb.Append('};' + $nl + $nl)
[void]$sb.Append('#endif' + $nl)

[System.IO.File]::WriteAllText($dst, $sb.ToString(), (New-Object System.Text.UTF8Encoding($false)))
Write-Host ("boot_anim.h generated: {0} sheets {1:N0} bytes + audio {2:N0} bytes" -f $sheets.Count, $total, $audio.Length)