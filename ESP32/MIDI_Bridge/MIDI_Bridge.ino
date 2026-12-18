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
 *  分区表：Custom（工程自带 partitions.csv，1.625MB APP / 13.3MB FATFS）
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

/* 蓝牙通道（ble_bridge.h，定义在下方 dlqPush 之后）。这里先放前置声明：
   uplinkFlush() 要把每一批上行帧顺手塞给 BLE，而它比头文件定义得早。 */
static inline bool bleSubscribed(void);
static void bleUpPush(const uint8_t *p, size_t n);
static bool bleBegin(void);
static void bleLoop(void);

/* ---------------------------------------------------------------------------
 *  日志镜像：同时写到原生 USB CDC（Serial）和 UART0（Serial0 → 板载 CH343）
 *
 *  本工程 FQBN 是 USBMode=hwcdc / CDCOnBoot=cdc，Serial 宏指向原生 USB 口；
 *  只插 CH343 那根 USB-C 时，应用日志一条也看不到（只有 ROM 启动横幅）。
 *  Serial0 是 UART0（TX=GPIO43 / RX=GPIO44），板上经 CH343 转成 USB，
 *  所以让日志走双路：插哪个口都能看。
 *
 *  原生 USB 没插时 HWCDC::write() 只是丢弃数据、不会阻塞，写两份是安全的；
 *  这里仍用 if (Serial) 跳过没插的那一路，省掉无用的环形缓冲操作。
 * ------------------------------------------------------------------------- */
class LogMirror : public Print {
public:
    size_t write(uint8_t c) override {
        if (Serial) Serial.write(c);
        return Serial0.write(c);
    }
    size_t write(const uint8_t *buf, size_t n) override {
        if (Serial) Serial.write(buf, n);
        return Serial0.write(buf, n);
    }
};
static LogMirror Log;

/* 曲库与播放器：FAT 分区存 .mid，解析成事件表，按毫秒把 NOTE 帧喂给 STM32。
   以前这套活在 STM32 里（6KB Flash + 20ms 定时器 + 录制向导），现在搬过来了。 */
#include "midi_player.h"
#include "boot_anim.h"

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
#define UP_HOLD_MS    1

static uint8_t  upBuf[UP_BUF_SIZE];
static size_t   upLen      = 0;
static uint32_t lastByteTs = 0;

/* --- 上行帧扫描：按帧解析（带 CRC8 校验），顺便给 MP3 流控模块喂回调 ---
   原来字节一到就原样塞进 WebSocket 缓冲，MP3 模块再另写一套镜像解析器抓 ACK；
   现在统一成这一套，帧完整且校验通过后：
     · 普通帧       → 原样转发给网页（和以前一模一样）
     · AUDIO_ACK    → 只交给 neOnStmFrame()（额度/NAK），不进网页缓冲 ——
                      320kbps 时一秒上百帧额度通告，广播给手机会把 TCP 堵死
   校验失败的残帧直接丢（网页端本来也解析不了）。 --- */
#define RX_PUMP_MAX  1024                /* 每圈最多捞这么多字节，剩下下圈再读，
                                            防止 STM32 洪泛把 http/ws 饿死 */
#define UP_FRAME_MAX (6 + 250 + 1)
static uint8_t  scBuf[UP_FRAME_MAX];
static uint16_t scN = 0;
static uint8_t  scSt = 0, scType = 0, scLen = 0, scIdx = 0, scCrc = 0;
static uint32_t rxByteWin = 0, rxWinTs = 0;
static uint16_t rxTypeCnt[256];

static void uplinkAdd(const uint8_t *p, uint16_t n)
{
    if (upLen + n > UP_BUF_SIZE) uplinkFlush();
    if (upLen + n > UP_BUF_SIZE) return;      /* 防御：flush 后仍放不下就丢这一帧 */
    memcpy(upBuf + upLen, p, n);
    upLen += (size_t)n;
}

static void rxScan(uint8_t b)
{
    rxByteWin++;
    switch (scSt) {
    case 0: if (b == 0xA5) { scBuf[0] = b; scN = 1; scSt = 1; } break;
    case 1:
        if (b == 0x5A) { scBuf[scN++] = b; scSt = 2; }
        else if (b == 0xA5) { scBuf[0] = b; scN = 1; scSt = 1; }
        else scSt = 0;
        break;
    case 2: if (b == 0x01) { scBuf[scN++] = b; scCrc = crc8Upd(0, b); scSt = 3; } else scSt = 0; break;
    case 3: scType = b; scBuf[scN++] = b; scCrc = crc8Upd(scCrc, b); scSt = 4; break;
    case 4: scBuf[scN++] = b; scCrc = crc8Upd(scCrc, b); scSt = 5; break;         /* SEQ */
    case 5:
        scLen = b; scBuf[scN++] = b; scCrc = crc8Upd(scCrc, b);
        if (scLen > 250) { scSt = 0; break; }
        scIdx = 0; scSt = (scLen == 0) ? 7 : 6;
        break;
    case 6:
        scBuf[scN++] = b; scCrc = crc8Upd(scCrc, b);
        if (++scIdx >= scLen) scSt = 7;
        break;
    case 7:
        if (b == scCrc) {
            rxTypeCnt[scType]++;
            if (scType != 0x11) {             /* AUDIO_ACK 不转发给网页 */
                scBuf[scN] = b;
                uplinkAdd(scBuf, (uint16_t)(scN + 1));
            }
            neOnStmFrame(scType, scBuf + 6, scLen);
        }
        scSt = 0;
        break;
    default: scSt = 0; break;
    }
}

static void uplinkFlush(void)
{
    if (upLen == 0) return;

    if (ws.connectedClients() > 0) {
        ws.broadcastBIN(upBuf, upLen);
    }
    if (bleSubscribed()) {
        bleUpPush(upBuf, upLen);       /* 蓝牙通道：进上行环，bleLoop 按 MTU 切片发 */
    }
    upLen = 0;
}

static void uartPump(void)
{
    /* 先把此刻能读的读进来；每圈设上限，STM32 一旦刷爆也不能拖住 loop */
    int budget = RX_PUMP_MAX;
    while (Serial1.available() > 0 && budget-- > 0) {
        int c = Serial1.read();
        if (c < 0) break;
        lastByteTs = millis();
        rxScan((uint8_t)c);
    }

    /* 线路安静 1ms（或缓冲满）就把攒好的帧推给网页 */
    if (upLen > 0 && (upLen >= UP_BUF_SIZE || (uint32_t)(millis() - lastByteTs) >= UP_HOLD_MS)) {
        uplinkFlush();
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

/* 下行小环：TX 环暂时装不下的帧先排队，下一圈 loop 再发，不再直接丢帧。
   和弦突发时多个 NoteOn 同时到达，TX 环一满旧逻辑会整帧丢掉，
   表现就是"下一个音没响"。环满才丢弃余量，不卡死。 */
#define DLQ_SIZE 512
static uint8_t dlq[DLQ_SIZE];
static uint16_t dlqH = 0, dlqT = 0;

static void dlqPush(const uint8_t *p, uint16_t n)
{
    for (uint16_t i = 0; i < n; i++) {
        uint16_t nx = (uint16_t)((dlqT + 1) % DLQ_SIZE);
        if (nx == dlqH) break;
        dlq[dlqT] = p[i];
        dlqT = nx;
    }
}

static void dlqPump(void)
{
    while (dlqH != dlqT) {
        uint16_t freew = Serial1.availableForWrite();
        if (freew == 0) break;
        uint16_t b = (dlqH < dlqT) ? (uint16_t)(dlqT - dlqH)
                                   : (uint16_t)(DLQ_SIZE - dlqH);
        if (b > freew) b = freew;
        Serial1.write(dlq + dlqH, b);
        dlqH = (uint16_t)((dlqH + b) % DLQ_SIZE);
    }
}

static void onWsEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t len)
{
    switch (type) {

    case WStype_CONNECTED: {
        IPAddress ip = ws.remoteIP(num);
        Log.printf("[WS] 网页 #%u 已连接，来自 %s\n", num, ip.toString().c_str());
        led(0, 0, 40);
        break;
    }

    case WStype_DISCONNECTED:
        Log.printf("[WS] 网页 #%u 断开，还剩 %u 个\n", num, ws.connectedClients());
        if (ws.connectedClients() == 0) led(0, 20, 0);
        break;

    case WStype_BIN:
        /* 核心：原样透传给 STM32，不做任何解释。
           不盲写：先入下行小环，loop 里 dlqPump 按 TX 环余量发出，丢帧改排队。 */
        if (len > 0) dlqPush(payload, (uint16_t)len);
        break;

    case WStype_TEXT:
        /* 文本帧只用来做延迟探测，不参与业务 */
        if (len == 1 && payload[0] == 'P') ws.sendTXT(num, "P");
        break;

    default:
        break;
    }
}

/* 蓝牙透明管道：NimBLE GATT（Nordic UART Service）。
   放这里而不是文件头：它的回调要用到上面的 Log 和 dlqPush。 */
#include "ble_bridge.h"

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

#include "web_page.h"

/* ===========================================================================
 *  7. 启动
 * =========================================================================== */

void setup(void)
{
    Serial.begin(115200);       /* 原生 USB CDC，插上就能在串口监视器里看 */
    /* CH343 转串口接在 UART0 上，应用日志镜像一份到这里，插一根线就能看 */
    Serial0.setTxBufferSize(2048);
    Serial0.begin(115200);
    delay(200);

    Log.println();
    Log.println("========================================");
    Log.println("  MIDI Keyboard Web Bridge  (ESP32-S3)");
    Log.println("========================================");

    /* 启动信息：换板后先看这一行，确认 Flash/PSRAM 识别正确。
       N16R8 应为 Flash 16384KB、PSRAM 8192KB；若 PSRAM 报 0，说明 PSRAM
       档位选错（应选 OPI/Octal），大缓冲会退回内部堆，容易卡顿。 */
    Log.printf("[CHIP] Flash %u KB  PSRAM %u KB  空闲堆 %u KB  空闲PSRAM %u KB\n",
                  (unsigned)ESP.getFlashChipSize() / 1024,
                  (unsigned)ESP.getPsramSize() / 1024,
                  (unsigned)ESP.getFreeHeap() / 1024,
                  (unsigned)ESP.getFreePsram() / 1024);

    /* ---- 1. 先把到 STM32 的串口开起来 ----
       921600 是每毫秒 92 字节。默认 RX 缓冲只有 256 字节，够跑 2.8ms；
       只要 loop 转慢一点（写 FAT、发大文件）就会丢字节，上行帧直接断档。
       缓冲必须在 begin() 之前设，begin() 之后再设不生效。
       TX 缓冲给到 2KB：uart_write_bytes 在环满时会一直等，环越大越不容易撞上。 */
    Serial1.setRxBufferSize(4096);
    Serial1.setTxBufferSize(2048);
    Serial1.begin(LINK_BAUD, SERIAL_8N1, PIN_UART_RX, PIN_UART_TX);
    Log.printf("[UART] %d bps  RX=GPIO%d  TX=GPIO%d  RXbuf=4096 TXbuf=2048\n",
                  LINK_BAUD, PIN_UART_RX, PIN_UART_TX);

    /* ---- 2. 联网 ----
       只开热点，不连路由器。少一个 STA 后台重连，按键往返会稳一些，
       也免得板子一直去试一个早就删掉的旧路由配置。 */
    WiFi.mode(WIFI_AP);
    /* 关掉 WiFi 省电（modem sleep）：默认省电会让收发按 beacon 周期醒来，
       实测按键往返会周期性抖 20~100ms。 */
    WiFi.setSleep(false);

    /* 固定信道 6（2.4GHz，避开 1/11 边缘）、不隐藏、最多 4 个客户端。
       第一次没起来就等 300ms 重试一次，避免偶发起热点失败导致搜不到。 */
    bool apOK = WiFi.softAP(AP_SSID, AP_PASS, 6, 0, 4);
    if (!apOK) {
        delay(300);
        apOK = WiFi.softAP(AP_SSID, AP_PASS, 6, 0, 4);
    }

    /* 设备连上/离开热点时打串口日志：能区分“压根没连上”和“连上了但网页打不开”。 */
    WiFi.onEvent([](arduino_event_id_t ev, arduino_event_info_t) {
        if (ev == ARDUINO_EVENT_WIFI_AP_STACONNECTED) Log.println("[WiFi] 设备已连上热点");
        else if (ev == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) Log.println("[WiFi] 设备离开热点");
    });

    Log.printf("[WiFi] 热点 %s : %s  信道=6  在线设备=%d\n",
                  apOK ? "已开启" : "开启失败", AP_SSID, WiFi.softAPgetStationNum());
    Log.printf("[WiFi] 密码 %s\n", AP_PASS);
    Log.printf("[HTTP] 热点地址 http://%s/\n", WiFi.softAPIP().toString().c_str());
    led(20, 0, 0);

    /* ---- 3. mDNS：iPhone / 部分安卓可以直接用 midi.local 打开 ---- */
    if (MDNS.begin("midi")) {
        MDNS.addService("http", "tcp", HTTP_PORT);
        Log.println("[mDNS] 也可以试 http://midi.local/");
    }

    /* ---- 4. HTTP 服务器 ---- */
    http.on("/", HTTP_GET, []() {
        /* 网页打不开时，先看这行有没有打印出来：
           有 → 请求已经到板子了，问题在内容/浏览器；
           没有 → 手机根本没连上这台设备，别在代码里找。 */
        Log.printf("[WEB] 请求网页，内置 %u 字节\n", (unsigned)strlen(PAGE_HTML));

        /* 优先发 FAT 里从 GitHub 拉下来的那份，没有再回落到内置 PAGE_HTML。
           阈值 20000 是有意的：正常的 index.html 有 49KB。拉了一半的文件、
           或者 GitHub 限流页（也含 <html>，以前就是这么混进去的）都过不了这道闸，
           所以坏文件永远盖不住内置那份，网页不会打不开。 */
        http.sendHeader("Cache-Control", "no-store, must-revalidate");
        if (FFat.exists(NE_WEB_PATH)) {
            File f = FFat.open(NE_WEB_PATH, FILE_READ);
            if (f && f.size() >= 20000) {
                http.streamFile(f, "text/html; charset=utf-8");
                f.close();
                return;
            }
            if (f) f.close();
        }
        http.send(200, "text/html; charset=utf-8", PAGE_HTML);
    });

    /* 开机动画：预抠像奶蛙帧序列（WebP 雪碧图）+ 笑声，全部内嵌固件，不占 FFat 曲库盘。
       网页用 canvas 画帧，不用 <video>，所以不会出现播放器进度条/黑底。 */
    http.on("/api/bootimg", HTTP_GET, []() {
        if (!http.hasArg("i")) { http.send(400, "text/plain", "missing i"); return; }
        int i = http.arg("i").toInt();
        if (i < 0 || i >= BOOT_SHEET_N) { http.send(404, "text/plain", "no sheet"); return; }
        http.sendHeader("Cache-Control", "no-store");
        http.send_P(200, "image/webp", (PGM_P)(BOOT_SHEET_DATA + BOOT_SHEET_OFF[i]), BOOT_SHEET_LEN[i]);
    });
    http.on("/api/bootaudio", HTTP_GET, []() {
        http.sendHeader("Cache-Control", "no-store");
        http.send_P(200, "audio/ogg", (PGM_P)BOOT_AUDIO, BOOT_AUDIO_LEN);
    });

    http.on("/api/status", HTTP_GET, []() {
        String j = "{\"ws_clients\":" + String(ws.connectedClients()) +
                   ",\"stations\":" + String(WiFi.softAPgetStationNum()) +
                   ",\"channel\":6" +
                   ",\"uptime_ms\":" + String(millis()) + "}";
        http.send(200, "application/json", j);
    });

    /* ---- 4.1 曲库：挂 FAT、注册 /api/list|play|ctl|del|upload ---- */
    plBegin(&http, &ws);

    /* FAT 挂完之后才知道网页文件到底有没有，这一行要放在 plBegin 之后。 */
    {
        uint32_t wsz = 0;
        if (FFat.exists(NE_WEB_PATH)) {
            File wf = FFat.open(NE_WEB_PATH, FILE_READ);
            if (wf) { wsz = wf.size(); wf.close(); }
        }
        Log.printf("[WEB] FAT 网页 %u 字节 %s\n", wsz,
                      (wsz >= 20000) ? "(用这一份)" : "(跳过，用内置)");
    }

    /* ---- 4.2 联网 + MP3 ---- */
    neBegin(&http, &ws);

    http.onNotFound([]() {
        http.send(404, "text/plain", "not found");
    });

    http.begin();
    Log.printf("[HTTP] 监听 %d 端口\n", HTTP_PORT);

    /* ---- 5. WebSocket 服务器 ---- */
    ws.begin();
    ws.onEvent(onWsEvent);
    Log.printf("[WS]   监听 %d 端口\n", WS_PORT);

    /* ---- 5.1 蓝牙（BLE）----
       和热点并存：网页挂在公网（GitHub Pages）时点右上角「蓝牙」走这条；
       本机热点那条 WebSocket 照旧可用。两条通道互斥由网页端保证。 */
    bleBegin();

    upLen = 0;
    /* AP 自检放最后：这里 USB 早就稳定了，这条一定能被串口看到。
       softAP 返回 false 就是没广播出去，手机上当然也找不到热点。 */
    Log.printf("[WiFi] AP 自检：%s  SSID=%s  IP=%s  模式=%d\n",
                  apOK ? "已开启" : "开启失败",
                  AP_SSID,
                  WiFi.softAPIP().toString().c_str(),
                  (int)WiFi.getMode());
    Log.println("========================================");
    Log.println("  就绪：让手机连 WiFi，然后打开上面的网址");
    Log.println("========================================");
}

/* 主循环里任一段超过这个时长就报一行。
   HTTP 请求全部超时、网页上 STATE 断档，根子都是 loop 被某一段拖住；
   有这一行就能直接看出是哪一段，不用再猜。 */
static void loopSlow(const char *tag, uint32_t us)
{
    if (us < 100000) return;
    /* 走镜像日志：就算只插 CH343（原生 USB 没插）也能在串口里看到 */
    Log.printf("[SLOW] %-6s %lu us\n", tag, (unsigned long)us);
}

void loop(void)
{
    uint32_t tA = micros();
    http.handleClient();
    uint32_t tB = micros();
    ws.loop();
    uint32_t tC = micros();
    uartPump();
    dlqPump();             /* 把排队的下行帧按 TX 环余量发给 STM32 */
    bleLoop();             /* 把上行环按 MTU 切片 notify 给蓝牙网页 */
    uint32_t tD = micros();
    playerPump();          /* 曲库播放的时间调度，误差 1~3ms */
    uint32_t tE = micros();
    neLoop();              /* WiFi 重连 + MP3 分块流控 */
    uint32_t tF = micros();

    /* 每秒打一次上行字节/帧类型统计，洪泛时直接看出是谁在刷 */
    if ((uint32_t)(millis() - rxWinTs) >= 1000) {
        if (rxByteWin > 0) {
            char line[180];
            int n = sprintf(line, "[RX] %lu B/s", (unsigned long)rxByteWin);
            for (int t = 0; t < 256; t++) {
                if (rxTypeCnt[t] && n < 140) {
                    n += sprintf(line + n, " 0x%02X=%u", t, rxTypeCnt[t]);
                }
                rxTypeCnt[t] = 0;
            }
            Log.println(line);
        }
        rxByteWin = 0;
        rxWinTs = millis();
    }

    /* 每 5 秒自检一次热点：模式被切走或拿到 0.0.0.0 就重新拉起，自愈一次。 */
    static uint32_t apCheckTs = 0;
    if ((uint32_t)(millis() - apCheckTs) >= 5000) {
        apCheckTs = millis();
        if (WiFi.getMode() != WIFI_MODE_AP || WiFi.softAPIP() == IPAddress(0, 0, 0, 0)) {
            Log.println("[WiFi] 热点异常，重新拉起");
            WiFi.softAP(AP_SSID, AP_PASS, 6, 0, 4);
        }
    }

    loopSlow("http",   tB - tA);
    loopSlow("ws",     tC - tB);
    loopSlow("uart",   tD - tC);
    loopSlow("player", tE - tD);
    loopSlow("net",    tF - tE);
    loopSlow("TOTAL",  tF - tA);
}
