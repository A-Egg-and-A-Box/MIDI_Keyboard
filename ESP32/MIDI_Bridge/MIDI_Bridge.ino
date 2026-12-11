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
#define LINK_BAUD     115200

#define HTTP_PORT     80
#define WS_PORT       81

/* 板载状态灯（NANO 板丝印 LED-GPIO48），WS2812 单线 RGB */
#define PIN_RGB       48

/* ===========================================================================
 *  2. 全局对象
 * =========================================================================== */

WebServer        http(HTTP_PORT);
WebSocketsServer ws(WS_PORT);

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

#define UP_BUF_SIZE   512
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
    }

    /* 再判断要不要发出去：攒满了，或者线路已经安静 3ms 了 */
    if (upLen > 0) {
        if (upLen >= UP_BUF_SIZE || (uint32_t)(millis() - lastByteTs) >= UP_HOLD_MS) {
            uplinkFlush();
        }
    }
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
        /* 核心：原样透传给 STM32，不做任何解释 */
        if (len > 0) Serial1.write(payload, len);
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
      --acc:#2f81f7;--ok:#3fb950;--bad:#f85149;--warn:#d29922}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;background:var(--bg);color:var(--fg);
     font:14px/1.55 -apple-system,"Segoe UI","PingFang SC","Microsoft YaHei",sans-serif}
.wrap{max-width:780px;margin:0 auto;padding:14px 14px 40px}
header{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin-bottom:14px}
h1{font-size:16px;margin:0;font-weight:600;letter-spacing:.5px}
.dots{margin-left:auto;display:flex;gap:11px;font-size:11px;color:var(--dim)}
.dot{display:flex;align-items:center;gap:5px}
.dot i{width:7px;height:7px;border-radius:50%;background:#484f58;display:block;transition:.2s}
.dot.on i{background:var(--ok);box-shadow:0 0 6px var(--ok)}
.dot.err i{background:var(--bad);box-shadow:0 0 6px var(--bad)}
.card{background:var(--card);border:1px solid var(--line);border-radius:11px;
      padding:13px;margin-bottom:11px}
.card h2{font-size:11px;color:var(--dim);margin:0 0 11px;font-weight:500;letter-spacing:1.2px}
.keys{display:grid;grid-template-columns:repeat(5,1fr);gap:7px}
.key{background:#21262d;border:1px solid var(--line);border-radius:8px;
     padding:17px 0;text-align:center;font-size:13px;font-weight:600;
     user-select:none;touch-action:none;transition:background .06s,transform .06s;
     cursor:pointer;color:#c9d1d9}
.key.press{background:var(--acc);border-color:var(--acc);color:#fff;transform:scale(.95)}
.row{display:flex;align-items:center;gap:11px;margin-bottom:11px}
.row:last-child{margin-bottom:0}
.row label{width:66px;font-size:12px;color:var(--dim);flex:none}
.row input[type=range]{flex:1;-webkit-appearance:none;height:4px;border-radius:2px;
     background:#30363d;outline:none}
.row input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:17px;height:17px;
     border-radius:50%;background:var(--acc);cursor:pointer}
.row .val{width:34px;text-align:right;font-size:12px;color:var(--fg);flex:none;
     font-variant-numeric:tabular-nums}
.btn{background:#21262d;border:1px solid var(--line);color:var(--fg);
     border-radius:7px;padding:9px 15px;font-size:13px;cursor:pointer;transition:.15s}
.btn:hover{border-color:var(--acc);color:#fff}
.btn:active{transform:scale(.97)}
.btns{display:flex;gap:8px;flex-wrap:wrap}
#logtxt{background:#010409;border-radius:7px;padding:9px;height:185px;overflow-y:auto;
     font:11px/1.7 ui-monospace,Consolas,monospace;color:#8b949e;white-space:pre-wrap;
     word-break:break-all}
.tx{color:#58a6ff}.rx{color:#3fb950}.er{color:#f85149}.wr{color:#d29922}
.tip{font-size:12px;color:var(--warn);margin-top:9px;line-height:1.6}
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

  <div class="card">
    <h2>琴键（点按发声）</h2>
    <div class="keys" id="keys"></div>
  </div>

  <div class="card">
    <h2>参数</h2>
    <div class="row"><label>音量</label>
      <input type="range" id="sVol" min="0" max="127" value="125">
      <span class="val" id="vVol">125</span></div>
    <div class="row"><label>八度</label>
      <input type="range" id="sOct" min="1" max="7" value="5">
      <span class="val" id="vOct">5</span></div>
    <div class="row"><label>乐器</label>
      <input type="range" id="sIns" min="0" max="127" value="0">
      <span class="val" id="vIns">0</span></div>
  </div>

  <div class="card">
    <h2>调试</h2>
    <div class="btns" style="margin-bottom:11px">
      <button class="btn" onclick="sendHello()">握手 HELLO</button>
      <button class="btn" onclick="sendState()">查状态</button>
      <button class="btn" onclick="clearLog()">清空日志</button>
    </div>
    <div id="logtxt"></div>
    <div class="tip" id="tip">提示：整板上电后要先用键盘选一个模式，否则 STM32 只显示菜单、不发声也不上报。</div>
  </div>
</div>

<script>
/* ---------------------------------------------------------------------------
 *  协议常量（必须与 STM32 的 link.h 完全一致）
 * ------------------------------------------------------------------------- */
const SOF1 = 0xA5, SOF2 = 0x5A, VER = 0x01;
const T = {
  0x01:'MIDI_RAW', 0x02:'NOTE', 0x03:'PARAM_SET', 0x04:'PARAM_RPT',
  0x05:'STATE',    0x06:'TRANSPORT', 0x0B:'HELLO', 0x0C:'DIAG', 0x7F:'ACK'
};
/* 参数编号，与 link.h 的 LINK_P_xxx 对应 */
const P = { INSTRUMENT:0, OCTAVE:1, MAJOR:2, DAMPER:3, MODULATION:4,
            REVERB:5, CHORUS:6, EXPRESSION:7, VOLUME:8 };

/* ---------------------------------------------------------------------------
 *  CRC8：poly 0x07，init 0x00，覆盖 VER..PAYLOAD（不含 A5 5A，不含 CRC 本身）
 *  和 STM32 侧 link.c 的实现必须一模一样，否则全部帧都会被丢掉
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

/* ---------------------------------------------------------------------------
 *  组帧：A5 5A | VER | TYPE | SEQ | LEN | PAYLOAD... | CRC8
 *  帧总长 = 7 + LEN
 * ------------------------------------------------------------------------- */
let seq = 0;
function build(type, payload){
  payload = payload || [];
  const body = [VER, type, seq++ & 0xFF, payload.length].concat(payload);
  return new Uint8Array([SOF1, SOF2].concat(body, [crc8(body)]));
}

function hex(u8){
  return Array.from(u8).map(b => b.toString(16).toUpperCase().padStart(2,'0')).join(' ');
}

/* ---------------------------------------------------------------------------
 *  拆帧：从字节流里找 A5 5A，按 LEN 取整帧，校验 CRC
 *  用滑动窗口的思路：不合格就丢一个字节继续找，这样即使中间粘了半帧也能自愈
 * ------------------------------------------------------------------------- */
let rxBuf = [];

function feed(bytes){
  for (let i = 0; i < bytes.length; i++) rxBuf.push(bytes[i]);

  while (rxBuf.length >= 2){
    if (rxBuf[0] !== SOF1 || rxBuf[1] !== SOF2){ rxBuf.shift(); continue; }
    if (rxBuf.length < 7) break;                  /* 头都不全，等 */

    const len   = rxBuf[5];
    const total = 7 + len;
    if (rxBuf.length < total) break;              /* 帧不完整，等 */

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
 *  收到一帧之后的处理
 * ------------------------------------------------------------------------- */
let lastRxTs = 0;

function onFrame(type, pl){
  lastRxTs = Date.now();
  setDot('dStm', true);

  let desc = '';
  switch (type){
    case 0x04: /* PARAM_RPT：9 个参数 */
      desc = '音量=' + pl[8] + ' 八度=' + pl[1] + ' 乐器=' + pl[0];
      syncUi(pl);
      break;
    case 0x05: /* STATE：模式, 录制, tick 低, tick 高 */
      desc = '模式=' + pl[0] + ' 录制=' + (pl[1] ? '进行中' : '空闲');
      break;
    case 0x0C: /* DIAG：OLED 在线 */
      desc = 'OLED ' + (pl[0] ? '在线' : '离线');
      break;
    case 0x7F: /* ACK */
      desc = '应答 ' + (T[pl[0]] || ('0x' + pl[0].toString(16))) +
             ' → ' + (pl[1] === 0 ? '成功' : '失败');
      break;
    default:
      desc = '';
  }
  log('rx', (T[type] || ('0x' + type.toString(16))) + (desc ? '  ' + desc : ''));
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
    log('wr', '如果 STM32 还没上线，请先在键盘上选一个模式');
    sendState();
  };

  ws.onclose = function(){
    wsReady = false;
    setDot('dWs', false);
    retry = Math.min(retry + 1, 6);
    const wait = 400 * retry;
    log('er', 'WebSocket 断开，' + wait + 'ms 后重连');
    setTimeout(connect, wait);
  };

  ws.onerror = function(){ /* onclose 会跟着来，不重复处理 */ };

  ws.onmessage = function(ev){
    if (ev.data instanceof ArrayBuffer) feed(new Uint8Array(ev.data));
    else if (ev.data === 'P') { /* 心跳回包，忽略 */ }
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

function sendState(){
  /* 没有专门的"查询状态"命令，靠 HELLO 触发 STM32 回 ACK + STATE + PARAM_RPT */
  sendHello();
}

function sendParam(id, value){
  if (send(build(0x03, [id, value]))) log('tx', 'PARAM_SET  #' + id + ' = ' + value);
}

function sendNote(note, vel, on){
  if (send(build(0x02, [0, note, vel, on ? 1 : 0]))) {
    log('tx', 'NOTE ' + note + ' vel=' + vel + (on ? ' 按下' : ' 抬起'));
  }
}

/* ---------------------------------------------------------------------------
 *  UI 事件
 * ------------------------------------------------------------------------- */
const NOTE_NAMES = ['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
function noteName(n){
  return NOTE_NAMES[n % 12] + (Math.floor(n / 12) - 1);
}

/* 15 个键，C4 起的大调音阶（对应 3×5 的键盘布局） */
const SCALE = [60,62,64,65,67,69,71,72,74,76,77,79,81,83,84];

(function makeKeys(){
  const box = document.getElementById('keys');
  SCALE.forEach(function(n){
    const k = document.createElement('div');
    k.className = 'key';
    k.textContent = noteName(n);
    k.dataset.note = n;

    function down(e){
      e.preventDefault();
      k.classList.add('press');
      sendNote(n, 100, true);
    }
    function up(e){
      e.preventDefault();
      k.classList.remove('press');
      sendNote(n, 0, false);
    }

    k.addEventListener('pointerdown', down);
    k.addEventListener('pointerup', up);
    k.addEventListener('pointercancel', up);
    k.addEventListener('pointerleave', function(e){
      if (k.classList.contains('press')) up(e);
    });
    box.appendChild(k);
  });
})();

function bindSlider(id, valId, paramId){
  const s = document.getElementById(id);
  const v = document.getElementById(valId);
  s.addEventListener('input', function(){
    v.textContent = s.value;
  });
  s.addEventListener('change', function(){
    sendParam(paramId, parseInt(s.value, 10));
  });
}
bindSlider('sVol', 'vVol', P.VOLUME);
bindSlider('sOct', 'vOct', P.OCTAVE);
bindSlider('sIns', 'vIns', P.INSTRUMENT);

/* STM32 上报参数后，把滑块同步过去（避免网页显示和实际不一致） */
function syncUi(pl){
  const map = [[8,'sVol','vVol'], [1,'sOct','vOct'], [0,'sIns','vIns']];
  map.forEach(function(m){
    const el = document.getElementById(m[1]);
    if (!el || document.activeElement === el) return;  /* 用户正在拖就别抢 */
    el.value = pl[m[0]];
    document.getElementById(m[2]).textContent = pl[m[0]];
  });
}

/* ---------------------------------------------------------------------------
 *  状态灯
 * ------------------------------------------------------------------------- */
function setDot(id, ok){
  const el = document.getElementById(id);
  if (!el) return;
  el.classList.toggle('on', ok);
  el.classList.toggle('err', !ok);
}

setDot('dWifi', true);                 /* 能打开这个页面，说明 WiFi 已经通了 */
setDot('dWs', false);
setDot('dStm', false);

/* STM32 每 500ms 推一次，2 秒收不到就判离线 */
setInterval(function(){
  if (Date.now() - lastRxTs > 2000) setDot('dStm', false);
}, 500);

window.addEventListener('beforeunload', function(){
  if (ws && wsReady) ws.close();
});

connect();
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

    /* ---- 1. 先把到 STM32 的串口开起来 ---- */
    Serial1.begin(LINK_BAUD, SERIAL_8N1, PIN_UART_RX, PIN_UART_TX);
    Serial.printf("[UART] %d bps  RX=GPIO%d  TX=GPIO%d\n",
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
        http.send(200, "text/html; charset=utf-8", PAGE_HTML);
    });

    http.on("/api/status", HTTP_GET, []() {
        String j = "{\"ws_clients\":" + String(ws.connectedClients()) +
                   ",\"rssi\":" + String(WiFi.RSSI()) +
                   ",\"uptime_ms\":" + String(millis()) + "}";
        http.send(200, "application/json", j);
    });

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

void loop(void)
{
    http.handleClient();
    ws.loop();
    uartPump();
}
