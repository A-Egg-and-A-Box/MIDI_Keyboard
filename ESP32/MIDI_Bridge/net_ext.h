#ifndef NET_EXT_H
#define NET_EXT_H

/* ============================================================================
 *  net_ext.h —— 本地 MP3 播放扩展（纯热点内网，不连路由器、不拉外网）
 *
 *  MP3 推流：ESP32 ──UART 921600──► STM32 ring(4KB) ──► VS1053 SDI
 *
 *  流控（与 STM32 link.h 对齐）：
 *    新 STM32（DIAG 帧带 LINK_DIAG_F_CREDIT 能力位）走"字节额度"：
 *      STM32 每把 ring 喂走 256B 就上行一帧 AUDIO_ACK(2 字节小端 = 还能写多少字节，
 *      已扣 2304 安全余量)；ESP32 把额度记下来，每发一块 240B 扣掉，扣完就等下一帧。
 *      发送速度完全由 VS1053 实际消耗驱动 —— 不猜码率、VBR 也不卡；
 *      额度留了余量，ring 不会被灌满，也就没有 NAK / 丢块 / 停播。
 *      AUDIO_ACK 帧只进这里的回调，不会被转发到网页的 WebSocket。
 *    老 STM32（没有能力位）自动退化成按码率开环节拍 + 收 NAK(1 字节 0) 退回重发。
 * ========================================================================== */

#include <FFat.h>

#define NE_MP3_DIR    "/mp3"
#define NE_WEB_PATH   "/web/index.html"
#define NE_CHUNK      240          /* 一个 AUDIO 帧装多少字节码流 */

/* 容量：512KB 是给 FAT 留的余量，不允许上传把盘塞满；
   曲库为空时按 3.5MB/首 估算还能放几首（128kbps、4 分钟的歌约 3.8MB）。 */
#define NE_FS_RESERVE   524288U
#define NE_AVG_SONG     3670016U

/* ---------------- 与 STM32 的帧类型（要和 link.h 对齐） ---------------- */
#define NE_T_AUDIO     0x0F
#define NE_T_AUDIO_CTL 0x10
#define NE_T_AUDIO_ACK 0x11
#define NE_T_ACK       0x7F
#define NE_T_DIAG      0x0C
#define NE_DIAG_CREDIT 0x01        /* DIAG 第 2 字节：STM32 支持字节额度流控 */

#define NE_CTL_RETRY_MS  800       /* CTL 应答这么久没来就重发一次 */
#define NE_STALL_MS      6000      /* 这么久没任何进展/额度 → 认为链路断了，收尾 */
#define NE_END_WAIT_MS   1200      /* 文件读完等 ring 排空的兜底超时 */

static WebServer        *ne_http = nullptr;
static WebSocketsServer *ne_ws   = nullptr;

/* ---------------- MP3 播放状态机 ---------------- */
/* nePlay: 0=空闲 1=等进入解码应答 2=推流 4=等关闭应答 5=等 ring 排空 */
static File     neFile;
static String   neName;
static uint8_t  nePlay = 0;
static uint8_t  nePaused = 0;      /* 暂停：文件不关、位置不动，只停供码流 */
static uint32_t neTotal = 0;       /* 文件总字节（含 ID3，展示用） */
static uint32_t neStartOff = 0;    /* 第一帧音频在文件里的偏移（探测时跳过 ID3） */
static uint32_t neSent = 0;        /* 已推到的文件偏移 */
static uint32_t neLastAct = 0;
static uint32_t neCtlTs = 0, neEndTs = 0;
static uint8_t  neCtlAck = 0, neWaitCtl = 0, neCtlPay = 0;
static uint16_t neBitrate = 128;   /* kbps；VBR 文件取 Xing/VBRI 头里的平均码率 */

/* 流控 */
static uint8_t  neCredit = 0;      /* 1 = 对端支持字节额度（DIAG 能力位） */
static uint16_t neAdvFree = 0;     /* 对端最近通告的可用额度 */
static uint16_t neUsed = 0;        /* 上次通告后又发出去多少字节 */
static uint32_t neAdvSeq = 0;      /* 收到几帧额度（排空判断用） */
static uint32_t neEndSeq = 0;
static uint8_t  neDrained = 0;     /* 文件读完后已看到 ring 额度涨回最高档 */
static uint32_t neDrainTs = 0;     /* 看到排空之后再等一会儿，让芯片内部 FIFO 放完尾音 */
static uint32_t neNextUs = 0;      /* 老固件开环节拍：下一块最早什么时刻发 */
static uint8_t  neLastLen = 0;     /* 老固件 NAK 退回：上一块多长 */

/* 预读缓存：一次从 FAT 读 4 块（960B）。
   ESP32 的 FAT 和 WiFi 栈共用同一片 SPI Flash，单次 read 偶尔会抖到几毫秒；
   4 块一起读，FAT 访问次数降到 1/4，抖动被后面 3 块吃掉。 */
#define NE_PRE     4
static uint8_t  neCache[NE_CHUNK * NE_PRE];
static uint16_t neCacheLen = 0, neCachePos = 0;
static uint8_t  neChunk[NE_CHUNK]; /* 待发的一块：TX 环没地方时留到下一圈再发 */
static uint16_t neChunkLen = 0;

/* ---------------- 上行帧回调：由 MIDI_Bridge.ino 的帧扫描器在 CRC 通过后调用 ---------------- */
static void neOnStmFrame(uint8_t type, const uint8_t *pay, uint8_t len)
{
    switch (type) {
    case NE_T_ACK:                       /* 0x7F：pay[0] = 被应答的帧类型 */
        if (neWaitCtl && len >= 1 && pay[0] == NE_T_AUDIO_CTL) {
            /* 在回调里就地结束「等应答」：帧是顺序到达的，ACK 之前的额度都是上一阶段残留（已丢），
               ACK 之后紧跟着到的新额度必须收下，否则会把 STM32 的首帧额度漏掉。 */
            neWaitCtl = 0;
            neCtlAck = 1;
            neAdvFree = 0; neUsed = 0;
        }
        break;

    case NE_T_AUDIO_ACK:
        if (neWaitCtl) break;            /* 上一个阶段残留的额度/NAK，丢掉 */
        if (len >= 2) {                  /* 额度通告：小端 uint16 */
            neCredit  = 1;
            neAdvFree = (uint16_t)(pay[0] | ((uint16_t)pay[1] << 8));
            neUsed    = 0;
            neAdvSeq++;
            neLastAct = millis();
        } else if (len >= 1 && pay[0] == 0 && !neCredit && nePlay == 2) {
            /* 老固件 NAK：ring 满了没收下这一块 → 退回上一块的位置，歇 15ms 重发 */
            uint32_t off = neSent - neLastLen;
            if (off < neStartOff) off = neStartOff;
            if (neFile) neFile.seek(off);
            neCacheLen = 0; neCachePos = 0;
            neChunkLen = 0;
            neSent = off;
            neNextUs = micros() + 15000;
            neLastAct = millis();
        } else if (len >= 1 && pay[0] == 0) {
            neAdvFree = 0;               /* 新固件兜底 NAK：额度清零，等下一帧 */
            neUsed = 0;
        }
        break;

    case NE_T_DIAG:
        if (len >= 2 && (pay[1] & NE_DIAG_CREDIT)) neCredit = 1;
        break;

    default:
        break;
    }
}

/* ============================================================================
 *  MP3 播放
 * ========================================================================== */
static void neFinish(void)             /* 收尾：关文件、清状态 */
{
    if (neFile) neFile.close();
    nePlay = 0;
    nePaused = 0;
    neWaitCtl = 0;
    neCtlAck = 0;
    neTotal = 0;
    neStartOff = 0;
    neSent = 0;
    neCacheLen = 0; neCachePos = 0;
    neChunkLen = 0;
    neAdvFree = 0; neUsed = 0;
    neLastLen = 0;
    neDrained = 0;
}

static void neSendCtl(uint8_t pay)     /* 发 CTL 并开始等应答 */
{
    plSendFrame(NE_T_AUDIO_CTL, &pay, 1);
    neCtlPay = pay;
    neCtlAck = 0;
    neWaitCtl = 1;
    neCtlTs = millis();
}

static void neMp3Stop(void)
{
    if (nePlay != 0) {
        uint8_t p = 0;
        plSendFrame(NE_T_AUDIO_CTL, &p, 1);   /* 告诉 STM32 回 MIDI 模式 */
    }
    neFinish();
}

/* ---- MP3 帧头 / 码率探测 ----
   打开文件后嗅第一帧：确认它真的是 MPEG Layer3，并取码率。
   VS1053 不认 AAC，AAC 冒充 .mp3 喂进去芯片一直找帧头、DREQ 不翻，
   听感就是"好像能出声、但一秒一顿"，这条检查把这种文件挡在门口。 */
static const uint16_t neBr1[16] = {0,32,40,48,56,64,80,96,112,128,160,192,224,256,320,0};
static const uint16_t neBr2[16] = {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0};
static const uint32_t neSr1[4]  = {44100,48000,32000,0};
static const uint32_t neSr2[4]  = {22050,24000,16000,0};
static const uint32_t neSr25[4] = {11025,12000,8000,0};

static uint32_t neBe32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint8_t neFrameInfo(const uint8_t *w, int n, int i,
                           uint16_t *kbps, uint32_t *flen, uint32_t *sr, uint8_t *ver)
{
    uint8_t b1, b2, v, layer, bi, si, pad;
    if (i + 4 > n) return 0;
    if (w[i] != 0xFF || (w[i + 1] & 0xE0) != 0xE0) return 0;
    b1 = w[i + 1]; b2 = w[i + 2];
    v     = (b1 >> 3) & 3;             /* 3=MPEG1 2=MPEG2 0=MPEG2.5 1=保留 */
    layer = (b1 >> 1) & 3;             /* 1=Layer III */
    bi    = (b2 >> 4) & 0xF;           /* 码率索引 1..14 */
    si    = (b2 >> 2) & 3;             /* 采样率索引 0..2 */
    pad   = (b2 >> 1) & 1;
    if (v == 1 || layer != 1 || bi == 0 || bi == 15 || si == 3) return 0;
    *kbps = (v == 3) ? neBr1[bi] : neBr2[bi];
    *sr   = (v == 3) ? neSr1[si] : ((v == 2) ? neSr2[si] : neSr25[si]);
    if (*kbps == 0 || *sr == 0) return 0;
    *flen = ((v == 3) ? 144UL : 72UL) * (uint32_t)(*kbps) * 1000UL / *sr + pad;
    if (*flen < 24 || *flen > 1732) return 0;
    *ver = v;
    return 1;
}

static uint16_t neAvgKbps(uint32_t bytes, uint32_t frames, uint32_t sr, uint8_t ver)
{
    double dur, kb;
    if (!bytes || !frames || !sr) return 0;
    dur = (double)frames * (double)((ver == 3) ? 1152 : 576) / (double)sr;
    kb = (double)bytes * 8.0 / dur / 1000.0;
    if (kb < 8.0) kb = 8.0;
    if (kb > 320.0) kb = 320.0;
    return (uint16_t)(kb + 0.5);
}

/* VBR 文件首帧码率不代表平均码率：看首帧里的 Xing/Info/VBRI 头，
   用其中的总帧数/总字节算平均码率（CBR 的 Info 头算出来就是标称码率）。 */
static uint16_t neVbrBitrate(const uint8_t *w, int n, int i, uint16_t kbps, uint32_t sr, uint8_t ver)
{
    int p, q;
    uint8_t crc = (w[i + 1] & 1) ? 0 : 2;          /* protection bit=0 表示带 2 字节 CRC */
    uint8_t mono = (((w[i + 3] >> 6) & 3) == 3);

    p = i + 4 + crc + (mono ? (ver == 3 ? 17 : 9) : (ver == 3 ? 32 : 17));
    if (p + 8 <= n && (memcmp(w + p, "Xing", 4) == 0 || memcmp(w + p, "Info", 4) == 0)) {
        uint32_t flags = neBe32(w + p + 4);
        uint32_t frames = 0, bytes = 0;
        q = p + 8;
        if ((flags & 1) && q + 4 <= n) { frames = neBe32(w + q); q += 4; }
        if ((flags & 2) && q + 4 <= n) { bytes  = neBe32(w + q); }
        uint16_t avg = neAvgKbps(bytes, frames, sr, ver);
        if (avg) return avg;
    }
    q = i + 36;                                    /* VBRI 固定在帧头后 32 字节 */
    if (q + 18 <= n && memcmp(w + q, "VBRI", 4) == 0) {
        uint16_t avg = neAvgKbps(neBe32(w + q + 10), neBe32(w + q + 14), sr, ver);
        if (avg) return avg;
    }
    return kbps;
}

static uint8_t neProbeBitrate(void)
{
    static uint8_t w[2048];
    uint8_t h[10];
    uint32_t skip = 0, size;
    int n, i;

    neBitrate = 128;
    neStartOff = 0;
    size = neFile.size();
    neFile.seek(0);
    n = neFile.read(h, 10);
    if (n == 10 && h[0] == 'I' && h[1] == 'D' && h[2] == '3') {
        skip = 10UL + (((uint32_t)h[6] << 21) | ((uint32_t)h[7] << 14) |
                       ((uint32_t)h[8] << 7)  | (uint32_t)h[9]);
        if (h[5] & 0x10) skip += 10;               /* ID3v2.4 footer */
        if (skip + 4 >= size) return 0;
    }

    neFile.seek(skip);
    n = neFile.read(w, sizeof(w));
    if (n < 4) return 0;

    for (i = 0; i + 4 <= n; i++) {
        uint16_t kbps, k2;
        uint32_t flen, sr, f2, s2;
        uint8_t ver, v2;
        if (!neFrameInfo(w, n, i, &kbps, &flen, &sr, &ver)) continue;
        /* 在缓冲范围内再验下一个帧头：对得上才是真同步，不是标签/噪声里的巧合字节 */
        if (i + (int)flen + 4 <= n) {
            if (!neFrameInfo(w, n, i + (int)flen, &k2, &f2, &s2, &v2)) continue;
            if (v2 != ver || s2 != sr) continue;
        }
        neBitrate  = neVbrBitrate(w, n, i, kbps, sr, ver);
        neStartOff = skip + (uint32_t)i;
        neFile.seek(neStartOff);
        return 1;
    }
    return 0;
}

static int neMp3Start(const String &name)
{
    if (nePlay != 0) neFinish();       /* 复用同一解码模式：CTL=1 会清 ring 并重新计额度 */

    String p = String(NE_MP3_DIR) + "/" + name;
    neFile = FFat.open(p.c_str(), FILE_READ);
    if (!neFile) return 0;

    if (!neProbeBitrate()) {           /* 不是 MP3，别往芯片里灌 */
        neFile.close();
        neName = "";
        return 0;
    }

    neName  = name;
    neTotal = neFile.size();
    neSent  = neStartOff;
    nePaused = 0;
    nePlay   = 1;                      /* 等 CTL=1 应答后再推流 */
    neLastAct = millis();
    neSendCtl(1);
    return 1;
}

/* 跳到第 sec 秒。
   VS1053 在 SM_STREAM 下没有时间轴，但 MP3 是分帧的、每帧自带 0xFFEx 同步字，
   从文件任意位置开始喂，芯片会自己找下一个帧头接上，最多丢一帧（26ms）。
   所以 seek = 算字节偏移 → CTL=2 清 ring → 从那儿继续读（CBR 下足够准）。 */
static int neMp3Seek(uint32_t sec)
{
    uint32_t bps, off;

    if (nePlay != 2 || !neFile) return 0;

    bps = (uint32_t)neBitrate * 1000UL / 8UL;
    off = neStartOff + sec * bps;
    if (neTotal && off >= neTotal) off = neTotal - 1;
    if (off < neStartOff) off = neStartOff;

    neFile.seek(off);
    neCacheLen = 0; neCachePos = 0;
    neChunkLen = 0;
    neSent = off;
    nePaused = 0;
    neLastAct = millis();
    neSendCtl(2);                      /* 只清 ring 不退出模式；等应答期间不发数据 */
    return 1;
}

/* 从缓存/文件取下一块放到 neChunk：1=有块，0=文件读完 */
static int nePullChunk(void)
{
    uint16_t avail;

    if (neChunkLen) return 1;
    if (!neFile) return 0;
    if (neCachePos >= neCacheLen) {
        int n = neFile.read(neCache, sizeof(neCache));
        if (n <= 0) return 0;
        neCacheLen = (uint16_t)n;
        neCachePos = 0;
    }
    avail = neCacheLen - neCachePos;
    neChunkLen = (avail > NE_CHUNK) ? NE_CHUNK : avail;
    memcpy(neChunk, neCache + neCachePos, neChunkLen);
    neCachePos += neChunkLen;
    return 1;
}

static void neSendChunk(void)
{
    plSendFrame(NE_T_AUDIO, neChunk, (uint8_t)neChunkLen);
    neLastLen = (uint8_t)neChunkLen;
    neSent += neChunkLen;
    neUsed += neChunkLen;
    neChunkLen = 0;
    neLastAct = millis();
}

static void neMp3Loop(void)
{
    uint32_t now = millis();

    if (nePlay == 0) return;

    /* 暂停：只停供码流，文件和字节位置都留着；刷新 neLastAct 别让看门狗收掉 */
    if (nePaused) { neLastAct = now; return; }

    /* 链路哑了（既不收额度也没进展）：收尾回 MIDI，别卡死 */
    if ((uint32_t)(now - neLastAct) > NE_STALL_MS) {
        neMp3Stop();
        return;
    }

    /* CTL 握手：发过 CTL 后等 0x7F 应答，没等到之前不发数据 */
    if (neWaitCtl || neCtlAck) {
        if (!neCtlAck) {
            if ((uint32_t)(now - neCtlTs) > NE_CTL_RETRY_MS) neSendCtl(neCtlPay);
            return;
        }
        neCtlAck = 0;
        if (nePlay == 4) {             /* CTL=0 的应答到了：收尾 */
            neFinish();
            return;
        }
        neNextUs = micros() + 5000;    /* 新一段：之后等 STM32 的新额度（或开环节拍） */
        neLastAct = now;
        if (nePlay == 1) nePlay = 2;
    }

    if (nePlay == 2) {
        if (neCredit) {
            /* 额度流控：额度够一块就发，一圈内能发多少发多少 */
            for (;;) {
                int32_t room;
                if (!nePullChunk()) { nePlay = 5; neEndTs = now; neEndSeq = neAdvSeq; return; }
                room = (int32_t)neAdvFree - (int32_t)neUsed;
                if (room < (int32_t)neChunkLen) return;        /* 额度用完，等下一帧 */
                if (Serial1.availableForWrite() < (int)neChunkLen + 8) return;
                neSendChunk();
            }
        } else {
            /* 老固件降级：按码率开环节拍（微秒级；落后时后续圈会自然追赶） */
            if ((int32_t)(micros() - neNextUs) < 0) return;
            if (!nePullChunk()) { nePlay = 5; neEndTs = now; neEndSeq = neAdvSeq; return; }
            if (Serial1.availableForWrite() < (int)neChunkLen + 8) return;
            neSendChunk();
            neNextUs += (uint32_t)NE_CHUNK * 8000UL / neBitrate;
        }
        return;
    }

    if (nePlay == 5) {
        /* 文件读完：等 ring 里的余量排空再关解码模式。
           新固件的额度会随排空涨回来：额度重新贴近上限（≥1600/1791）就是 ring 快空了；
           看到之后再等一小会儿让芯片内部 FIFO 的尾音放完。
           老固件没有额度，只靠时间兜底。 */
        if (neCredit && neAdvSeq != neEndSeq) {
            neEndSeq = neAdvSeq;
            if (!neDrained && neAdvFree >= 1600) { neDrained = 1; neDrainTs = now; }
        }
        int done = 0;
        if (neDrained && (uint32_t)(now - neDrainTs) > 350) done = 1;
        if ((uint32_t)(now - neEndTs) > NE_END_WAIT_MS) done = 1;
        if (done) {
            nePlay = 4;
            neSendCtl(0);
        }
        return;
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

/* 可用容量：总容量 - 已用 - 预留余量，余量是 FAT 不能吃满的保护。 */
static uint32_t neFsUsable(void)
{
    uint32_t tot = (uint32_t)FFat.totalBytes();
    uint32_t used = (uint32_t)FFat.usedBytes();
    uint32_t freeB = (tot > used + NE_FS_RESERVE) ? (tot - used - NE_FS_RESERVE) : 0;
    return freeB;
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

    /* 先把列表和已用总字节攒出来，顺便算平均单首大小，用来估还能放几首 */
    String listJson = "";
    uint32_t szSum = 0, cnt = 0;
    File d = FFat.open(NE_MP3_DIR);
    bool first = true;
    uint16_t guard = 0;                 /* openNextFile 万一不返回空，别把 loop 挂死 */
    if (d && d.isDirectory()) {
        File f = d.openNextFile();
        while (f && guard++ < 256) {
            if (!f.isDirectory()) {
                if (!first) listJson += ',';
                listJson += "{\"n\":\"";
                listJson += neJsonEsc(String(f.name()));
                listJson += "\",\"sz\":";
                listJson += (uint32_t)f.size();
                listJson += "}";
                szSum += (uint32_t)f.size();
                cnt++;
                first = false;
            }
            f = d.openNextFile();
        }
    }

    uint32_t freeB = neFsUsable();
    uint32_t avg = (cnt > 0) ? (szSum / cnt) : NE_AVG_SONG;
    uint32_t est = (avg > 0) ? (freeB / avg) : 0;

    j += "\",\"free\":";  j += freeB;
    j += ",\"fs\":";      j += (uint32_t)FFat.totalBytes();
    j += ",\"est\":";     j += est;
    j += ",\"list\":[";
    j += listJson;
    j += "]}";
    ne_http->sendHeader("Cache-Control", "no-store");
    ne_http->send(200, "application/json", j);
}

/* 播放进度：只回几个变量，不碰 FAT、不拼列表。 */
static void neApiMp3Pos(void)
{
    uint8_t  on  = (nePlay != 0) ? 1 : 0;
    uint32_t tot = on ? neTotal : 0;
    uint32_t pos = on ? neSent  : 0;
    uint32_t dataTot = (on && neTotal > neStartOff) ? (neTotal - neStartOff) : 0;
    uint32_t dataPos = (on && neSent > neStartOff) ? (neSent - neStartOff) : 0;
    uint32_t bps = (uint32_t)neBitrate * 1000UL / 8UL;      /* 每秒字节数 */
    uint32_t dur = (bps && dataTot) ? (dataTot / bps) : 0;
    uint32_t now = (bps) ? (dataPos / bps) : 0;

    String j = "{\"cur\":\"";
    j += on ? neJsonEsc(neName) : String("");
    j += "\",\"tot\":";  j += tot;
    j += ",\"pos\":";    j += pos;
    j += ",\"br\":";     j += neBitrate;
    j += ",\"dur\":";    j += dur;                      /* 总时长（秒），网页画进度条用 */
    j += ",\"sec\":";    j += now;                      /* 当前秒，网页显示时间用 */
    j += ",\"paused\":"; j += nePaused;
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
    if (a == "stop") {
        neMp3Stop();
    } else if (a == "pause") {
        /* 清掉板上 ring，恢复时不会把攒的旧块爆出来；位置留在 neSent。 */
        if (nePlay == 2 && !nePaused) {
            nePaused = 1;
            neLastAct = millis();
            neSendCtl(2);
        }
    } else if (a == "resume") {
        if (nePaused) {
            nePaused = 0;
            neLastAct = millis();
            /* 重新走一遍进入/清环握手：暂停超过 3 秒 STM32 看门狗已退回 MIDI 模式，
               它收到 AUDIO 帧会自动切回来（要花二三十毫秒），提前握手等于提前等它 */
            if (nePlay == 2) neSendCtl(1);
        }
    }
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

/* ---- MP3 上传 ----
   小块先攒进 16KB 缓冲，攒满再整块落盘（正好 4 个 4KB 扇区，顺序写）；
   可用容量只在开始时算一次，Content-Length 就能先判出装不装得下；
   结果写进 neApiMp3Up 的 JSON（ok:0 + err），网页能直接看到失败原因；
   中途失败/中断都会把半截文件删掉。 */
#define NE_UP_BLK 16384U

static File     neUpFile;
static uint8_t  neUpBuf[NE_UP_BLK];   /* 攒块缓冲，攒满 NE_UP_BLK 再落盘 */
static uint32_t neUpBufLen = 0;
static uint32_t neUpT0 = 0;           /* 上传起始时刻，结束时算实测速率 */
static uint32_t neUpWritten = 0;      /* 已落盘字节 */
static uint32_t neUpLimit = 0;        /* 上传开始时算好的可用容量上限 */
static uint8_t  neUpErr = 0;          /* 0 正常 1 装不下 2 写盘失败 3 文件打不开 */
static String   neUpName;

static void neUpFlush(void)
{
    if (!neUpFile || neUpBufLen == 0) return;
    size_t w = neUpFile.write(neUpBuf, neUpBufLen);
    if (w != neUpBufLen && neUpErr == 0) neUpErr = 2;
    neUpBufLen = 0;
}

static void neUpDrop(void)             /* 收尾失败：关文件、删残片 */
{
    if (neUpFile) neUpFile.close();
    if (neUpName.length()) {
        String p = String(NE_MP3_DIR) + "/" + neUpName;
        FFat.remove(p.c_str());
    }
    neUpBufLen = 0;
}

static void neUpHandle(void)
{
    HTTPUpload &up = ne_http->upload();

    if (up.status == UPLOAD_FILE_START) {
        neMp3Stop();                        /* 上传时别放，串口会堵 */
        neUpT0 = millis();
        neUpWritten = 0;
        neUpBufLen = 0;
        neUpErr = 0;
        neUpName = up.filename;
        /* 文件名只留最后一段，不带路径 */
        int cut = neUpName.lastIndexOf('/');
        int cut2 = neUpName.lastIndexOf('\\');
        if (cut2 > cut) cut = cut2;
        if (cut >= 0) neUpName = neUpName.substring(cut + 1);
        if (neUpName.length() == 0) { neUpErr = 3; return; }

        neUpLimit = neFsUsable();
        /* 整个请求体 = 文件 + 二百来字节 multipart 头。Content-Length 对得上就先判装不装得下，
           装不下直接不收，省得白写 10MB 再删 */
        int cl = ne_http->clientContentLength();
        if (cl > 0 && (uint32_t)cl > neUpLimit + 512u) { neUpErr = 1; return; }

        if (!FFat.exists(NE_MP3_DIR)) FFat.mkdir(NE_MP3_DIR);
        String p = String(NE_MP3_DIR) + "/" + neUpName;
        neUpFile = FFat.open(p.c_str(), FILE_WRITE);
        if (!neUpFile) neUpErr = 3;
    } else if (up.status == UPLOAD_FILE_WRITE) {
        if (neUpErr) return;                /* 已经判死刑了，后面的块直接丢 */
        uint32_t n = up.currentSize;
        if (neUpWritten + neUpBufLen + n > neUpLimit) { neUpErr = 1; return; }
        const uint8_t *src = up.buf;
        while (n > 0) {
            uint32_t room = NE_UP_BLK - neUpBufLen;
            uint32_t take = (n < room) ? n : room;
            memcpy(neUpBuf + neUpBufLen, src, take);
            neUpBufLen += take;
            src += take;
            n   -= take;
            if (neUpBufLen == NE_UP_BLK) {
                neUpFlush();
                neUpWritten += NE_UP_BLK;
                if (neUpErr) return;
            }
        }
    } else if (up.status == UPLOAD_FILE_END) {
        if (neUpErr == 0) {
            uint32_t rest = neUpBufLen;
            neUpFlush();
            neUpWritten += rest;
        }
        if (neUpFile) neUpFile.close();
        if (neUpErr) {
            neUpDrop();
            Log.printf("[UP] 失败(%u) 已删除《%s》\n", (unsigned)neUpErr, neUpName.c_str());
            return;
        }
        uint32_t ms = millis() - neUpT0;
        if (ms == 0) ms = 1;
        /* 实测速率：判断上传慢到底卡在 FAT 写入还是 WiFi */
        Log.printf("[UP] mp3 %u B / %u ms = %u KB/s\n",
                      (unsigned)neUpWritten, (unsigned)ms,
                      (unsigned)((neUpWritten / 1024u) * 1000u / ms));
    } else if (up.status == UPLOAD_FILE_ABORTED) {
        /* 手机取消/断线时只会走这里，不会走 END。
           漏掉这一支的话文件句柄一直挂着、半截文件还会留在盘里。 */
        neUpDrop();
        Log.printf("[UP] 中断，已删除残片《%s》\n", neUpName.c_str());
    }
}

static void neApiMp3Up(void)
{
    String j = "{\"ok\":";
    if (neUpErr == 0) {
        j += "1,\"sz\":"; j += neUpWritten;
    } else {
        j += "0,\"err\":\"";
        j += (neUpErr == 1) ? "nospace" : ((neUpErr == 3) ? "open" : "io");
        j += "\"";
    }
    j += "}";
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

    if (!FFat.exists(NE_MP3_DIR)) FFat.mkdir(NE_MP3_DIR);

    ne_http->on("/api/mp3list",  HTTP_GET,  neApiMp3List);
    ne_http->on("/api/mp3pos",   HTTP_GET,  neApiMp3Pos);
    ne_http->on("/api/mp3seek",  HTTP_GET,  neApiMp3Seek);
    ne_http->on("/api/mp3play",  HTTP_POST, neApiMp3Play);
    ne_http->on("/api/mp3ctl",   HTTP_POST, neApiMp3Ctl);
    ne_http->on("/api/mp3del",   HTTP_POST, neApiMp3Del);
    ne_http->on("/api/mp3file",  HTTP_GET,  neApiMp3File);
    ne_http->on("/api/mp3up",    HTTP_POST, neApiMp3Up, neUpHandle);
}

/* 每 3 秒报一次实际供给速率（诊断用）：
   128kbps 的歌要 16KB/s，320kbps 要 40KB/s。
   长期低于标称码率就是供给不足；流动模式 cred/pace 标明走的是额度还是开环节拍。 */
static void neMp3Stat(void)
{
    static uint32_t statTs = 0, statSent = 0;
    uint32_t now = millis();
    if ((uint32_t)(now - statTs) < 3000) return;

    uint32_t dt = now - statTs;
    uint32_t d  = (neSent >= statSent) ? (neSent - statSent) : 0;
    statTs   = now;
    statSent = neSent;

    /* 日志走 Log 镜像（USB CDC + CH343），原生 USB 没插也能从 CH343 看到 */
    if (nePlay == 0) return;
    Log.printf("[MP3] %lu B/s br=%uk %s %lu/%lu\n",
                  (unsigned long)((uint32_t)((uint64_t)d * 1000ULL / dt)),
                  (unsigned)neBitrate,
                  neCredit ? "cred" : "pace",
                  (unsigned long)neSent, (unsigned long)neTotal);
}

static void neLoop(void)
{
    neMp3Loop();
    neMp3Stat();
}

#endif