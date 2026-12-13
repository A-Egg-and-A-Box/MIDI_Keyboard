/**
 * ============================================================================
 *  MIDI Keyboard Web Bridge  ——  ESP32-S3-N16R8 NANO
 * ============================================================================
 *
 *  作用：把 STM32 的 USART3 变成浏览器能直接访问的 WebSocket 通道。
 *
 *        ┌───────────┐  USART3   ┌──────────────┐   WiFi     ┌──────────┐
 *        │  STM32    │ 115200bps │  ESP32-S3    │ WebSocket  │ 手机 /   │
 *        │ F103C8T6  │◄─────────►│  N16R8 NANO  │◄──────────►│ 电脑     │
 *        └───────────┘ PB10/PB11 └──────────────┘   :81      └──────────┘
 *
 *  ---------------------------------------------------------------------------
 *  设计原则：ESP32 只当"透明管道"，一个字节都不解释。
 *
 *    上行：UART 收到的字节  → 原样打包成 WebSocket 二进制帧 → 浏览器
 *    下行：浏览器发来的二进制帧 → 原样写进 UART → STM32
 *
 *  为什么要这样：
 *    协议（帧头 A5 5A、CRC8、命令码）的逻辑只写一份，放在网页的 JS 里。
 *    以后 STM32 那边加新帧类型，这个 ESP32 固件永远不用重烧 —— 它不认识
 *    协议，也就不需要跟着改。ESP32 只要保证"字节不少、顺序不乱、延迟够低"。
 *
 *  ---------------------------------------------------------------------------
 *  硬件接线（3 根线，必须交叉）：
 *
 *        STM32 PB10 (USART3_TX) ────► ESP32 GPIO17 (RX)
 *        STM32 PB11 (USART3_RX) ◄──── ESP32 GPIO18 (TX)
 *        STM32 GND              ─────  ESP32 GND        ← 必须共地！
 *
 *    两边都是 3.3V 逻辑，电平直接兼容，不需要电平转换模块。
 *    注意：ESP32 的 IO 不耐 5V，别把 5V 信号接进来。
 *
 *  供电（重要）：
 *    ESP32 插自己的 Type-C（充电宝 / 手机充电头），只跟 Blue Pill 共地。
 *    不要从 Blue Pill 的 5V 引脚取电：那块板子的 AMS1117 本身是从 USB
 *    的 500mA 里取的，再带 STM32 + VS1053 + OLED + ESP32，WiFi 一发射
 *    （峰值 350~500mA）就掉压，表现为 ESP32 反复重启、WiFi 反复断开。
 *
 *  ---------------------------------------------------------------------------
 *  Arduino IDE 必须设置的 4 项（选错就跑不起来，这是 N16R8 板子的经典坑）：
 *
 *    Board            : ESP32S3 Dev Module
 *    Flash Size       : 16MB (128Mb)
 *    PSRAM            : OPI PSRAM           ← R8 是 Octal PSRAM，选 QSPI 会崩
 *    USB CDC On Boot  : Enabled             ← 不开的话串口监视器一片空白
 *
 *  分区表建议：16M Flash (3MB APP / 9.9MB FATFS)
 *
 *  依赖库（库管理器搜 "arduinoWebSockets"，作者 Markus Sattler）：
 *    arduinoWebSockets  >= 2.4.0
 *
 *  ---------------------------------------------------------------------------
 *  引脚选择依据（为什么是 17 / 18）：
 *    避开 GPIO19/20 —— 原生 USB D-/D+，板上 Type-C 直连，占用会掉线
 *    避开 GPIO0    —— BOOT 按键
 *    避开 GPIO45/46 —— strapping 脚，说明书自己写了"不要加上拉，否则无法工作"
 *    避开 GPIO48   —— 板载 WS2812 状态灯
 *    避开 GPIO37   —— 与内置 Octal PSRAM 相关，不稳
 *    避开 GPIO39~42 —— JTAG（MTCK/MTDO/MTDI/MTMS），占了就没法在线调试
 *    GPIO17/18 在右侧排针第 7、8 脚，彼此相邻，走线最短，且全部条件都满足。
 *    （ESP32-S3 的 UART 可以映射到任意 GPIO，所以不用管"默认串口脚"这回事）
 *
 * ============================================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <ESPmDNS.h>
#include <esp_arduino_version.h>

/* ===========================================================================
 *  1. 可调配置
 * =========================================================================== */

/* 热点名称 / 密码：手机连这个就能打开网页，完全不依赖现场 WiFi，演示最稳。
   注意密码至少要 8 位，否则 ESP32 会拒绝开热点（返回失败，但不报错）。 */
static const char *AP_SSID = "MIDI-Keyboard";
static const char *AP_PASS = "midi123456";

/* 如果想连实验室/家里的路由器（手机和电脑在同一网段时也能访问），
   把下面两行填上；留空则一直用热点模式。 */
static const char *STA_SSID = "";
static const char *STA_PASS = "";

/* UART 引脚：必须和接线一致
 *   ESP32 GPIO17 (RX) ←── STM32 PB10 (USART3_TX)
 *   ESP32 GPIO18 (TX) ──→ STM32 PB11 (USART3_RX) */
#define PIN_UART_RX   17
#define PIN_UART_TX   18
#define LINK_BAUD     921600        /* MP3 码流要走这条线，115200 跑不动 */

#define HTTP_PORT     80
#define WS_PORT       81

/* 板载状态灯（NANO 板丝印 LED-GPIO48），WS2812 单线 RGB */
#define PIN_RGB       48

/* ===========================================================================
 *  2. 全局对象
 * =========================================================================== */

WebServer        http(HTTP_PORT);
WebSocketsServer ws(WS_PORT);

/* 曲库与播放器：FAT 分区存 .mid，解析成事件表，按毫秒把 NOTE 帧喂给 STM32。
   以前这套活在 STM32 里（6KB Flash + 20ms 定时器 + 录制向导），现在搬过来了。 */
#include "midi_player.h"

/* 联网扩展：连路由器、从 GitHub 拉网页、放 MP3。
   要放在 midi_player.h 之后——它用到了那边声明的 plSendFrame()。 */
#include "net_ext.h"

/* ===========================================================================
 *  3. 状态灯
 *    红   = 热点模式，等待连接
 *    绿   = 已连上路由器
 *    蓝   = 有网页连上来
 *    灭   = 网页断开后回到待机
 * =========================================================================== */

static void led(uint8_t r, uint8_t g, uint8_t b)
{
    /* core 3.x 把 neopixelWrite 改名成 rgbLedWrite（旧名还能用，但会报废弃警告）。
       这里按版本自动选，2.x / 3.x 都能编译通过。 */
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    rgbLedWrite(PIN_RGB, r, g, b);
#else
    neopixelWrite(PIN_RGB, r, g, b);
#endif
}

/* ===========================================================================
 *  4. 上行：UART → WebSocket
 *
 *  为什么要"攒一下再发"：
 *    一个 MIDI 音符帧只有 10 个字节，如果每来一个字节就发一次 WebSocket，
 *    每帧光 TCP/WS 头就有 6 个字节开销，而且 STM32 是连续吐字节的，
 *    逐字节发会让手机处理几千个微小消息，明显卡顿。
 *    这里的策略是：收到字节后最多再等 3ms（等这一串吐完），或者攒满
 *    512 字节就发。3ms 对人耳完全无感，但能把一整帧（甚至连续几帧）
 *    合成一个 WebSocket 消息，效率高很多。
 *
 *    注意：不能等太久。STM32 每 500ms 会推一次状态，如果攒 50ms 才发，
 *    网页上的"参数滑块"就会明显拖尾。
 * =========================================================================== */

/* 921600 下每毫秒 92 字节。上传 mp3、写 FAT 这类操作会让 loop 停几十毫秒，
   512 的缓冲一两下就被冲满，帧被拦腰截断，网页上看到的 STATE 就会断档。
   收到 2KB 才 flush 一次，代价是 WS 消息可以大一点，但抗抖动强得多。 */
#define UP_BUF_SIZE   2048
#define UP_HOLD_MS    3

static uint8_t  upBuf[UP_BUF_SIZE];
static size_t   upLen      = 0;
static uint32_t lastByteTs = 0;

static void uplinkFlush(void)
{
    if (upLen == 0) return;

    if (ws.connectedClients() > 0) {
        ws.broadcastBIN(upBuf, upLen);
    }
    upLen = 0;
}

static void uartPump(void)
{
    /* 先把此刻所有能读的都读进来 */
    while (Serial1.available() > 0) {
        int c = Serial1.read();
        if (c < 0) break;

        if (upLen >= UP_BUF_SIZE) uplinkFlush();   /* 溢出保护 */

        upBuf[upLen++] = (uint8_t)c;
        lastByteTs = millis();

        neFeedAck((uint8_t)c);      /* 顺带镜像解析，只为抓 STM32 的流控 ACK */
    }

    /* 再判断要不要发出去：攒满了，或者线路已经安静 3ms 了 */
    if (upLen > 0) {
        if (upLen >= UP_BUF_SIZE || (uint32_t)(millis() - lastByteTs) >= UP_HOLD_MS) {
            uplinkFlush();
        }
    }
}

/* ===========================================================================
 *  4.5 组帧：播放器要主动往 STM32 发 NOTE / CH_PROG / PLAYER / PANIC
 *
 *  网页发下来的帧是"整条透传"的（JS 自己组好），而播放器在 C++ 这边，
 *  就得自己算一遍 CRC8、自己拼帧头。参数必须和 STM32 的 link.h 一模一样：
 *    A5 5A | VER=01 | TYPE | SEQ | LEN | PAYLOAD | CRC8(poly 0x07, init 0x00)
 * =========================================================================== */

static uint8_t txSeq = 0;

static uint8_t crc8Upd(uint8_t crc, uint8_t dat)
{
    crc ^= dat;
    for (int i = 0; i < 8; i++) {
        crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
    }
    return crc;
}

void plSendFrame(uint8_t type, const uint8_t *p, uint8_t n)
{
    if (n > 250) return;                 /* 帧长上限：6 字节头 + 250 + CRC */

    /* 静态：一次 258 字节，放在 loop task 的栈上会和调用方叠起来吃栈，
       而且这里是被 MP3 码流高频调用的，反复压栈没必要。 */
    static uint8_t buf[258];
    uint16_t i = 0;                      /* 257 字节会溢出 uint8_t，必须用 16 位 */
    uint8_t c = 0;

    buf[i++] = 0xA5;
    buf[i++] = 0x5A;

    buf[i++] = 0x01;    c = crc8Upd(c, 0x01);
    buf[i++] = type;    c = crc8Upd(c, type);
    buf[i++] = txSeq;   c = crc8Upd(c, txSeq);
    txSeq++;
    buf[i++] = n;       c = crc8Upd(c, n);

    for (uint8_t k = 0; k < n; k++) {
        buf[i++] = p[k];
        c = crc8Upd(c, p[k]);
    }
    buf[i++] = c;

    /* 这里是唯一可能把 loop 挂死的地方：TX 环写满时 uart_write_bytes 会
       一直等 STM32 把数据读走。STM32 在喂 VS1053 的时候会连续几百毫秒
       不碰串口，等下去就是 HTTP 全面超时。
       空间不够就丢掉这一帧（少一个音符，但 loop 能继续跑）。 */
    if (Serial1.availableForWrite() < (int)i) return;
    Serial1.write(buf, i);
}

/* ===========================================================================
 *  5. 下行：WebSocket → UART
 * =========================================================================== */

static void onWsEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t len)
{
    switch (type) {

    case WStype_CONNECTED: {
        IPAddress ip = ws.remoteIP(num);
        Serial.printf("[WS] 网页 #%u 已连接，来自 %s\n", num, ip.toString().c_str());
        led(0, 0, 40);
        break;
    }

    case WStype_DISCONNECTED:
        Serial.printf("[WS] 网页 #%u 断开，还剩 %u 个\n", num, ws.connectedClients());
        if (ws.connectedClients() == 0) led(0, 20, 0);
        break;

    case WStype_BIN:
        /* 核心：原样透传给 STM32，不做任何解释。
           同样不能盲写：网页一次发来的可能是一串 512 字节的 MIDI 帧，
           TX 环装不下就会把 ws.loop() 一起拖死。 */
        if (len > 0 && Serial1.availableForWrite() >= (int)len) {
            Serial1.write(payload, len);
        }
        break;

    case WStype_TEXT:
        /* 文本帧只用来做延迟探测，不参与业务 */
        if (len == 1 && payload[0] == 'P') ws.sendTXT(num, "P");
        break;

    default:
        break;
    }
}

/* ===========================================================================
 *  6. 网页
 *
 *  这份 HTML 直接编译进固件（不占文件系统，不用 LittleFS 上传，烧一次就带着）。
 *  里面的 JS 负责：
 *    - CRC8 计算（poly 0x07 / init 0x00，与 STM32 的 link.c 完全一致）
 *    - 组帧 / 拆帧（帧头 A5 5A，格式见 README 第 9 章）
 *    - 按键 → NOTE 帧，滑块 → PARAM_SET 帧
 *    - 把收到的帧翻译成人话打到日志里
 * =========================================================================== */

static const char PAGE_HTML[] = R"rawliteral(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>MIDI 键盘</title>
<style>
:root{--bg:#0d1117;--fg:#e6edf3;--dim:#8b949e;--card:#161b22;--line:#30363d;
      --acc:#2f81f7;--ok:#3fb950;--bad:#f85149;--warn:#d29922;--key:#21262d}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;background:var(--bg);color:var(--fg);
     font:14px/1.55 -apple-system,"Segoe UI","PingFang SC","Microsoft YaHei",sans-serif}
.wrap{max-width:780px;margin:0 auto;padding:14px 14px 44px}
header{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin-bottom:14px}
h1{font-size:16px;margin:0;font-weight:600;letter-spacing:.5px}
.dots{margin-left:auto;display:flex;gap:11px;font-size:11px;color:var(--dim)}
.dot{display:flex;align-items:center;gap:5px}
.dot i{width:7px;height:7px;border-radius:50%;background:#484f58;display:block;transition:.2s}
.dot.on i{background:var(--ok);box-shadow:0 0 6px var(--ok)}
.dot.err i{background:var(--bad);box-shadow:0 0 6px var(--bad)}
.card{background:var(--card);border:1px solid var(--line);border-radius:11px;
      padding:13px;margin-bottom:11px}
.card h2{font-size:11px;color:var(--dim);margin:0 0 11px;font-weight:500;letter-spacing:1.2px;
      display:flex;align-items:center;gap:8px}
.card h2 em{font-style:normal;color:var(--acc);margin-left:auto;font-size:11px;letter-spacing:0}
/* 当前界面条 */
.screen{background:linear-gradient(180deg,#1b2230,#161b22)}
.srow{display:flex;align-items:baseline;gap:9px}
#scrName{font-size:15px;font-weight:600;color:var(--fg)}
#scrHint{font-size:11px;color:var(--dim);line-height:1.4}
.bar{height:4px;background:#21262d;border-radius:2px;margin-top:10px;overflow:hidden}
.bar i{display:block;height:100%;width:0;background:var(--acc);transition:width .3s}
/* 琴键 */
.keys{display:grid;grid-template-columns:repeat(5,1fr);gap:7px}
.key{background:var(--key);border:1px solid var(--line);border-radius:8px;
     padding:13px 0 11px;text-align:center;
     user-select:none;touch-action:none;transition:background .06s,transform .06s;
     cursor:pointer;color:#c9d1d9;position:relative}
.key b{display:block;font-size:13px;font-weight:600;line-height:1.2}
.key s{display:block;text-decoration:none;font-size:9px;color:#6e7681;margin-top:2px}
.key.press{background:var(--acc);border-color:var(--acc);color:#fff;transform:scale(.95)}
.key.press s{color:#cfe3ff}
/* 自动演奏时的灯：绿框，和手按的蓝底区分开；手按的优先 */
.key.auto:not(.press){background:#1b3a26;border-color:#3fb950;color:#fff;
     box-shadow:0 0 10px #3fb95055}
.key.auto:not(.press) s{color:#8fd6a3}
/* 滑块 */
.row{display:flex;align-items:center;gap:11px;margin-bottom:11px}
.row:last-child{margin-bottom:0}
.row label{width:52px;font-size:12px;color:var(--dim);flex:none}
.row input[type=range]{flex:1;-webkit-appearance:none;height:4px;border-radius:2px;
     background:#30363d;outline:none}
.row input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:17px;height:17px;
     border-radius:50%;background:var(--acc);cursor:pointer}
.row .val{width:78px;text-align:right;font-size:12px;color:var(--fg);flex:none;
     font-variant-numeric:tabular-nums;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
/* 开关 */
.sw{width:46px;height:24px;border-radius:12px;background:#30363d;position:relative;
    cursor:pointer;flex:none;transition:.2s;border:none;padding:0}
.sw::after{content:"";position:absolute;top:3px;left:3px;width:18px;height:18px;
    border-radius:50%;background:#8b949e;transition:.2s}
.sw.on{background:var(--acc)}
.sw.on::after{left:25px;background:#fff}
/* 按钮 */
.btn{background:var(--key);border:1px solid var(--line);color:var(--fg);
     border-radius:7px;padding:9px 15px;font-size:13px;cursor:pointer;transition:.15s}
.btn:hover{border-color:var(--acc);color:#fff}
.btn:active{transform:scale(.97)}
.btn:disabled{opacity:.35;cursor:not-allowed}
.btns{display:flex;gap:8px;flex-wrap:wrap}
/* 面板按键：删了（没有菜单了） */
/* 曲库 */
.np{background:#0f1620;border:1px solid var(--line);border-radius:9px;padding:11px;margin-bottom:11px}
.nptop{display:flex;align-items:baseline;gap:8px;font-size:12px}
#npName{font-weight:600;color:var(--fg);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#npTime{margin-left:auto;color:var(--dim);font-variant-numeric:tabular-nums;flex:none}
.songs{margin-top:4px;max-height:320px;overflow-y:auto}
.song{display:flex;align-items:center;gap:9px;padding:9px 10px;border-radius:8px;
      border:1px solid transparent;cursor:pointer;transition:.12s}
.song:hover{background:#1c2230;border-color:var(--line)}
.song.on{background:#1f6feb22;border-color:var(--acc)}
.song .nm{font-size:13px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;flex:1}
.song .sz{font-size:10px;color:var(--dim);flex:none;font-variant-numeric:tabular-nums}
.song .del{background:none;border:none;color:#6e7681;font-size:15px;line-height:1;
      cursor:pointer;padding:2px 4px;flex:none}
.song .del:hover{color:var(--bad)}
.empty{font-size:12px;color:var(--dim);padding:14px 4px;text-align:center}
.btn.primary{background:#1f6feb;border-color:#1f6feb;color:#fff}
.btn.primary:hover{background:#388bfd;color:#fff}
/* 日志 */
#logtxt{background:#010409;border-radius:7px;padding:9px;height:165px;overflow-y:auto;
     font:11px/1.7 ui-monospace,Consolas,monospace;color:#8b949e;white-space:pre-wrap;
     word-break:break-all}
.tx{color:#58a6ff}.rx{color:#3fb950}.er{color:#f85149}.wr{color:#d29922}
.tip{font-size:12px;color:var(--warn);margin-top:9px;line-height:1.6}
.note{font-size:12px;color:var(--dim);line-height:1.7}
.note b{color:var(--fg)}
.note code{background:#21262d;border-radius:4px;padding:1px 5px;font-size:11px;
     color:#79c0ff;font-family:ui-monospace,Consolas,monospace}
.note ul{margin:7px 0 0;padding-left:18px}
.note li{margin-bottom:5px}
.kbd{display:inline-block;min-width:17px;text-align:center;background:#21262d;
     border:1px solid var(--line);border-bottom-width:2px;border-radius:4px;
     padding:0 4px;font-size:10px;color:#c9d1d9;margin:0 1px}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <h1>MIDI 键盘 · 网页控制台</h1>
    <div class="dots">
      <span class="dot" id="dWifi"><i></i>WiFi</span>
      <span class="dot" id="dWs"><i></i>连接</span>
      <span class="dot" id="dStm"><i></i>STM32</span>
    </div>
  </header>

  <div class="card screen">
    <div class="srow"><span id="scrName">待机</span><span id="scrHint">正在等 STM32 上线…</span></div>
    <div class="bar"><i id="scrBar"></i></div>
  </div>

  <div class="card">
    <h2>琴键<em id="keyInfo">C 大调 · 八度 5</em></h2>
    <div class="keys" id="keys"></div>
    <div class="tip" id="keyTip"></div>
  </div>

  <div class="card">
    <h2>旋钮 1 页 · 音色 · 音域 · 音量<em>对应 OLED 第 1 页</em></h2>
    <div class="row"><label>乐器</label>
      <input type="range" id="sIns" min="0" max="127" value="0">
      <span class="val" id="vIns">1 大钢琴</span></div>
    <div class="row"><label>八度</label>
      <input type="range" id="sOct" min="1" max="7" value="5">
      <span class="val" id="vOct">5 (C4)</span></div>
    <div class="row"><label>大调</label>
      <input type="range" id="sMaj" min="0" max="11" value="0">
      <span class="val" id="vMaj">C 大调</span></div>
    <div class="row" style="margin-top:11px"><label>音量</label>
      <input type="range" id="sVol" min="0" max="127" value="125">
      <span class="val" id="vVol">125</span></div>
    <div class="tip">音量是芯片级总音量（SCI_VOL），<b>旋钮上没有这一档</b>，只能在这里改。
      OLED 第 1 页第 4 行显示的就是同一个数。</div>
  </div>

  <div class="card">
    <h2>旋钮 2 页 · 音效<em>对应 OLED 第 2 页</em></h2>
    <div class="row"><label>延音</label>
      <button class="sw" id="bDam"></button>
      <span class="val" id="vDam">关闭</span></div>
    <div class="row"><label>表情</label>
      <input type="range" id="sExp" min="0" max="127" value="120">
      <span class="val" id="vExp">120</span></div>
    <div class="row"><label>混响</label>
      <input type="range" id="sRev" min="0" max="127" value="0">
      <span class="val" id="vRev">0</span></div>
    <div class="row"><label>合唱</label>
      <input type="range" id="sCho" min="0" max="127" value="0">
      <span class="val" id="vCho">0</span></div>
    <div class="row"><label>调制</label>
      <input type="range" id="sMod" min="0" max="127" value="0">
      <span class="val" id="vMod">0</span></div>
  </div>

  <div class="card">
    <h2>曲库<em id="fsInfo">读取中…</em></h2>
    <div class="btns" style="margin-bottom:11px">
      <button class="btn primary" id="bUp" onclick="document.getElementById('fileIn').click()">上传 .mid</button>
      <button class="btn" onclick="loadSongs()">刷新</button>
      <input type="file" id="fileIn" accept=".mid,.midi" multiple style="display:none">
    </div>

    <div class="np" id="np">
      <div class="nptop">
        <span id="npName">未在播放</span>
        <span id="npTime">--:-- / --:--</span>
      </div>
      <div class="bar"><i id="npBar"></i></div>
      <div class="btns" style="margin-top:10px">
        <button class="btn" id="bPP" onclick="togglePause()" disabled>暂停</button>
        <button class="btn" onclick="songCtl('stop')" disabled id="bStop">停止</button>
      </div>
    </div>

    <div class="songs" id="songs"></div>
    <div class="tip" id="songTip">曲子存在 ESP32 的 9MB Flash 里，断电不丢。点列表里的曲子直接播放，播放时可以同时弹琴。</div>
  </div>

  <div class="card">
    <h2>MP3<em id="mp3Info">读取中…</em></h2>
    <div class="btns" style="margin-bottom:11px">
      <button class="btn primary" id="bMp3Up" onclick="document.getElementById('mp3In').click()">上传 .mp3 / .wav</button>
      <button class="btn" onclick="loadMp3()">刷新</button>
      <input type="file" id="mp3In" accept=".mp3,.wav,.m4a" multiple style="display:none">
    </div>

    <div class="np">
      <div class="nptop">
        <span id="mp3Name">未在播放</span>
        <span id="mp3Pos">--</span>
      </div>
      <div class="bar"><i id="mp3Bar"></i></div>
      <div class="btns" style="margin-top:10px">
        <button class="btn" onclick="stopMp3()">停止</button>
        <button class="btn" onclick="loadMp3()">状态</button>
      </div>
    </div>

    <div class="songs" id="mp3songs"></div>
    <div class="tip">
      放 MP3 时 VS1053 要卸掉实时 MIDI 补丁，<b>这时候弹琴不出声</b>；停止后自动切回，约 1 秒。
      码流走串口 921600，一首 4 分钟的 128kbps 歌大约 3.8MB。
    </div>
  </div>

  <div class="card">
    <h2>联网<em id="netIp">未连接</em></h2>
    <div class="row"><label>WiFi</label>
      <input id="netSsid" placeholder="家里的 WiFi 名" autocomplete="off"
             style="flex:1;background:#0d1117;border:1px solid var(--line);color:var(--fg);border-radius:6px;padding:8px 10px;font-size:13px"></div>
    <div class="row"><label>密码</label>
      <input id="netPass" type="password" placeholder="密码" autocomplete="off"
             style="flex:1;background:#0d1117;border:1px solid var(--line);color:var(--fg);border-radius:6px;padding:8px 10px;font-size:13px"></div>
    <div class="btns" style="margin-top:11px">
      <button class="btn primary" onclick="netSave()">保存并连接</button>
      <button class="btn" onclick="netInfo()">查状态</button>
      <button class="btn" onclick="webPull()">从 GitHub 更新网页</button>
    </div>
    <div class="tip" id="netTip">
      连上路由器后，手机也连同一个 WiFi，用 <code>midi.local</code> 或路由器分的 IP 打开本页，
      这样既能控制键盘又能上网。热点 <code>192.168.4.1</code> 照旧可用。
    </div>
  </div>

  <div class="card">
    <h2>调试</h2>
    <div class="btns" style="margin-bottom:11px">
      <button class="btn" onclick="sendHello()">握手 HELLO</button>
      <button class="btn" onclick="clearLog()">清空日志</button>
    </div>
    <div id="logtxt"></div>
  </div>

  <div class="card">
    <h2>使用说明</h2>
    <div class="note">
      <b>1. 先让硬件和网页对上</b>
      <ul>
        <li>手机连热点 <code>MIDI-Keyboard</code>，密码 <code>midi123456</code>，浏览器开 <code>http://192.168.4.1</code>。</li>
        <li>右上角三个灯全绿才算通：<b>WiFi</b>=热点连上，<b>连接</b>=WebSocket 通了，<b>STM32</b>=两秒内收到过主板数据。</li>
        <li>板上要单独供电（Type-C），跟 STM32 只共地。从 Blue Pill 取电会掉压重启。</li>
      </ul>
      <b>2. 上电就能弹</b>
      <ul>
        <li>录制/回放那一套已经删掉了，<b>不再需要按 K1~K4 选模式</b>，通电直接进弹奏。</li>
        <li>板上 3×5 键盘的第一行和其余两行现在都是琴键，没有"菜单键"了。</li>
        <li>手机上点下面的琴键，和手按板子完全等价，可以一起用。</li>
      </ul>
      <b>3. 音名为什么和板子对得上</b>
      <ul>
        <li>硬件算音高用的是 <code>12×八度 + 大调 + 音阶偏移</code>，15 个键是一个大调音阶，没有半音。</li>
        <li>网页发的不是写死的音高，而是"第几格"，由 STM32 用同一个函数现算，所以<b>八度、大调一改，两边一起变</b>，同一格永远是同一个音。</li>
        <li>想弹半音（黑键）只能靠改调式：比如把大调改成 <code>Db</code>，原来的 C 位置就变成 Db 了。</li>
      </ul>
      <b>4. 两个旋钮怎么用</b>
      <ul>
        <li>旋钮上写的两页就是这里的两张卡：第 1 页管<b>乐器 / 八度 / 大调</b>，第 2 页管<b>延音 / 表情 / 混响 / 合唱 / 调制</b>。</li>
        <li>板上：<b>按下</b>编码器切档位（光标会在行间跳），<b>转</b>编码器改数值。网页拖滑块是等价的，改完立刻回读真值。</li>
        <li><b>音量不在旋钮里</b>（旋钮只有上面那几档），它是芯片级总音量，只有网页能改。
          OLED 第 1 页第 4 行显示的就是同一个数，拖滑块屏上会立刻跟着变。</li>
        <li>OLED 第 1 页最后一行：放曲子时显示 <code>PLAY 45%</code>，弹琴时显示刚按下的音名（比如 <code>音:C4</code>）。
          网页那边对应的是顶部进度条和琴键亮灯 —— 同一份信息，两种显示。</li>
      </ul>
      <b>5. 屏上和网页怎么一一对应</b>
      <ul>
        <li>OLED 第 1 页 = 上面「旋钮 1 页」那张卡：乐器、八度、大调、音量，外加一行状态。</li>
        <li>OLED 第 2 页 = 上面「旋钮 2 页」那张卡：延音、表情、混响、合唱、调制，五行一一对位。</li>
        <li>OLED 上那条闪的横线 = 网页标题里说的「OLED 光标在 第X页 XX」，指的是同一个档位。</li>
      </ul>
      <b>6. 放曲子（曲库）</b>
      <ul>
        <li>点「上传 .mid」选文件，手机里的 MIDI 会直接存进 ESP32 的 9MB Flash，<b>断电不丢</b>。可以一次选多首。</li>
        <li>点列表里的曲名就开始放。放在 ESP32 上跑，<b>手机锁屏、退出网页都不影响</b>，只要板子还通着电。</li>
        <li>放的时候照样能弹琴：曲子走 MIDI 通道 1~15，你手上那 15 个键走通道 0，互不打架。</li>
        <li>.mid 里的乐器切换（Program Change）会一起还原，所以一首曲子能同时有小提琴和鼓。</li>
        <li>放不了通常是文件不是标准 MIDI（比如 .midi 但内容是别的格式），日志里会写「解析失败」。</li>
      </ul>
      <b>7. 卡住了怎么办</b>
      <ul>
        <li>网页一直显示「待机」：STM32 还没上报界面，按一下「握手 HELLO」；还不行就查接线和共地。</li>
        <li>曲库上方写「文件系统未挂载」：烧录时分区方案没选 <code>3MB APP / 9MB FATFS</code>，重选再烧一次。</li>
        <li>日志里全是 <code>CRC 错</code>：多半是波特率或接线问题，检查 PB10→GPIO17、PB11←GPIO18 有没有交叉、有没有共地。</li>
      </ul>
    </div>
  </div>
</div>

<script>
/* ---------------------------------------------------------------------------
 *  协议常量（必须与 STM32 的 link.h 完全一致）
 * ------------------------------------------------------------------------- */
const SOF1 = 0xA5, SOF2 = 0x5A, VER = 0x01;
const T = {
  0x01:'MIDI_RAW', 0x02:'NOTE', 0x03:'PARAM_SET', 0x04:'PARAM_RPT',
  0x05:'STATE', 0x07:'KEY_NOTE', 0x09:'UI_STATE', 0x0A:'PLAYER',
  0x0B:'HELLO', 0x0C:'DIAG', 0x0D:'CH_PROG', 0x0E:'PANIC', 0x7F:'ACK'
};
const P = { INSTRUMENT:0, OCTAVE:1, MAJOR:2, DAMPER:3, MODULATION:4,
            REVERB:5, CHORUS:6, EXPRESSION:7, VOLUME:8 };

/* ---------------------------------------------------------------------------
 *  CRC8：poly 0x07，init 0x00，覆盖 VER..PAYLOAD（不含 A5 5A，不含 CRC 本身）
 * ------------------------------------------------------------------------- */
function crc8(bytes){
  let c = 0;
  for (let i = 0; i < bytes.length; i++){
    c ^= bytes[i];
    for (let b = 0; b < 8; b++){
      c = (c & 0x80) ? (((c << 1) ^ 0x07) & 0xFF) : ((c << 1) & 0xFF);
    }
  }
  return c;
}

/* 组帧：A5 5A | VER | TYPE | SEQ | LEN | PAYLOAD... | CRC8 */
let seq = 0;
function build(type, payload){
  payload = payload || [];
  const body = [VER, type, seq++ & 0xFF, payload.length].concat(payload);
  return new Uint8Array([SOF1, SOF2].concat(body, [crc8(body)]));
}

/* 拆帧：找 A5 5A，按 LEN 取整帧，CRC 不对就丢一个字节重找 */
let rxBuf = [];
function feed(bytes){
  for (let i = 0; i < bytes.length; i++) rxBuf.push(bytes[i]);

  while (rxBuf.length >= 2){
    if (rxBuf[0] !== SOF1 || rxBuf[1] !== SOF2){ rxBuf.shift(); continue; }
    if (rxBuf.length < 7) break;

    const len   = rxBuf[5];
    const total = 7 + len;
    if (rxBuf.length < total) break;

    const frame = rxBuf.slice(0, total);
    const calc  = crc8(frame.slice(2, 2 + 4 + len));

    if (calc !== frame[total - 1]){
      log('er', 'CRC 错，丢弃 1 字节重找');
      rxBuf.shift();
      continue;
    }

    rxBuf.splice(0, total);
    onFrame(frame[3], Array.from(frame.slice(6, 6 + len)));
  }
}

/* ---------------------------------------------------------------------------
 *  音名 / 乐器名 / 大调名  —— 全部与 STM32 侧的表保持一致
 * ------------------------------------------------------------------------- */
const NOTE_NAMES = ['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
/* 大调音阶（全全半全全全半），15 个键跨两个八度多一个音 */
const SCALE = [0,2,4,5,7,9,11,12,14,16,17,19,21,23,24];
/* 与 MENU.c 的 Major_Name_Collection 顺序一致 */
const MAJOR_NAMES = ['C','Db','D','Eb','E','F','Gb','G','Ab','A','Bb','B'];
/* 与 MENU.c 的 Instrument_Collection 完全一致（下标 0 就是"1大钢琴"） */
const INST_NAMES = [
"1大钢琴","2明亮大钢琴","3电钢琴","4酒吧钢琴","5罗德电钢琴","6合唱电钢琴","7羽管键琴","8击弦古钢琴",
"9钢片琴","10钟琴","11音乐盒","12颤音琴","13马林巴","14木琴","15管钟","16扬琴",
"17拉杆风琴","18打击风琴","19摇滚风琴","20教堂管风琴","21簧风琴","22手风琴","23口琴","24探戈手风琴",
"25尼龙弦吉他","26钢弦吉他","27爵士电吉他","28清音电吉他","29闷音电吉他","30过载电吉他","31失真电吉他","32吉他泛音",
"33原声贝斯","34指弹电贝斯","35拨片电贝斯","36无品贝斯","37击勾贝斯","38双重击勾贝斯","39合成贝斯1","40合成贝斯2",
"41小提琴","42中提琴","43大提琴","44低音提琴","45震音弦乐","46拨奏弦乐","47管弦竖琴","48定音鼓",
"49弦乐合奏1","50弦乐合奏2","51合成弦乐1","52合成弦乐2","53合唱啊音","54人声哦音","55合成人声","56管弦乐齐奏",
"57小号","58长号","59大号","60弱音小号","61法国号","62铜管组","63合成铜管1","64合成铜管2",
"65高音萨克斯","66中音萨克斯","67次中音萨克斯","68上低音萨克斯","69双簧管","70英国管","71巴松管","72单簧管",
"73短笛","74长笛","75竖笛","76排箫","77瓶笛","78尺八","79口哨","80陶笛",
"81方波主音","82锯齿波主音","83吹管主音","84合唱主音","85Charang主音","86独奏主音","87五度主音","88贝斯加主音",
"89新时代pad","90温暖pad","91多重合音pad","92合唱pad","93弓弦pad","94金属pad","95光环pad","96扫掠pad",
"97雨声效果","98音轨效果","99水晶效果","100大气效果","101明亮效果","102妖精效果","103回声效果","104科幻效果",
"105西塔尔琴","106班卓琴","107三味线","108古筝","109卡林巴琴","110风笛","111提琴","112沙纳伊",
"113铃鼓","114阿果果","115钢鼓","116木鱼","117太鼓","118旋律通鼓","119合成鼓","120反向钹",
"121吉他滑弦噪声","122呼吸噪声","123海岸声","124鸟鸣","125电话铃声","126直升机声","127鼓掌声","128枪声"
];
/* 八度 → 该八度起音（和 MENU.c 的 Octave_Name 一致：5 = C4 = 中央 C） */
const OCT_NAMES = ['C-1','C0','C1','C2','C3','C4','C5','C6','C7'];

/* 当前的硬件真值，全部由 PARAM_RPT 回读，不自己猜 */
let pIns = 0, pOct = 5, pMaj = 0, pVol = 125;
let pDam = 0, pExp = 120, pRev = 0, pCho = 0, pMod = 0;

function noteOf(idx){ return 12 * pOct + pMaj + SCALE[idx]; }
function noteName(n){ return NOTE_NAMES[n % 12] + (Math.floor(n / 12) - 1); }

/* ---------------------------------------------------------------------------
 *  琴键：15 格，index = 行*5 + 列，和硬件扫描顺序一致
 *  发的不是绝对音高，而是"第几格"，由 STM32 用同一套公式现算
 * ------------------------------------------------------------------------- */
const keyEls = [];

function buildKeys(){
  const box = document.getElementById('keys');
  box.innerHTML = '';
  keyEls.length = 0;

  for (let i = 0; i < 15; i++){
    const k = document.createElement('div');
    k.className = 'key';
    k.innerHTML = '<b></b><s></s>';

    const down = function(e){
      e.preventDefault();
      if (k.classList.contains('press')) return;
      k.classList.add('press');
      sendKeyNote(i, 100, 1);
    };
    const up = function(e){
      e.preventDefault();
      if (!k.classList.contains('press')) return;
      k.classList.remove('press');
      sendKeyNote(i, 0, 0);
    };

    k.addEventListener('pointerdown', down);
    k.addEventListener('pointerup', up);
    k.addEventListener('pointercancel', up);
    k.addEventListener('pointerleave', up);

    box.appendChild(k);
    keyEls.push(k);
  }
  refreshKeys();
}

/* 音名随八度/大调重算 —— 这一步就是"和硬件对齐"的关键 */
function refreshKeys(){
  for (let i = 0; i < 15; i++){
    const n = noteOf(i);
    keyEls[i].querySelector('b').textContent = noteName(n);
    keyEls[i].querySelector('s').textContent = i + 1;
  }
  document.getElementById('keyInfo').textContent =
    MAJOR_NAMES[pMaj] + ' 大调 · 八度 ' + pOct + ' (' + OCT_NAMES[pOct] + ')';

  markKeys();          /* 换八度后"哪一格对应哪个音"变了，高亮要重算 */

  /* 越界提示：八度 7 + 高把位有可能冲过 127 */
  let bad = 0;
  for (let i = 0; i < 15; i++) if (noteOf(i) > 127) bad++;
  const tip = document.getElementById('keyTip');
  if (bad > 0){
    tip.textContent = '注意：当前八度/大调下有 ' + bad +
      ' 个键超出 MIDI 音域（>127），板上按也不会出声，往下调一个八度即可。';
  } else {
    tip.textContent = '音名跟着硬件的八度/大调实时变，和板上同一格永远是同一个音。' +
      '自动演奏时，正在响的音会把对应格点亮（绿框）——音高不在这一屏的 15 个音里就不亮。';
  }
}

/* ---------------------------------------------------------------------------
 *  自动演奏的灯：ESP32 把"正在响哪些音"（绝对 MIDI 号）推过来，
 *  这里换算成"第几格"再点亮。曲子音高不在当前 15 格里就不亮，
 *  所以放曲子时把八度调到和曲子一致，灯才连得上。
 * ------------------------------------------------------------------------- */
let lastAct = [];

function markKeys(){
  if (!keyEls.length) return;
  for (let i = 0; i < 15; i++){
    keyEls[i].classList.toggle('auto', lastAct.indexOf(noteOf(i)) >= 0);
  }
}

function applyNotes(a){
  lastAct = Array.isArray(a) ? a : [];
  markKeys();
}

/* ---------------------------------------------------------------------------
 *  收到一帧
 * ------------------------------------------------------------------------- */
let lastRxTs = 0;

function onFrame(type, pl){
  lastRxTs = Date.now();
  setDot('dStm', true);

  let desc = '';
  switch (type){
    case 0x04: /* PARAM_RPT：9 个参数，顺序同 LINK_P_xxx */
      pIns = pl[0]; pOct = pl[1]; pMaj = pl[2]; pDam = pl[3];
      pMod = pl[4]; pRev = pl[5]; pCho = pl[6]; pExp = pl[7]; pVol = pl[8];
      syncParams();
      desc = '音量=' + pVol + ' 八度=' + pOct + ' 大调=' + MAJOR_NAMES[pMaj] +
             ' 乐器=' + (INST_NAMES[pIns] || pIns);
      break;

    case 0x05: /* STATE：只剩 MODE 一个字节（录制删了，TICK/TIME 跟着去掉了） */
      desc = '模式=' + modeName(pl[0]);
      break;

    case 0x09: /* UI_STATE：SCREEN, PAGE, CURSOR, FLAGS */
      updateUiState(pl);
      desc = '界面=' + scrName(pl[0]);
      break;

    case 0x0A: /* PLAYER：ESP32 自己发的回环，说明 STM32 收到播放状态了 */
      desc = '播放状态 ' + ['停止','播放中','暂停'][pl[0]] + ' ' + pl[1] + '%';
      break;

    case 0x0C: /* DIAG */
      desc = 'OLED ' + (pl[0] ? '在线' : '离线');
      break;

    case 0x7F: /* ACK */
      desc = '应答 ' + (T[pl[0]] || ('0x' + pl[0].toString(16))) +
             ' → ' + (pl[1] === 0 ? '成功' : '失败');
      break;

    default:
      desc = '';
  }
  /* KEY_NOTE 是高频帧，不写日志，否则弹一首曲子日志就爆了 */
  if (type !== 0x07) log('rx', (T[type] || ('0x' + type.toString(16))) + (desc ? '  ' + desc : ''));
}

function modeName(m){
  return {0:'未选', 0x11:'仅录制', 0x12:'录制+回放', 0x21:'仅弹奏', 0x22:'弹奏+回放'}[m] || ('0x' + m.toString(16));
}

/* ---------------------------------------------------------------------------
 *  界面同步：SCREEN 决定这一屏显示什么、K1~K5 分别是什么
 * ------------------------------------------------------------------------- */
const SCR = {
  0:{n:'待机',   h:'等 STM32 上报界面…'},
  8:{n:'弹奏中', h:'按琴键、按板上键盘都能弹'}
};

/* PAGE/CURSOR 对应 OLED 上闪烁光标停在旋钮的哪一档 */
const CURSOR_NAME = { 1:['乐器','八度','大调'], 2:['延音','表情','混响','合唱','调制'] };

let curScreen = 0;
let curPage = 1, curCursor = 0, curFlags = 0;

function scrName(s){ return (SCR[s] || SCR[0]).n; }

function updateUiState(pl){
  curScreen = pl[0] || 0;
  curPage   = pl[1] || 1;
  curCursor = pl[2] || 0;
  curFlags  = pl[3] || 0;

  const sc = SCR[curScreen] || SCR[0];
  const names = CURSOR_NAME[curPage] || [];
  const cn = names[curCursor] || '';

  document.getElementById('scrName').textContent = sc.n;
  document.getElementById('scrHint').textContent =
    sc.h + (cn && curScreen === 8 ? '　｜ OLED 光标在 第' + curPage + '页 ' + cn : '');
}

/* ---------------------------------------------------------------------------
 *  参数同步：STM32 一上报就把所有滑块/开关刷成真值
 * ------------------------------------------------------------------------- */
const uiMap = [
  ['sIns','vIns', function(){ return pIns; }, function(v){ return INST_NAMES[v] || v; }],
  ['sOct','vOct', function(){ return pOct; }, function(v){ return v + ' (' + OCT_NAMES[v] + ')'; }],
  ['sMaj','vMaj', function(){ return pMaj; }, function(v){ return MAJOR_NAMES[v] + ' 大调'; }],
  ['sExp','vExp', function(){ return pExp; }, function(v){ return v; }],
  ['sRev','vRev', function(){ return pRev; }, function(v){ return v; }],
  ['sCho','vCho', function(){ return pCho; }, function(v){ return v; }],
  ['sMod','vMod', function(){ return pMod; }, function(v){ return v; }],
  ['sVol','vVol', function(){ return pVol; }, function(v){ return v; }]
];

function syncParams(){
  uiMap.forEach(function(m){
    const el = document.getElementById(m[0]);
    const lb = document.getElementById(m[1]);
    const v  = m[2]();
    if (el && document.activeElement !== el) el.value = v;
    if (lb) lb.textContent = m[3](v);
  });

  const bd = document.getElementById('bDam');
  bd.classList.toggle('on', !!pDam);
  document.getElementById('vDam').textContent = pDam ? '开启' : '关闭';

  refreshKeys();      /* 八度/大调变了，琴键音名要跟着变 */
}

/* ---------------------------------------------------------------------------
 *  日志
 * ------------------------------------------------------------------------- */
const logBox = document.getElementById('logtxt');

function log(kind, msg){
  const d = new Date();
  const t = String(d.getMinutes()).padStart(2,'0') + ':' +
            String(d.getSeconds()).padStart(2,'0') + '.' +
            String(d.getMilliseconds()).padStart(3,'0');
  const line = document.createElement('div');
  line.className = kind;
  line.textContent = t + '  ' + msg;
  logBox.appendChild(line);
  while (logBox.childNodes.length > 260) logBox.removeChild(logBox.firstChild);
  logBox.scrollTop = logBox.scrollHeight;
}

function clearLog(){ logBox.innerHTML = ''; }

/* ---------------------------------------------------------------------------
 *  WebSocket
 * ------------------------------------------------------------------------- */
let ws = null, wsReady = false, retry = 0;

function connect(){
  const host = location.hostname || '192.168.4.1';
  ws = new WebSocket('ws://' + host + ':81/');
  ws.binaryType = 'arraybuffer';

  ws.onopen = function(){
    wsReady = true; retry = 0;
    setDot('dWs', true);
    log('tx', 'WebSocket 已连接 → ' + host + ':81');
    sendHello();
  };

  ws.onclose = function(){
    wsReady = false;
    setDot('dWs', false);
    retry = Math.min(retry + 1, 6);
    const wait = 400 * retry;
    log('er', 'WebSocket 断开，' + wait + 'ms 后重连');
    setTimeout(connect, wait);
  };

  ws.onerror = function(){ /* onclose 会跟着来 */ };

  ws.onmessage = function(ev){
    if (ev.data instanceof ArrayBuffer) { feed(new Uint8Array(ev.data)); return; }
    if (ev.data === 'P') return;                  /* 心跳回包 */

    /* 文本帧是 ESP32 推的曲库状态（播放器在它那边跑，进度只能它说了算） */
    try {
      const o = JSON.parse(ev.data);
      if (o && o.pl) applyPlayer(o.pl);
      if (o && o.act) applyNotes(o.act);   /* 正在响的音 → 点亮对应琴键 */
    } catch (e) { /* 不是 JSON 就忽略 */ }
  };
}

function send(bytes){
  if (!wsReady){ log('er', '还没连上，发送被丢弃'); return false; }
  ws.send(bytes);
  return true;
}

/* ---------------------------------------------------------------------------
 *  业务动作
 * ------------------------------------------------------------------------- */
function sendHello(){
  if (send(build(0x0B, []))) log('tx', 'HELLO');
}

function sendParam(id, value){
  if (send(build(0x03, [id, value]))) log('tx', 'PARAM_SET  #' + id + ' = ' + value);
}

/* 按"第几格"发声：音高交给 STM32 算，网页只负责位置和力度 */
function sendKeyNote(idx, vel, on){
  send(build(0x07, [idx, vel, on ? 1 : 0]));
}

/* ---------------------------------------------------------------------------
 *  曲库：文件列表 / 上传 / 播放控制
 *  这几个接口走 HTTP，不占 WebSocket —— 传个几百 KB 的 .mid 时不会把
 *  实时弹奏的通道堵死。
 * ------------------------------------------------------------------------- */
let songList = [];
let curSong = '';
let plState = 0;          /* 0=停 1=播 2=暂停 */
let plTotMs = 0, plPosMs = 0;

function fmtMs(ms){
  if (!ms || ms < 0) return '--:--';
  const s = Math.floor(ms / 1000);
  return Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0');
}

function fmtSize(n){
  if (n < 1024) return n + ' B';
  if (n < 1048576) return (n / 1024).toFixed(1) + ' K';
  return (n / 1048576).toFixed(1) + ' M';
}

function loadSongs(){
  fetch('/api/list').then(r => r.json()).then(function(j){
    if (!j.ok) return;
    songList = j.files || [];

    document.getElementById('fsInfo').textContent =
      fmtSize(j.free) + ' 可用' + (j.fs ? '' : '（文件系统未挂载）');

    const box = document.getElementById('songs');
    box.innerHTML = '';

    if (songList.length === 0){
      box.innerHTML = '<div class="empty">曲库是空的，点上面的「上传 .mid」放几首进来</div>';
      return;
    }

    songList.forEach(function(f){
      const d = document.createElement('div');
      d.className = 'song' + (f.n === curSong ? ' on' : '');

      const nm = document.createElement('span');
      nm.className = 'nm';
      nm.textContent = f.n.replace(/\.(mid|midi)$/i, '');

      const sz = document.createElement('span');
      sz.className = 'sz';
      sz.textContent = fmtSize(f.s);

      const del = document.createElement('button');
      del.className = 'del';
      del.textContent = '×';
      del.title = '删除';
      del.addEventListener('click', function(e){
        e.stopPropagation();
        if (!confirm('删掉《' + f.n + '》？')) return;
        post('/api/del?n=' + encodeURIComponent(f.n)).then(loadSongs);
      });

      d.addEventListener('click', function(){ playSong(f.n); });

      d.appendChild(nm); d.appendChild(sz); d.appendChild(del);
      box.appendChild(d);
    });
  }).catch(function(e){ log('er', '读取曲库失败：' + e); });
}

function post(url){
  return fetch(url, { method: 'POST' }).then(r => r.json());
}

function playSong(name){
  log('tx', '播放 《' + name + '》…');
  post('/api/play?n=' + encodeURIComponent(name)).then(function(j){
    if (!j.ok){ log('er', '播放失败：' + (j.e || '未知')); return; }
    curSong = j.n;
    plTotMs = j.ms;
    plPosMs = 0;
    plState = 1;
    log('rx', '开始播放，' + j.evt + ' 个事件 / ' + fmtMs(j.ms));
    refreshNp();
    loadSongs();
  }).catch(function(e){ log('er', '播放请求失败：' + e); });
}

function songCtl(a){
  post('/api/ctl?a=' + a).then(function(){
    if (a === 'stop'){ plState = 0; plPosMs = 0; refreshNp(); }
  });
}

function togglePause(){
  if (plState === 1) songCtl('pause');
  else if (plState === 2) songCtl('resume');
}

/* ---------------------------------------------------------------------------
 *  MP3 曲库 + 联网
 *  MP3 走的是"传码流给 VS1053 解码"，和弹琴互斥；另外提供一个网页试听
 *  （手机自己解码，声音从手机出，用来快速挑歌）。
 * ------------------------------------------------------------------------- */
let mp3Timer = null;

function loadMp3(){
  fetch('/api/mp3list').then(r => r.json()).then(function(o){
    const box = document.getElementById('mp3songs');
    const info = document.getElementById('mp3Info');
    if (!o.list || !o.list.length){
      box.innerHTML = '<div class="empty">还没有 MP3，点上面「上传 .mp3」</div>';
      info.textContent = '空';
      return;
    }
    info.textContent = o.list.length + ' 首';
    let h = '';
    for (let i = 0; i < o.list.length; i++){
      const s = o.list[i];
      h += '<div class="song"><span class="nm" onclick="playMp3(\'' +
           s.n.replace(/'/g, "\\'") + '\')">' + s.n + '</span>' +
           '<span class="sz">' + fmtSize(s.sz) + '</span>' +
           '<button class="del" title="试听" onclick="listenMp3(\'' +
           s.n.replace(/'/g, "\\'") + '\')">&#9835;</button>' +
           '<button class="del" title="删除" onclick="delMp3(\'' +
           s.n.replace(/'/g, "\\'") + '\')">&times;</button></div>';
    }
    box.innerHTML = h;

    if (o.cur){
      const pct = o.tot ? Math.min(100, Math.floor(o.pos * 100 / o.tot)) : 0;
      document.getElementById('mp3Name').textContent = o.cur;
      document.getElementById('mp3Pos').textContent = pct + '%';
      document.getElementById('mp3Bar').style.width = pct + '%';
    }
  }).catch(function(e){ log('er', '读取 MP3 列表失败：' + e); });
}

function pollMp3(){
  /* 试听中就别问了：ESP32 只有一个 HTTP 线程，/api/mp3file 占着的时候
     这些请求全都会挂到超时，把手机的连接数配额吃光。 */
  if (listenBusy) return;

  /* 用 /api/mp3pos 而不是 /api/mp3list：后者要遍历整个目录再拼 JSON，
     每秒一次正好卡在音频供给的节奏上，听起来就是隔一秒顿一下。 */
  fetch('/api/mp3pos').then(r => r.json()).then(function(o){
    if (o.cur){
      const pct = o.tot ? Math.min(100, Math.floor(o.pos * 100 / o.tot)) : 0;
      document.getElementById('mp3Name').textContent = o.cur;
      document.getElementById('mp3Pos').textContent = pct + '% (' + fmtSize(o.pos) + ' / ' + fmtSize(o.tot) + ')';
      document.getElementById('mp3Bar').style.width = pct + '%';
      if (!mp3Timer) mp3Timer = setInterval(pollMp3, 1000);
    } else {
      document.getElementById('mp3Name').textContent = '未在播放';
      document.getElementById('mp3Pos').textContent = '--';
      document.getElementById('mp3Bar').style.width = '0%';
      if (mp3Timer){ clearInterval(mp3Timer); mp3Timer = null; }
    }
  }).catch(function(){});
}

function playMp3(name){
  log('tx', 'MP3 → 键盘音箱：《' + name + '》');
  post('/api/mp3play?n=' + encodeURIComponent(name)).then(function(){
    setTimeout(pollMp3, 400);
  }).catch(function(e){ log('er', '请求失败：' + e); });
}

function stopMp3(){
  post('/api/mp3ctl?a=stop').then(function(){ pollMp3(); });
}

function delMp3(name){
  if (!confirm('删掉《' + name + '》？')) return;
  post('/api/mp3del?n=' + encodeURIComponent(name)).then(function(){ loadMp3(); });
}

/* 试听：<audio> 直接拉 /api/mp3file，声音从手机出，不经过串口。
   两个坑都踩过：
   1) 连续点两次时，第二次的 pause() 会打断第一次还没完成的 play()，
      浏览器抛 AbortError: play() request was interrupted by a call to pause()。
      所以同一个文件再点一次只做暂停/继续，不重建元素。
   2) ESP32 的 WebServer 是单线程，/api/mp3file 这条流会把 handleClient()
      一直占着，同期所有 /api/mp3pos 轮询都会排队到超时；手机浏览器对同一
      地址只开 6 条连接，占满之后连音频流自己都会被掐。
      所以试听期间必须停掉轮询，并在结束时彻底拆掉 src 释放连接。 */
let listenEl = null, listenName = '', listenBusy = false;

function listenStop(){
  if (!listenEl) return;
  const a = listenEl;
  listenEl = null;
  listenName = '';
  listenBusy = false;
  try { a.pause(); } catch(e){}
  a.removeAttribute('src');
  try { a.load(); } catch(e){}          /* 这一句才会真的把连接放掉 */
  lastRxTs = Date.now();                /* 流刚过去，别立刻把 STM32 判离线 */
}

function listenMp3(name){
  /* 同一个文件：再点一次 = 暂停 / 继续 */
  if (listenEl && listenName === name) {
    if (listenEl.paused) {
      const p = listenEl.play();
      if (p && p.catch) p.catch(function(e){
        if (e.name !== 'AbortError') log('er', '试听失败：' + e.message);
      });
    } else {
      listenEl.pause();
    }
    return;
  }

  listenStop();

  const a = new Audio();
  a.preload = 'auto';
  a.src = '/api/mp3file?n=' + encodeURIComponent(name);
  listenEl = a;
  listenName = name;
  listenBusy = true;                    /* 从这一刻起 pollMp3 让路 */

  a.addEventListener('play',  function(){ listenBusy = true;  });
  a.addEventListener('pause', function(){ listenBusy = false; });
  a.addEventListener('ended', listenStop);
  a.addEventListener('error', function(){
    log('er', '试听失败：这个文件浏览器打不开（可能是 AAC 或已损坏）');
    listenStop();
  });

  const p = a.play();
  if (p && p.catch) p.catch(function(e){
    if (e.name === 'AbortError') return;      /* 自己打断自己，不算错 */
    log('er', '试听失败：' + e.message);
    listenStop();
  });

  log('rx', '手机试听《' + name + '》');

  /* 兜底：ESP32 那条流最长十几秒，超时就把忙标志放掉，别让轮询一直停着 */
  setTimeout(function(){
    if (listenEl === a && a.paused && a.currentTime === 0) listenStop();
  }, 12000);
}

function upMp3(files){
  if (!files.length) return;
  let i = 0;
  const next = function(){
    if (i >= files.length){ loadMp3(); return; }
    const f = files[i++];
    document.getElementById('mp3Info').textContent = '上传 ' + i + '/' + files.length + '…';
    const fd = new FormData();
    fd.append('f', f, f.name);
    fetch('/api/mp3up', { method: 'POST', body: fd })
      .then(function(){ next(); })
      .catch(function(e){ log('er', '上传失败：' + e); next(); });
  };
  next();
}

/* ---- 联网 ---- */
function netInfo(){
  fetch('/api/net').then(r => r.json()).then(function(o){
    const el = document.getElementById('netIp');
    if (o.sta === 2){
      el.textContent = o.ip;
      document.getElementById('netTip').innerHTML =
        '已连上 <b>' + (o.ssid || '') + '</b>，IP <code>' + o.ip +
        '</code>（信号 ' + o.rssi + ' dBm）。手机连同一个 WiFi，用这个 IP 或 <code>midi.local</code> 打开。';
    } else if (o.sta === 1){
      el.textContent = '连接中…';
    } else if (o.sta === 3){
      el.textContent = '连接失败';
    } else {
      el.textContent = '未配置';
    }
    if (o.ssid) document.getElementById('netSsid').value = o.ssid;
  }).catch(function(e){ log('er', '查网络失败：' + e); });
}

function netSave(){
  const s = document.getElementById('netSsid').value.trim();
  const p = document.getElementById('netPass').value;
  if (!s){ alert('先填 WiFi 名'); return; }
  document.getElementById('netIp').textContent = '连接中…';
  fetch('/api/net?ssid=' + encodeURIComponent(s) + '&pass=' + encodeURIComponent(p),
        { method: 'POST' })
    .then(function(){ setTimeout(netInfo, 3000); });
}

function webPull(){
  const tip = document.getElementById('netTip');
  const old = tip.innerHTML;
  tip.textContent = '正在从 GitHub 下载网页…（最多 15 秒）';
  post('/api/webpull').then(function(j){
    if (j.ok){
      tip.innerHTML = '更新成功，' + fmtSize(j.sz) + '。刷新页面生效。';
      log('rx', '网页已更新：' + fmtSize(j.sz));
    } else {
      tip.innerHTML = '失败：' + (j.e || '未知') + '<br>' + old;
      log('er', '拉网页失败：' + (j.e || ''));
    }
  }).catch(function(e){
    tip.innerHTML = '请求失败：' + e + '<br>' + old;
  });
}

/* ESP32 那边在放什么、放到哪，全部以它推送的为准 */
function applyPlayer(p){
  plState  = p.s;
  plPosMs  = p.ms || 0;
  plTotMs  = p.tot || 0;
  if (p.n && p.n !== curSong){ curSong = p.n; loadSongs(); }
  refreshNp();
}

function refreshNp(){
  const nm = document.getElementById('npName');
  const tm = document.getElementById('npTime');
  const br = document.getElementById('npBar');
  const pp = document.getElementById('bPP');
  const st = document.getElementById('bStop');

  nm.textContent = curSong ? curSong.replace(/\.(mid|midi)$/i, '') : '未在播放';
  tm.textContent = fmtMs(plState ? plPosMs : 0) + ' / ' + fmtMs(plTotMs);

  const pct = plTotMs > 0 ? Math.min(100, (plState ? plPosMs : 0) * 100 / plTotMs) : 0;
  br.style.width = pct + '%';

  pp.disabled = (plState === 0);
  st.disabled = (plState === 0);
  pp.textContent = (plState === 2) ? '继续' : '暂停';

  document.querySelectorAll('.song').forEach(function(el){
    const t = el.querySelector('.nm').textContent;
    el.classList.toggle('on', curSong && t === curSong.replace(/\.(mid|midi)$/i, ''));
  });
}

/* 上传：FormData 走 multipart，ESP32 那边边收边写 Flash */
document.getElementById('fileIn').addEventListener('change', function(){
  const files = Array.from(this.files || []);
  if (files.length === 0) return;

  let i = 0;
  const btn = document.getElementById('bUp');

  function next(){
    if (i >= files.length){
      btn.textContent = '上传 .mid';
      btn.disabled = false;
      document.getElementById('fileIn').value = '';
      loadSongs();
      return;
    }

    const f = files[i++];
    btn.disabled = true;
    btn.textContent = '传 ' + i + '/' + files.length + '…';

    const fd = new FormData();
    fd.append('f', f, f.name);

    fetch('/api/upload', { method: 'POST', body: fd })
      .then(r => r.json())
      .then(function(j){
        log(j.ok ? 'rx' : 'er', (j.ok ? '已存 ' : '失败 ') + (j.n || f.name));
        next();
      })
      .catch(function(e){ log('er', '上传失败：' + e); next(); });
  }

  next();
});

/* ---------------------------------------------------------------------------
 *  UI 绑定
 * ------------------------------------------------------------------------- */
function bindSlider(id, paramId, fmt){
  const s = document.getElementById(id);
  s.addEventListener('input', function(){ fmt(s.value); });
  s.addEventListener('change', function(){ sendParam(paramId, parseInt(s.value, 10)); });
}

bindSlider('sIns', P.INSTRUMENT, function(v){ document.getElementById('vIns').textContent = INST_NAMES[v] || v; });
bindSlider('sOct', P.OCTAVE,     function(v){ document.getElementById('vOct').textContent = v + ' (' + OCT_NAMES[v] + ')'; });
bindSlider('sMaj', P.MAJOR,      function(v){ document.getElementById('vMaj').textContent = MAJOR_NAMES[v] + ' 大调'; });
bindSlider('sExp', P.EXPRESSION, function(v){ document.getElementById('vExp').textContent = v; });
bindSlider('sRev', P.REVERB,     function(v){ document.getElementById('vRev').textContent = v; });
bindSlider('sCho', P.CHORUS,     function(v){ document.getElementById('vCho').textContent = v; });
bindSlider('sMod', P.MODULATION, function(v){ document.getElementById('vMod').textContent = v; });
bindSlider('sVol', P.VOLUME,     function(v){ document.getElementById('vVol').textContent = v; });

document.getElementById('bDam').addEventListener('click', function(){
  sendParam(P.DAMPER, pDam ? 0 : 1);
});

/* ---------------------------------------------------------------------------
 *  状态灯
 * ------------------------------------------------------------------------- */
function setDot(id, ok){
  const el = document.getElementById(id);
  if (!el) return;
  el.classList.toggle('on', ok);
  el.classList.toggle('err', !ok);
}

setDot('dWifi', true);
setDot('dWs', false);
setDot('dStm', false);

/* STM32 每 500ms 推一次，2.5 秒收不到就判离线。
   试听时 ESP32 的 HTTP 线程被 /api/mp3file 占着，WS 心跳也会断，
   这时候亮红灯是误报，跳过判定。 */
setInterval(function(){
  if (listenBusy) return;
  if (Date.now() - lastRxTs > 2500) setDot('dStm', false);
}, 500);

window.addEventListener('beforeunload', function(){
  if (ws && wsReady) ws.close();
});

buildKeys();
syncParams();
connect();
loadSongs();
loadMp3();
netInfo();
document.getElementById('mp3In').addEventListener('change', function(){
  upMp3(this.files);
  this.value = '';
});
log('tx', '页面已加载，正在连接 WebSocket…');
</script>
</body>
</html>

)rawliteral";

/* ===========================================================================
 *  7. 启动
 * =========================================================================== */

void setup(void)
{
    Serial.begin(115200);       /* USB CDC，插上就能在串口监视器里看 */
    delay(200);

    Serial.println();
    Serial.println("========================================");
    Serial.println("  MIDI Keyboard Web Bridge  (ESP32-S3)");
    Serial.println("========================================");

    /* ---- 1. 先把到 STM32 的串口开起来 ----
       921600 是每毫秒 92 字节。默认 RX 缓冲只有 256 字节，够跑 2.8ms；
       只要 loop 转慢一点（写 FAT、发大文件）就会丢字节，上行帧直接断档。
       缓冲必须在 begin() 之前设，begin() 之后再设不生效。
       TX 缓冲给到 2KB：uart_write_bytes 在环满时会一直等，环越大越不容易撞上。 */
    Serial1.setRxBufferSize(4096);
    Serial1.setTxBufferSize(2048);
    Serial1.begin(LINK_BAUD, SERIAL_8N1, PIN_UART_RX, PIN_UART_TX);
    Serial.printf("[UART] %d bps  RX=GPIO%d  TX=GPIO%d  RXbuf=4096 TXbuf=2048\n",
                  LINK_BAUD, PIN_UART_RX, PIN_UART_TX);

    /* ---- 2. 联网 ---- */
    bool staOK = false;

    if (STA_SSID[0] != '\0') {
        Serial.printf("[WiFi] 正在连接 \"%s\"", STA_SSID);
        WiFi.mode(WIFI_STA);
        WiFi.begin(STA_SSID, STA_PASS);

        uint32_t t0 = millis();
        while (WiFi.status() != WL_CONNECTED && (uint32_t)(millis() - t0) < 15000) {
            delay(250);
            Serial.print('.');
        }
        Serial.println();
        staOK = (WiFi.status() == WL_CONNECTED);
    }

    if (staOK) {
        Serial.printf("[WiFi] 已连接，IP = %s\n", WiFi.localIP().toString().c_str());
        Serial.printf("[HTTP] 网页地址 http://%s/\n", WiFi.localIP().toString().c_str());
        led(0, 20, 0);
    } else {
        if (STA_SSID[0] != '\0') Serial.println("[WiFi] 连接失败，改用热点模式");

        WiFi.mode(WIFI_AP);
        bool apOK = WiFi.softAP(AP_SSID, AP_PASS);
        Serial.printf("[WiFi] 热点 %s : %s\n", apOK ? "已开启" : "开启失败",
                      AP_SSID);
        Serial.printf("[WiFi] 密码 %s\n", AP_PASS);
        Serial.printf("[HTTP] 网页地址 http://%s/\n",
                      WiFi.softAPIP().toString().c_str());
        led(20, 0, 0);
    }

    /* ---- 3. mDNS：iPhone / 部分安卓可以直接用 midi.local 打开 ---- */
    if (MDNS.begin("midi")) {
        MDNS.addService("http", "tcp", HTTP_PORT);
        Serial.println("[mDNS] 也可以试 http://midi.local/");
    }

    /* ---- 4. HTTP 服务器 ---- */
    http.on("/", HTTP_GET, []() {
        /* 优先发 FAT 里从 GitHub 拉下来的那份，没有再回落到内置 PAGE_HTML。
           这样改界面只要推 GitHub，板上不重烧也行；拉了半截或者格式不对
           也不会把设备变砖，因为内置那份永远在。 */
        http.sendHeader("Cache-Control", "no-store, must-revalidate");
        if (FFat.exists(NE_WEB_PATH)) {
            File f = FFat.open(NE_WEB_PATH, FILE_READ);
            if (f && f.size() > 512) {
                http.streamFile(f, "text/html; charset=utf-8");
                f.close();
                return;
            }
            if (f) f.close();
        }
        http.send(200, "text/html; charset=utf-8", PAGE_HTML);
    });

    http.on("/api/status", HTTP_GET, []() {
        String j = "{\"ws_clients\":" + String(ws.connectedClients()) +
                   ",\"rssi\":" + String(WiFi.RSSI()) +
                   ",\"uptime_ms\":" + String(millis()) + "}";
        http.send(200, "application/json", j);
    });

    /* ---- 4.1 曲库：挂 FAT、注册 /api/list|play|ctl|del|upload ---- */
    plBegin(&http, &ws);

    /* ---- 4.2 联网 + MP3 ---- */
    neBegin(&http, &ws);

    http.onNotFound([]() {
        http.send(404, "text/plain", "not found");
    });

    http.begin();
    Serial.printf("[HTTP] 监听 %d 端口\n", HTTP_PORT);

    /* ---- 5. WebSocket 服务器 ---- */
    ws.begin();
    ws.onEvent(onWsEvent);
    Serial.printf("[WS]   监听 %d 端口\n", WS_PORT);

    upLen = 0;
    Serial.println("========================================");
    Serial.println("  就绪：让手机连 WiFi，然后打开上面的网址");
    Serial.println("========================================");
}

/* 主循环里任一段超过这个时长就报一行。
   HTTP 请求全部超时、网页上 STATE 断档，根子都是 loop 被某一段拖住；
   有这一行就能直接看出是哪一段，不用再猜。 */
static void loopSlow(const char *tag, uint32_t us)
{
    if (us < 100000) return;
    if (!Serial) return;                /* 没插 USB 就别写，免得反过来阻塞 */
    Serial.printf("[SLOW] %-6s %lu us\n", tag, (unsigned long)us);
}

void loop(void)
{
    uint32_t tA = micros();
    http.handleClient();
    uint32_t tB = micros();
    ws.loop();
    uint32_t tC = micros();
    uartPump();
    uint32_t tD = micros();
    playerPump();          /* 曲库播放的时间调度，误差 1~3ms */
    uint32_t tE = micros();
    neLoop();              /* WiFi 重连 + MP3 分块流控 */
    uint32_t tF = micros();

    loopSlow("http",   tB - tA);
    loopSlow("ws",     tC - tB);
    loopSlow("uart",   tD - tC);
    loopSlow("player", tE - tD);
    loopSlow("net",    tF - tE);
    loopSlow("TOTAL",  tF - tA);
}
