# Generate ESP32/MIDI_Bridge/boot_video.h from ESP32/web/boot_anim.webm
#
# Boot splash clip (VP9 alpha video + Opus audio) embedded into firmware; it does
# not touch the FFat MP3 partition. Source of truth: ESP32/web/boot_anim.webm.
# After replacing the clip, run:
#     powershell -ExecutionPolicy Bypass -File ESP32\tools\gen_boot_video.ps1

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $root) { $root = (Get-Location).Path }

$src = Join-Path $root 'ESP32\web\boot_anim.webm'
$dst = Join-Path $root 'ESP32\MIDI_Bridge\boot_video.h'

if (-not (Test-Path -LiteralPath $src)) { throw "missing $src" }

$bytes = [System.IO.File]::ReadAllBytes($src)
$nl = "`r`n"

$sb = New-Object System.Text.StringBuilder
[void]$sb.Append('#ifndef BOOT_VIDEO_H' + $nl)
[void]$sb.Append('#define BOOT_VIDEO_H' + $nl)
[void]$sb.Append('#include <stdint.h>' + $nl + $nl)
[void]$sb.Append('/* generated file, do not edit. source: ESP32/web/boot_anim.webm */' + $nl)
[void]$sb.Append(('static const uint32_t BOOT_VIDEO_LEN = {0};' + $nl) -f $bytes.Length)
[void]$sb.Append('static const uint8_t BOOT_VIDEO[] PROGMEM = {' + $nl)

for ($i = 0; $i -lt $bytes.Length; $i++) {
    if ($i % 16 -eq 0) { [void]$sb.Append('    ') }
    [void]$sb.Append(('0x{0:X2}' -f $bytes[$i]))
    if ($i -lt $bytes.Length - 1) { [void]$sb.Append(',') }
    if (($i + 1) % 16 -eq 0) { [void]$sb.Append($nl) }
}
[void]$sb.Append($nl + '};' + $nl + $nl)
[void]$sb.Append('#endif' + $nl)

[System.IO.File]::WriteAllText($dst, $sb.ToString(), (New-Object System.Text.UTF8Encoding($false)))
$fi = Get-Item -LiteralPath $dst
Write-Host ("boot_video.h generated: {0:N0} bytes (video {1:N0} bytes)" -f $fi.Length, $bytes.Length)
