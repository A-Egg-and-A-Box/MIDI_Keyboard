#ifndef NET_EXT_H
#define NET_EXT_H

/* ============================================================================
 *  net_ext.h —— 联网扩展：连路由器、从 GitHub 拉网页、放 MP3
 *
 *  三件事都放这一个头文件，因为它们互相依赖：
 *    · 要放 MP3，串口得是 921600（在 .ino 的 Serial1.begin 里设）
 *    · 要连路由器，就得把 WiFi 从纯 AP 改成 AP+STA
 *    · 要从 GitHub 拉网页，必须已经连上路由器（热点模式没有外网）
 *
 *  MP3 走的是"分块 + 逐块 ACK"的流控：
 *    ESP32 发一块 240 字节 → STM32 写进 VS1053 的 SDI → 回一个 AUDIO_ACK
 *    → ESP32 才发下一块。
 *  921600 下一来一回约 3ms，算下来 60~70KB/s，放 320kbps 的歌都不卡。
 *  不做流控的话 STM32 的 DMA 环和 VS1053 的流缓冲都会被冲爆，声音会断续。
 * ========================================================================== */

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <FFat.h>

#define NE_MP3_DIR    "/mp3"
#define NE_WEB_PATH   "/web/index.html"
#define NE_WEB_URL    "https://raw.githubusercontent.com/A-Egg-and-A-Box/MIDI_Keyboard/main/ESP32/web/index.html"
#define NE_CHUNK      240          /* 一个 AUDIO 帧装多少字节码流 */

/* ---------------- 与 STM32 的帧类型（要和 link.h 对齐） ---------------- */
#define NE_T_AUDIO     0x0F
#define NE_T_AUDIO_CTL 0x10
#define NE_T_AUDIO_ACK 0x11
#define NE_T_ACK       0x7F

static WebServer        *ne_http = nullptr;
static WebSocketsServer *ne_ws   = nullptr;

/* ---------------- WiFi ---------------- */
static Preferences nePrefs;
static String  neSsid, nePass;
static uint8_t neSta = 0;              /* 0=没配 1=连接中 2=已连 3=失败 */
static uint32_t neStaTs = 0;

/* ---------------- MP3 播放状态机 ---------------- */
static File    neFile;
static String  neName;
static uint8_t nePlay = 0;             /* 0=空闲 1=等CTL应答 2=发数据 5=等收尾 4=等CTL关 */
static uint8_t neInflight = 0;         /* 已经发出、还没等到 ACK 的块数 */
static uint32_t neTotal = 0, neSent = 0, neLastAct = 0;
static volatile uint8_t neAudioAck = 0;   /* 收到几个块 ACK，用计数而不是标志 */
static volatile uint8_t neAudioNak = 0;   /* STM32 回 0 表示这块没收下，要重发 */
static volatile uint8_t neCtlAck   = 0;
static uint16_t neLastTake = 0;           /* 上一块多长，nak 时按它回滚 */
static uint8_t  neNakTotal = 0;           /* 连续 nak 的保护，别无限重发同一块 */

/* 每块之间的节拍。STM32 那边不再逐块回 ACK 了（回一次就是一次上行广播，
   一秒上百个小帧会把网页端 TCP 堵死），所以这里得自己按码率控速。
   打开文件时嗅一帧头，把 kbps 算出来，一块 240 字节要多久就定了。 */
static uint16_t neBitrate = 128;          /* kbps，默认按 128 走 */
static uint32_t neNextSend = 0;           /* 下一块最早什么时候发 */
static uint8_t  neNakBurst = 0;           /* 收到 NAK：退回去 + 歇一下 */

/* 一次从 FAT 读 4 块（960 字节）放到 RAM。
   ESP32 的 FAT 和 WiFi 栈共用同一片 SPI Flash，WiFi 收发的时候
   Flash 访问要排队，单次 read 偶尔会抖到几毫秒。
   每块都去读一次，这个抖动就直接落到音频供给上，听起来就是顿一下。
   一次读 4 块，FAT 访问次数降到 1/4，抖动能被后面 3 块吃掉。 */
#define NE_PRE     4
static uint8_t  neCache[NE_CHUNK * NE_PRE];
static uint16_t neCacheLen = 0, neCachePos = 0;

/* 滑动窗口：不等上一块的 ACK 就把下一块推进去。
   原来是"发一块 → 等 ACK → 再发一块"，一来一回把 STM32 喂 VS1053
   的时间全串起来了，240 字节要 15~17ms，吞吐只有 14KB/s，
   128kbps 的歌刚好卡在临界点，听感就是一顿一顿。
   允许 3 块在途，STM32 那边有 2KB 接收缓冲能兜住。 */
#define NE_WINDOW  3

/* ---------------- 上行字节的镜像解析：只为了抓 ACK ---------------- */
static uint8_t neAckSt = 0, neAckType = 0;

static void neFeedAck(uint8_t c)
{
    switch (neAckSt) {
    case 0: neAckSt = (c == 0xA5) ? 1 : 0; break;
    case 1: neAckSt = (c == 0x5A) ? 2 : ((c == 0xA5) ? 1 : 0); break;
    case 2: neAckSt = (c == 0x01) ? 3 : 0; break;
    case 3:                                  /* TYPE */
        if (c == NE_T_AUDIO_ACK || c == NE_T_ACK) { neAckType = c; neAckSt = 4; }
        else neAckSt = 0;
        break;
    case 4: neAckSt = 5; break;              /* SEQ */
    case 5: neAckSt = (c >= 1) ? 6 : 0; break;   /* LEN，至少要 1 字节载荷 */
    case 6:                                  /* 载荷第 1 字节 */
        if (neAckType == NE_T_AUDIO_ACK) {
            /* 载荷就是 STM32 那边的接收结果：1=收进 ring 了，0=ring 满了没收 */
            if (c) { if (neAudioAck < 200) neAudioAck++; }
            else   { if (neAudioNak < 200) neAudioNak++; }
        } else {
            neCtlAck = 1;
        }
        neAckSt = 0;
        break;
    default: neAckSt = 0; break;
    }
}

/* ============================================================================
 *  WiFi：AP + STA 双模
 * ========================================================================== */
static void neStaApply(void)
{
    if (neSsid.length() == 0) { neSta = 0; return; }

    WiFi.mode(WIFI_AP_STA);            /* 热点照旧，额外挂一个 STA */
    WiFi.begin(neSsid.c_str(), nePass.c_str());
    neSta = 1;
    neStaTs = millis();
}

static void neWifiLoop(void)
{
    if (neSta == 1) {
        if (WiFi.status() == WL_CONNECTED) {
            neSta = 2;
        } else if ((uint32_t)(millis() - neStaTs) > 15000) {
            neSta = 3;                  /* 15 秒连不上就认输，别一直卡在连接中 */
        }
    } else if (neSta == 2) {
        if (WiFi.status() != WL_CONNECTED) {   /* 掉线了就重连 */
            neSta = 3;
            neStaTs = millis();
        }
    } else if (neSta == 3) {
        if ((uint32_t)(millis() - neStaTs) > 20000) {
            neStaApply();
        }
    }
}

/* ============================================================================
 *  MP3 播放
 * ========================================================================== */
static void neMp3Stop(void)
{
    if (nePlay != 0) {
        uint8_t p = 0;
        plSendFrame(NE_T_AUDIO_CTL, &p, 1);   /* 告诉 STM32 回 MIDI 模式 */
    }
    if (neFile) neFile.close();
    nePlay = 0;
    neInflight = 0;
    neAudioAck = 0;
    neAudioNak = 0;
    neNakTotal = 0;
    neSent = 0;
    neTotal = 0;
}

/* 打开文件后嗅一帧头，取 bitrate；顺便确认它真的是 MP3。
   VS1053 只认 MPEG Layer3（外加 WAV/WMA），不认 AAC。
   拿 AAC 冒充 .mp3 喂进去，芯片会一直找帧头、DREQ 不翻，
   表现就是"好像能出声、但一秒一顿"。这条检查把这种文件挡在门口。 */
static uint8_t neProbeBitrate(void)
{
    static const uint16_t br1[16] = {0,32,40,48,56,64,80,96,112,128,160,192,224,256,320,0};
    static const uint16_t br2[16] = {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0};
    uint8_t h[10];
    uint8_t w[512];
    uint32_t skip = 0;
    int n, i;

    neBitrate = 128;

    neFile.seek(0);
    n = neFile.read(h, 10);
    if (n == 10 && h[0] == 'I' && h[1] == 'D' && h[2] == '3') {
        skip = 10 + (((uint32_t)h[6] << 21) | ((uint32_t)h[7] << 14) |
                     ((uint32_t)h[8] << 7) | (uint32_t)h[9]);
        if (skip > 300000) skip = 0;         /* ID3 离谱就当没有 */
    }

    neFile.seek(skip);
    n = neFile.read(w, sizeof(w));
    if (n <= 4) { neFile.seek(0); return 0; }

    for (i = 0; i + 4 <= n; i++) {
        if (w[i] != 0xFF || (w[i + 1] & 0xE0) != 0xE0) continue;
        uint8_t ver = (w[i + 1] >> 3) & 3;
        uint8_t lay = (w[i + 1] >> 1) & 3;
        uint8_t bi  = (w[i + 2] >> 4) & 0xF;
        if (lay != 1 || bi < 1 || bi > 14) continue;    /* 只要 Layer3 */
        neBitrate = (ver == 3) ? br1[bi] : br2[bi];
        break;
    }
    if (i + 4 > n) { neFile.seek(0); return 0; }        /* 一个有效帧头都没有 */

    neFile.seek(skip);
    neCacheLen = 0;
    neCachePos = 0;
    return 1;
}

static int neMp3Start(const String &name)
{
    if (nePlay != 0) neMp3Stop();

    String p = String(NE_MP3_DIR) + "/" + name;
    neFile = FFat.open(p.c_str(), FILE_READ);
    if (!neFile) return 0;

    if (!neProbeBitrate()) {                 /* 不是 MP3，别往芯片里灌 */
        neFile.close();
        neName = "";
        return 0;
    }

    neName  = name;
    neTotal = neFile.size();
    neSent  = 0;
    neCacheLen = 0;
    neCachePos = 0;
    neNakBurst = 0;
    neNextSend = millis() + 20;

    uint8_t on = 1;
    plSendFrame(NE_T_AUDIO_CTL, &on, 1);
    neCtlAck = 0;
    neAudioAck = 0;
    neAudioNak = 0;
    neNakTotal = 0;
    neLastTake = 0;
    neInflight = 0;
    nePlay = 1;
    neLastAct = millis();
    return 1;
}

/* 1 = 发出一块，0 = 文件读完，-1 = 这圈发不出去（TX 环没地方） */
static int neMp3Chunk(void)
{
    if (!neFile) return 0;

    /* 先看 TX 环有没有地方，没地方就先不读文件——
       读出来再丢会把码流咬掉一块，声音直接爆。反正下一圈还会进来。 */
    if (Serial1.availableForWrite() < (int)NE_CHUNK + 8) return -1;

    if (neCachePos >= neCacheLen) {
        int n = neFile.read(neCache, sizeof(neCache));
        if (n <= 0) return 0;
        neCacheLen = (uint16_t)n;
        neCachePos = 0;
    }

    uint16_t avail = neCacheLen - neCachePos;
    uint8_t  take  = (avail > NE_CHUNK) ? NE_CHUNK : (uint8_t)avail;

    plSendFrame(NE_T_AUDIO, neCache + neCachePos, take);
    neCachePos += take;
    neSent  += take;
    neLastTake = take;
    neInflight++;
    neLastAct = millis();
    return 1;
}

/* 跳到第 sec 秒。
   VS1053 在 SM_STREAM 下没有时间轴，它就是个纯数据流解码器，不认"第几秒"。
   但 MP3 是分帧的，每帧自带 0xFFEx 同步字，所以从文件里任意位置开始喂，
   芯片会自己找下一个帧头接上，最多丢一帧（26ms）。
   所以 seek 就是"算字节偏移 → 从那儿继续读"，CBR 下足够准。
   VBR 会有偏差（按平均码率算），但这种文件本来就不该给 SM_STREAM 用。 */
static int neMp3Seek(uint32_t sec)
{
    if (nePlay == 0 || !neFile) return 0;

    uint32_t bps = (uint32_t)neBitrate * 1000 / 8;      /* 每秒字节数 */
    uint32_t off = sec * bps;

    if (neTotal && off >= neTotal) off = neTotal - 1;

    uint8_t clr = 2;                                    /* 2 = 只清缓冲，不退模式 */
    plSendFrame(NE_T_AUDIO_CTL, &clr, 1);

    neFile.seek(off);
    neCacheLen = 0;
    neCachePos = 0;
    neSent     = off;
    neInflight = 0;
    neAudioAck = 0;
    neAudioNak = 0;
    neNakTotal = 0;
    neNakBurst = 0;
    neLastAct  = millis();
    neNextSend = millis() + 10;
    nePlay     = 2;                                     /* 已经在解码模式里，直接接着发 */
    return 1;
}

static void neMp3Loop(void)
{
    if (nePlay == 0) return;

    /* 先把攒下的块 ACK 全部消费掉 */
    while (neAudioAck > 0) {
        neAudioAck--;
        if (neInflight) neInflight--;
        neNakTotal = 0;                 /* 有进账就把 nak 计数清掉，只防"连续" */
        neLastAct = millis();
    }

    /* STM32 回 0：ring 满了，这块没吃下。退回去等下一圈重发。
       连续 30 次都吃不下去说明对面卡死了，别无限循环。 */
    while (neAudioNak > 0) {
        neAudioNak--;
        if (neInflight) neInflight--;
        if (neCachePos >= neLastTake) {
            neCachePos -= neLastTake;
            if (neSent >= neLastTake) neSent -= neLastTake;
        }
        neLastAct = millis();
        neNakBurst = 1;                /* 下一圈先歇 30ms，等 ring 放掉一点 */
        if (++neNakTotal > 30) {
            uint8_t off = 0;
            plSendFrame(NE_T_AUDIO_CTL, &off, 1);
            if (neFile) neFile.close();
            nePlay = 0;
            neInflight = 0;
            return;
        }
    }

    /* 6 秒没有任何进展就强行收场，避免卡死时琴永远弹不响 */
    if ((uint32_t)(millis() - neLastAct) > 6000) {
        uint8_t off = 0;
        plSendFrame(NE_T_AUDIO_CTL, &off, 1);
        if (neFile) neFile.close();
        nePlay = 0;
        neInflight = 0;
        return;
    }

    if (nePlay == 1) {                       /* 等"进入解码模式"的应答 */
        if (neCtlAck) { neCtlAck = 0; nePlay = 2; }
        return;
    }

    if (nePlay == 2) {
        /* 按码率派节拍：一块 NE_CHUNK 字节要多久发一次，
           等于 NE_CHUNK*8/bitrate 毫秒。128k 就是 15ms，320k 是 6ms。
           发得比码率快，STM32 的 4KB ring 会被灌满，它就会回 NAK，
           那时退回去、歇 30ms —— 等于自动降到芯片真正吃得下的速度。 */
        if (neNakBurst) {
            neNakBurst = 0;
            neNextSend = millis() + 30;
            return;
        }
        if ((int32_t)(millis() - neNextSend) < 0) return;

        int r = neMp3Chunk();
        if (r > 0) {
            neNextSend = millis() + (uint32_t)((NE_CHUNK * 8 + neBitrate - 1) / neBitrate);
        } else if (r == 0) {
            nePlay = 5;                      /* 文件读完 */
            neLastAct = millis();
        }
        return;
    }

    if (nePlay == 5) {
        /* STM32 不再逐块 ACK，这里按时间估：ring 4KB + 芯片内部 FIFO，
           128kbps 下最多 300ms 就放空。等 800ms 再收尾，足够。 */
        if ((uint32_t)(millis() - neLastAct) > 800) {
            uint8_t off = 0;
            plSendFrame(NE_T_AUDIO_CTL, &off, 1);
            neCtlAck = 0;
            nePlay = 4;
            neLastAct = millis();
        }
        return;
    }

    if (nePlay == 4 && neCtlAck) {
        neCtlAck = 0;
        if (neFile) neFile.close();
        nePlay = 0;
    }
}

/* ============================================================================
 *  HTTP 接口
 * ========================================================================== */
static String neJsonEsc(const String &s)
{
    String o;
    for (size_t i = 0; i < s.length(); i++) {
        char c = s[i];
        if (c == '"' || c == '\\') o += '\\';
        o += c;
    }
    return o;
}

static void neApiNet(void)
{
    String j = "{\"sta\":";
    j += neSta;
    j += ",\"ssid\":\"";
    j += neJsonEsc(neSsid);
    j += "\",\"ip\":\"";
    j += (neSta == 2) ? WiFi.localIP().toString() : String("");
    j += "\",\"ap\":\"";
    j += WiFi.softAPIP().toString();
    j += "\",\"rssi\":";
    j += (neSta == 2) ? WiFi.RSSI() : 0;
    j += "}";
    ne_http->sendHeader("Cache-Control", "no-store");
    ne_http->send(200, "application/json", j);
}

static void neApiNetSet(void)
{
    String s = ne_http->arg("ssid");
    String p = ne_http->arg("pass");

    if (s.length() > 0) {
        nePrefs.putString("ssid", s);
        nePrefs.putString("pass", p);
        neSsid = s;
        nePass = p;
        neStaApply();
    }
    ne_http->sendHeader("Cache-Control", "no-store");
    ne_http->send(200, "application/json", "{\"ok\":1}");
}

/* ---- MP3 列表 ---- */
static void neApiMp3List(void)
{
    String j = "{\"ok\":1,\"tot\":";
    j += (nePlay != 0) ? neTotal : 0;
    j += ",\"pos\":";
    j += (nePlay != 0) ? neSent : 0;
    j += ",\"cur\":\"";
    j += (nePlay != 0) ? neJsonEsc(neName) : String("");
    j += "\",\"list\":[";

    File d = FFat.open(NE_MP3_DIR);
    bool first = true;
    uint16_t guard = 0;                 /* openNextFile 万一不返回空，别把 loop 挂死 */
    if (d && d.isDirectory()) {
        File f = d.openNextFile();
        while (f && guard++ < 256) {
            if (!f.isDirectory()) {
                if (!first) j += ',';
                j += "{\"n\":\"";
                j += neJsonEsc(String(f.name()));
                j += "\",\"sz\":";
                j += (uint32_t)f.size();
                j += "}";
                first = false;
            }
            f = d.openNextFile();
        }
    }
    j += "]}";
    ne_http->sendHeader("Cache-Control", "no-store");
    ne_http->send(200, "application/json", j);
}

/* 播放进度：只回三个变量，不碰 FAT、不拼列表。
   网页原来每秒打一次 /api/mp3list，那个会把目录从头 openNextFile 一遍、
   再重新拼一遍 JSON，正好卡在音频供给的节奏上，
   听感就是"每隔一秒顿一下"。 */
static void neApiMp3Pos(void)
{
    uint8_t  on  = (nePlay != 0) ? 1 : 0;
    uint32_t tot = on ? neTotal : 0;
    uint32_t pos = on ? neSent  : 0;
    uint32_t bps = (uint32_t)neBitrate * 1000 / 8;      /* 每秒字节数 */
    uint32_t dur = (bps && tot) ? (tot / bps) : 0;
    uint32_t now = (bps) ? (pos / bps) : 0;

    String j = "{\"cur\":\"";
    j += on ? neJsonEsc(neName) : String("");
    j += "\",\"tot\":";  j += tot;
    j += ",\"pos\":";    j += pos;
    j += ",\"br\":";     j += neBitrate;
    j += ",\"dur\":";    j += dur;                      /* 总时长（秒），网页画进度条用 */
    j += ",\"sec\":";    j += now;                      /* 当前秒，网页显示时间用 */
    j += "}";
    ne_http->sendHeader("Cache-Control", "no-store");
    ne_http->send(200, "application/json", j);
}

/* 拖动进度条：?sec=N */
static void neApiMp3Seek(void)
{
    uint32_t sec = (uint32_t)ne_http->arg("sec").toInt();
    int ok = neMp3Seek(sec);

    String j = "{\"ok\":";
    j += ok;
    j += ",\"sec\":";
    j += sec;
    j += "}";
    ne_http->sendHeader("Cache-Control", "no-store");
    ne_http->send(200, "application/json", j);
}

static void neApiMp3Play(void)
{
    String n = ne_http->arg("n");
    if (n.length() == 0) { ne_http->send(400, "application/json", "{\"ok\":0}"); return; }
    int rc = neMp3Start(n);
    ne_http->sendHeader("Cache-Control", "no-store");
    if (rc) ne_http->send(200, "application/json", "{\"ok\":1}");
    else    ne_http->send(200, "application/json", "{\"ok\":0,\"err\":\"notmp3\"}");
}

static void neApiMp3Ctl(void)
{
    String a = ne_http->arg("a");
    if (a == "stop") neMp3Stop();
    ne_http->sendHeader("Cache-Control", "no-store");
    ne_http->send(200, "application/json", "{\"ok\":1}");
}

static void neApiMp3Del(void)
{
    String n = ne_http->arg("n");
    if (n.length()) {
        String p = String(NE_MP3_DIR) + "/" + n;
        if (nePlay != 0 && n == neName) neMp3Stop();
        FFat.remove(p.c_str());
    }
    ne_http->sendHeader("Cache-Control", "no-store");
    ne_http->send(200, "application/json", "{\"ok\":1}");
}

/* 网页试听用：把 FAT 里的 mp3 原样吐出去 */
static void neApiMp3File(void)
{
    String n = ne_http->arg("n");
    String p = String(NE_MP3_DIR) + "/" + n;
    if (n.length() == 0 || !FFat.exists(p)) {
        ne_http->send(404, "text/plain", "no file");
        return;
    }

    /* 试听是手机在放，键盘那边就停掉。
       streamFile() 是同步的，几 MB 的文件会把 handleClient() 占住好几秒，
       这期间 UART 上行没人收、MP3 供给必然断 —— 与其让它卡，不如干脆停。 */
    neMp3Stop();

    File f = FFat.open(p, FILE_READ);
    if (!f) { ne_http->send(500, "text/plain", "open fail"); return; }
    /* 这里绝对不能再调 sendHeader：streamFile() 内部会自己发 200 和
       Content-Length，前面多塞一个头会让响应体前面挂一段空行，
       手机的 <audio> 拿到畸形响应直接不播。 */
    ne_http->streamFile(f, "audio/mpeg");
    f.close();
}

static File neUpFile;
static uint32_t neUpT0 = 0;      /* 上传起始时刻，结束时算实测速率 */

static void neUpHandle(void)
{
    HTTPUpload &up = ne_http->upload();

    if (up.status == UPLOAD_FILE_START) {
        neMp3Stop();                        /* 上传时别放，串口会堵 */
        neUpT0 = millis();
        if (!FFat.exists(NE_MP3_DIR)) FFat.mkdir(NE_MP3_DIR);
        String p = String(NE_MP3_DIR) + "/" + up.filename;
        neUpFile = FFat.open(p.c_str(), FILE_WRITE);
    } else if (up.status == UPLOAD_FILE_WRITE) {
        if (neUpFile) neUpFile.write(up.buf, up.currentSize);
    } else if (up.status == UPLOAD_FILE_END) {
        if (neUpFile) neUpFile.close();
        uint32_t ms = millis() - neUpT0;
        if (ms == 0) ms = 1;
        /* 实测速率：判断上传慢到底卡在 FAT 写入还是 WiFi */
        Serial.printf("[UP] mp3 %u B / %u ms = %u KB/s\n",
                      (unsigned)up.totalSize, (unsigned)ms,
                      (unsigned)((up.totalSize / 1024u) * 1000u / ms));
    } else if (up.status == UPLOAD_FILE_ABORTED) {
        /* 手机取消/断线时只会走这里，不会走 END。
           漏掉这一支的话文件句柄一直挂着，后面再开文件就可能失败。 */
        if (neUpFile) neUpFile.close();
    }
}

static void neApiMp3Up(void)
{
    ne_http->sendHeader("Cache-Control", "no-store");
    ne_http->send(200, "application/json", "{\"ok\":1}");
}

/* ---- 从 GitHub 拉网页 ---- */
static void neApiWebPull(void)
{
    if (neSta != 2) {
        ne_http->send(503, "application/json", "{\"ok\":0,\"e\":\"没连上路由器\"}");
        return;
    }

    WiFiClientSecure *cli = new WiFiClientSecure();
    cli->setInsecure();                     /* 只读公开文件，不校验证书，省 40KB */
    HTTPClient https;
    https.setTimeout(15000);
    https.setConnectTimeout(8000);

    int code = 0;
    String body;

    if (https.begin(*cli, NE_WEB_URL)) {
        code = https.GET();
        if (code == HTTP_CODE_OK) {
            body = https.getString();
        }
        https.end();
    }
    delete cli;

    /* 拉回来的一律先验货，宁可报错也不能把坏网页写进 FAT。
       之前只查了"200 + 含 <html"，可是 GitHub 的限流页、403 页也含 <html，
       一旦写进去，FAT 里那份会盖住内置网页，网页就再也打不开了。
       真正的 index.html 是 49KB，少于 20KB 的一律当失败。 */
    if (code != HTTP_CODE_OK) {
        String j = "{\"ok\":0,\"e\":\"HTTP ";
        j += code;
        j += "\"}";
        ne_http->send(200, "application/json", j);
        return;
    }

    if (body.length() < 20000 || body.indexOf("<!DOCTYPE") < 0) {
        String j = "{\"ok\":0,\"e\":\"内容不像网页(";
        j += body.length();
        j += "B)\"}";
        ne_http->send(200, "application/json", j);
        return;
    }

    if (!FFat.exists("/web")) FFat.mkdir("/web");
    /* 先删再写。FILE_WRITE 本身是截断，但如果上一次留下的是一份
       拉了一半的文件，残留的字节会跟新内容拼在一起，最后谁也不是。 */
    if (FFat.exists(NE_WEB_PATH)) FFat.remove(NE_WEB_PATH);
    File f = FFat.open(NE_WEB_PATH, FILE_WRITE);
    if (!f) {
        ne_http->send(200, "application/json", "{\"ok\":0,\"e\":\"写不进 FAT\"}");
        return;
    }
    f.print(body);
    f.close();

    String j = "{\"ok\":1,\"sz\":";
    j += body.length();
    j += "}";
    ne_http->sendHeader("Cache-Control", "no-store");
    ne_http->send(200, "application/json", j);
}

/* 网页存不存在、多大 */
static void neApiWebInfo(void)
{
    uint32_t sz = 0;
    uint8_t  has = FFat.exists(NE_WEB_PATH) ? 1 : 0;

    if (has) {
        File f = FFat.open(NE_WEB_PATH, FILE_READ);
        if (f) { sz = f.size(); f.close(); }
    }

    String j = "{\"ok\":1,\"has\":";
    j += has;
    j += ",\"sz\":";
    j += sz;
    j += ",\"url\":\"";
    j += NE_WEB_URL;
    j += "\"}";
    ne_http->sendHeader("Cache-Control", "no-store");
    ne_http->send(200, "application/json", j);
}

/* ============================================================================
 *  初始化
 * ========================================================================== */
static void neBegin(WebServer *h, WebSocketsServer *w)
{
    ne_http = h;
    ne_ws   = w;

    nePrefs.begin("netcfg", false);
    neSsid = nePrefs.getString("ssid", "");
    nePass = nePrefs.getString("pass", "");

    if (!FFat.exists(NE_MP3_DIR)) FFat.mkdir(NE_MP3_DIR);

    ne_http->on("/api/net",      HTTP_GET,  neApiNet);
    ne_http->on("/api/net",      HTTP_POST, neApiNetSet);
    ne_http->on("/api/mp3list",  HTTP_GET,  neApiMp3List);
    ne_http->on("/api/mp3pos",   HTTP_GET,  neApiMp3Pos);
    ne_http->on("/api/mp3seek",  HTTP_GET,  neApiMp3Seek);
    ne_http->on("/api/mp3play",  HTTP_POST, neApiMp3Play);
    ne_http->on("/api/mp3ctl",   HTTP_POST, neApiMp3Ctl);
    ne_http->on("/api/mp3del",   HTTP_POST, neApiMp3Del);
    ne_http->on("/api/webinfo",  HTTP_GET,  neApiWebInfo);
    ne_http->on("/api/webpull",  HTTP_POST, neApiWebPull);
    ne_http->on("/api/mp3file",  HTTP_GET,  neApiMp3File);
    ne_http->on("/api/mp3up",    HTTP_POST, neApiMp3Up, neUpHandle);

    if (neSsid.length()) neStaApply();
}

/* 每 3 秒报一次实际供给速率。
   128kbps 的歌要 16KB/s，320kbps 要 40KB/s。
   这里长期低于 18KB/s，卡顿就是供给不足，跟解码器、跟喇叭都没关系；
   如果一直是 80KB/s 以上还在卡，那问题在 STM32 侧或 VS1053 本身。
   注意 neSent 在换歌时会被清零，这里必须挡住下溢，否则算出一个天文数字。 */
static void neMp3Stat(void)
{
    static uint32_t statTs = 0, statSent = 0;
    uint32_t now = millis();
    if ((uint32_t)(now - statTs) < 3000) return;

    uint32_t dt = now - statTs;
    uint32_t d  = (neSent >= statSent) ? (neSent - statSent) : 0;
    statTs   = now;
    statSent = neSent;

    if (nePlay == 0 || !Serial) return;
    Serial.printf("[MP3] %lu B/s  br=%uk  %lu/%lu\n",
                  (unsigned long)((uint32_t)((uint64_t)d * 1000ULL / dt)),
                  (unsigned)neBitrate,
                  (unsigned long)neSent, (unsigned long)neTotal);
}

static void neLoop(void)
{
    neWifiLoop();
    neMp3Loop();
    neMp3Stat();
}

#endif
