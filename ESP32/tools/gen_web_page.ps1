# 从 ESP32/web/index.html 生成 ESP32/MIDI_Bridge/web_page.h
#
# 唯一真源是 index.html。这个脚本把整份 HTML 塞进 PAGE_HTML 的 rawliteral。
# 以后改网页只改 index.html，然后跑：
#     powershell -ExecutionPolicy Bypass -File ESP32\tools\gen_web_page.ps1
#
# 历史教训：以前两份手工复制，改一处忘另一处，浏览器一直显示旧界面。

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $root) { $root = (Get-Location).Path }

$src = Join-Path $root 'ESP32\web\index.html'
$dst = Join-Path $root 'ESP32\MIDI_Bridge\web_page.h'

if (-not (Test-Path -LiteralPath $src)) { throw "找不到 $src" }

$html = [System.IO.File]::ReadAllText($src, [System.Text.Encoding]::UTF8)

# rawliteral 的结束标记不能出现在正文里，否则 C++ 编译会断
if ($html.Contains(')rawliteral"')) { throw 'index.html 里出现了 rawliteral 结束标记，会截断字符串' }

$nl   = "`r`n"
$head = '#ifndef WEB_PAGE_H' + $nl +
        '#define WEB_PAGE_H' + $nl + $nl +
        '/* ---------------------------------------------------------------------------' + $nl +
        ' *  内置网页（也是出厂默认界面）' + $nl +
        ' *' + $nl +
        ' *  这个文件是【生成】的，不要手改。' + $nl +
        ' *  唯一真源：ESP32/web/index.html' + $nl +
        ' *  改完真源后跑 ESP32\tools\gen_web_page.ps1 重新生成。' + $nl +
        ' *' + $nl +
        ' *  以前 index.html 和这里各存一份、逐字手工复制，改一处忘另一处，' + $nl +
        ' *  出过好几次"手机打开还是旧界面"的问题，所以改成生成。' + $nl +
        ' * ------------------------------------------------------------------------- */' + $nl + $nl +
        'static const char PAGE_HTML[] = R"rawliteral(' + $nl

$tail = $nl + ')rawliteral";' + $nl + $nl + '#endif' + $nl

[System.IO.File]::WriteAllText($dst, $head + $html + $tail, (New-Object System.Text.UTF8Encoding($false)))

$fi = Get-Item -LiteralPath $dst
Write-Host ("web_page.h 已生成：{0:N0} 字节" -f $fi.Length)
