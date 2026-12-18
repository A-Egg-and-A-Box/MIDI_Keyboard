/**
 * ============================================================================
 *  midi_player.h —— ESP32 侧的曲库与播放器
 * ============================================================================
 *
 *  为什么搬到 ESP32 来：
 *    "录制/回放"原来是 STM32 自己做的：20ms 定时器记下每个音符，存进
 *    0x08009000 之后那块 6KB Flash，回放时按 tick 吐出来。占掉 24KB Flash
 *    + 6KB RAM，换来的是一首只在板子上存在、换曲子要重录的"录音"。
 *    而这块 ESP32-S3-N16R8 有 16MB Flash + 8MB PSRAM，自定义分区给 FAT
 *    留了 13.3MB（与 MP3 共用）—— 放几百首 MIDI 绰绰有余。
 *
 *  分工：
 *    ESP32 ：存曲库 / 解析 .mid / 按毫秒调度 → 发 NOTE 帧
 *    STM32 ：收到 NOTE 就发声，不再关心"这是谁放的"
 *
 *  ---------------------------------------------------------------------------
 *  数据流：
 *
 *    手机 ──POST /api/upload──► /midi/xxx.mid       （存进 FAT 分区）
 *    手机 ──GET  /api/list   ──► JSON 文件清单
 *    手机 ──POST /api/play?n= ──► 解析成事件数组，开始调度
 *    playerPump() ──UART──► STM32：NOTE / CH_PROG / PLAYER 帧
 *    playerPump() ──WS TEXT──► 手机：{"pl":{...}} 进度
 *
 *  ---------------------------------------------------------------------------
 *  为什么播放调度放在 loop() 里、不单开 FreeRTOS 任务：
 *    "播放器"和"网页转发帧"两条路都要往 Serial1 写。分两个任务就得加锁，
 *    锁一争还可能把一个帧写断。放在同一个 loop 里天然串行，
 *    代价是 1~3ms 的调度误差 —— 听感上完全听不出来。
 * ============================================================================
 */
#ifndef MIDI_PLAYER_H
#define MIDI_PLAYER_H

#include <Arduino.h>
#include <FFat.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <esp_heap_caps.h>

#define PL_DIR        "/midi"
#define PL_MAX_EVT    30000          /* 事件上限：30k × 12B ≈ 360KB，PSRAM 随便放 */
#define PL_MAX_FILE   (512 * 1024)   /* 单个 .mid 上限 512KB */
#define PL_NAME_MAX   48

/* 一条待播放的事件，12 字节 */
struct PlEvt {
    uint32_t t;      /* 从曲子开头算起的毫秒 */
    uint8_t  a;      /* 音高 / 音色号 */
    uint8_t  b;      /* 力度 */
    uint8_t  ch;     /* 目标通道（VS1053 的 1~15） */
    uint8_t  k;      /* 0=NoteOff  1=NoteOn  2=ProgramChange  3=PitchBend(a=LSB,b=MSB) */
};

/* 由 .ino 提供：按 STM32 的协议组一帧写进串口 */
void plSendFrame(uint8_t type, const uint8_t *p, uint8_t n);

/* ---------------------------------------------------------------------------
 *  全局状态
 * ------------------------------------------------------------------------- */
static PlEvt   *gEvt      = nullptr;
static uint32_t gEvtCount = 0;
static uint32_t gEvtCap   = 0;
static uint32_t gTotalMs  = 0;
static char     gSongName[PL_NAME_MAX] = "";

static bool     gPlaying   = false;
static bool     gPaused    = false;
static uint32_t gIdx       = 0;
static uint32_t gTick0     = 0;         /* 已播毫秒 = millis() - gTick0 */
static uint32_t gPausedPos = 0;         /* 暂停时冻结在哪个毫秒 */
static uint32_t gReportTs  = 0;
static uint8_t  gLastPct   = 0xFF;

/* 正在响的音（128 个半音各一个计数）。网页靠它点亮对应琴键。
   用计数而不是布尔，因为同一音高可能重叠触发（旋律轨 + 伴奏轨）。 */
static uint8_t  gAct[128];
static uint8_t  gActDirty  = 0;
static uint32_t gActTs     = 0;

static WebServer        *pl_http = nullptr;
static WebSocketsServer *pl_ws   = nullptr;
static bool              pl_fsok = false;

/* ---------------------------------------------------------------------------
 *  小工具
 * ------------------------------------------------------------------------- */
static uint32_t plRd32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint16_t plRd16(const uint8_t *p)
{
    return (uint16_t)((p[0] << 8) | p[1]);
}

/* 事件数组扩容：优先 PSRAM，没有就退回内部堆 */
static bool plReserve(uint32_t need)
{
    if (need <= gEvtCap) return true;

    uint32_t cap = gEvtCap ? gEvtCap : 2048;
    while (cap < need) cap *= 2;
    if (cap > PL_MAX_EVT) cap = PL_MAX_EVT;
    if (cap < need) return false;

    size_t bytes = (size_t)cap * sizeof(PlEvt);
    PlEvt *p = (PlEvt *)heap_caps_realloc(gEvt, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p) p = (PlEvt *)heap_caps_realloc(gEvt, bytes, MALLOC_CAP_8BIT);
    if (!p) return false;

    gEvt = p;
    gEvtCap = cap;
    return true;
}

/* ---------------------------------------------------------------------------
 *  Tempo 表：tick → 毫秒要按当时的速度换算，
 *  中途变速的文件（渐慢、渐快）也能对上拍
 * ------------------------------------------------------------------------- */
#define PL_MAX_TEMPO 128

struct PlTempo { uint32_t tick; uint32_t us; };

static PlTempo  gTempo[PL_MAX_TEMPO];
static int      gTempoN = 0;
static uint16_t gPPQ    = 480;

/* 按 tick 插入排序，表很小，几十项撑死 */
static void plTempoAdd(uint32_t tick, uint32_t us)
{
    if (gTempoN >= PL_MAX_TEMPO) return;

    int i = gTempoN;
    while (i > 1 && gTempo[i - 1].tick > tick) {
        gTempo[i] = gTempo[i - 1];
        i--;
    }
    gTempo[i].tick = tick;
    gTempo[i].us   = us;
    gTempoN++;
}

static uint32_t plTickToMs(uint32_t tick)
{
    double   ms   = 0.0;
    uint32_t prev = 0;
    uint32_t us   = 500000;

    for (int i = 0; i < gTempoN; i++) {
        if (gTempo[i].tick > tick) break;
        ms   += (double)(gTempo[i].tick - prev) * (double)us / (1000.0 * gPPQ);
        prev  = gTempo[i].tick;
        us    = gTempo[i].us;
    }
    ms += (double)(tick - prev) * (double)us / (1000.0 * gPPQ);
    if (ms < 0) ms = 0;
    return (uint32_t)(ms + 0.5);
}

/* ---------------------------------------------------------------------------
 *  扫一遍所有轨，先把 tempo 事件收集齐。
 *  不先扫的话，多轨文件里"第 2 轨的事件"会拿第 1 轨末尾的速度去算，整首跑偏。
 * ------------------------------------------------------------------------- */
static void plScanTempo(const uint8_t *d, size_t n, uint16_t ntrk)
{
    uint32_t hlen = plRd32(d + 4);
    size_t   p    = 8 + hlen;

    for (uint16_t tr = 0; tr < ntrk && p + 8 <= n; tr++) {
        if (memcmp(d + p, "MTrk", 4) != 0) break;

        uint32_t tlen = plRd32(d + p + 4);
        size_t   q    = p + 8;
        size_t   qe   = p + 8 + tlen;
        if (qe > n) qe = n;

        uint32_t tick = 0;
        uint8_t  rs   = 0;

        while (q < qe) {
            uint32_t delta = 0;
            uint8_t  b2;
            do {
                if (q >= qe) { delta = 0xFFFFFFFF; break; }
                b2 = d[q++];
                delta = (delta << 7) | (uint8_t)(b2 & 0x7F);
            } while (b2 & 0x80);
            if (delta == 0xFFFFFFFF) break;
            tick += delta;

            if (q >= qe) break;

            uint8_t st = d[q];
            if (st & 0x80) q++; else st = rs;

            if (st == 0xFF) {
                if (q >= qe) break;
                uint8_t  mt  = d[q++];
                uint32_t len = 0;
                do {
                    if (q >= qe) break;
                    b2 = d[q++];
                    len = (len << 7) | (uint8_t)(b2 & 0x7F);
                } while (b2 & 0x80);

                if (mt == 0x51 && len == 3 && q + 3 <= qe) {
                    uint32_t us = ((uint32_t)d[q] << 16) | ((uint32_t)d[q + 1] << 8) | d[q + 2];
                    if (us > 0) plTempoAdd(tick, us);
                }
                q += len;
                if (mt == 0x2F) break;               /* End of Track */
            } else if (st == 0xF0 || st == 0xF7) {
                uint32_t len = 0;
                do {
                    if (q >= qe) break;
                    b2 = d[q++];
                    len = (len << 7) | (uint8_t)(b2 & 0x7F);
                } while (b2 & 0x80);
                q += len;
            } else {
                rs = st;
                uint8_t hi = st & 0xF0;
                q += (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
            }
        }

        p = p + 8 + tlen;
    }
}

/* ---------------------------------------------------------------------------
 *  第二遍：生成事件
 *  只认 NoteOn / NoteOff / ProgramChange，其余（控制器、弯音、歌词）
 *  一律跳过 —— VS1053 是 GM 合成器，这些它本来也表现不出来多少。
 * ------------------------------------------------------------------------- */
static bool plBuildEvents(const uint8_t *d, size_t n, uint16_t ntrk)
{
    uint32_t hlen = plRd32(d + 4);
    size_t   p    = 8 + hlen;

    for (uint16_t tr = 0; tr < ntrk && p + 8 <= n; tr++) {
        if (memcmp(d + p, "MTrk", 4) != 0) break;

        uint32_t tlen = plRd32(d + p + 4);
        size_t   q    = p + 8;
        size_t   qe   = p + 8 + tlen;
        if (qe > n) qe = n;

        uint32_t tick = 0;
        uint8_t  rs   = 0;

        while (q < qe) {
            uint32_t delta = 0;
            uint8_t  b2;
            do {
                if (q >= qe) { delta = 0xFFFFFFFF; break; }
                b2 = d[q++];
                delta = (delta << 7) | (uint8_t)(b2 & 0x7F);
            } while (b2 & 0x80);
            if (delta == 0xFFFFFFFF) break;
            tick += delta;

            if (q >= qe) break;

            uint8_t st = d[q];
            if (st & 0x80) q++; else st = rs;

            if (st == 0xFF) {
                if (q >= qe) break;
                uint8_t  mt  = d[q++];
                uint32_t len = 0;
                do {
                    if (q >= qe) break;
                    b2 = d[q++];
                    len = (len << 7) | (uint8_t)(b2 & 0x7F);
                } while (b2 & 0x80);
                q += len;
                if (mt == 0x2F) break;
                continue;
            }

            if (st == 0xF0 || st == 0xF7) {
                uint32_t len = 0;
                do {
                    if (q >= qe) break;
                    b2 = d[q++];
                    len = (len << 7) | (uint8_t)(b2 & 0x7F);
                } while (b2 & 0x80);
                q += len;
                continue;
            }

            rs = st;

            uint8_t hi    = st & 0xF0;
            uint8_t mch   = st & 0x0F;
            /* 通道 0 留给手上那 15 个键；MIDI 的通道 9 是鼓，映射后还得是 9 */
            uint8_t vch   = (mch == 0) ? 15 : mch;
            uint8_t nbyte = (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
            uint8_t d1 = 0, d2 = 0;

            if (q + nbyte > qe) break;
            d1 = d[q++];
            if (nbyte == 2) d2 = d[q++];

            if (hi == 0x90 && d2 > 0) {
                if (!plReserve(gEvtCount + 1)) return false;
                PlEvt &e = gEvt[gEvtCount++];
                e.t = plTickToMs(tick); e.a = d1 & 0x7F; e.b = d2 & 0x7F; e.ch = vch; e.k = 1;
            } else if (hi == 0x90 || hi == 0x80) {
                /* 力度 0 的 NoteOn 等价于 NoteOff，和 0x8n 一起处理 */
                if (!plReserve(gEvtCount + 1)) return false;
                PlEvt &e = gEvt[gEvtCount++];
                e.t = plTickToMs(tick); e.a = d1 & 0x7F; e.b = 0; e.ch = vch; e.k = 0;
            } else if (hi == 0xC0) {
                if (!plReserve(gEvtCount + 1)) return false;
                PlEvt &e = gEvt[gEvtCount++];
                e.t = plTickToMs(tick); e.a = d1 & 0x7F; e.b = 0; e.ch = vch; e.k = 2;
            } else if (hi == 0xE0) {
                /* 弯音（Pitch Bend）：以前直接丢掉，带滑音/揉弦的曲子会听出"走音"。
                   现在原样透传给 STM32，由 VS1053_MIDI_Raw 发出去；a=低7位 b=高7位。 */
                if (!plReserve(gEvtCount + 1)) return false;
                PlEvt &e = gEvt[gEvtCount++];
                e.t = plTickToMs(tick); e.a = d1 & 0x7F; e.b = d2 & 0x7F; e.ch = vch; e.k = 3;
            }
        }

        p = p + 8 + tlen;
    }
    return true;
}

static int plCmpEvt(const void *a, const void *b)
{
    const PlEvt *x = (const PlEvt *)a;
    const PlEvt *y = (const PlEvt *)b;
    if (x->t < y->t) return -1;
    if (x->t > y->t) return 1;
    return 0;
}

/* 读文件 → 解析 → 排序成一条时间轴 */
static bool plLoadFile(const char *path)
{
    gEvtCount = 0;
    gTempoN   = 0;
    gTempo[0].tick = 0;
    gTempo[0].us   = 500000;          /* MIDI 默认 120 BPM */
    gTempoN = 1;
    gTotalMs = 0;

    File f = FFat.open(path, FILE_READ);
    if (!f) return false;

    size_t sz = f.size();
    if (sz < 14 || sz > PL_MAX_FILE) { f.close(); return false; }

    uint8_t *buf = (uint8_t *)heap_caps_malloc(sz, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) buf = (uint8_t *)heap_caps_malloc(sz, MALLOC_CAP_8BIT);
    if (!buf) { f.close(); return false; }

    size_t got = f.read(buf, sz);
    f.close();
    if (got != sz) { heap_caps_free(buf); return false; }

    bool ok = false;

    do {
        if (memcmp(buf, "MThd", 4) != 0) break;

        uint32_t hlen = plRd32(buf + 4);
        if (hlen < 6 || 8 + hlen > sz) break;

        uint16_t ntrk = plRd16(buf + 10);
        uint16_t div  = plRd16(buf + 12);

        if (div & 0x8000) break;                 /* SMPTE 时间基准，极少见，不支持 */
        if (ntrk == 0 || ntrk > 64) break;

        gPPQ = div;
        if (gPPQ == 0) break;

        plScanTempo(buf, sz, ntrk);
        if (!plBuildEvents(buf, sz, ntrk)) break;
        if (gEvtCount == 0) break;

        qsort(gEvt, gEvtCount, sizeof(PlEvt), plCmpEvt);
        gTotalMs = gEvt[gEvtCount - 1].t;
        ok = true;
    } while (0);

    heap_caps_free(buf);

    if (!ok) {
        gEvtCount = 0;
        gTotalMs  = 0;
    }
    return ok;
}

/* ---------------------------------------------------------------------------
 *  状态上报：一条给 STM32（让 OLED 能显示"PLAY xx%"），一条给网页
 * ------------------------------------------------------------------------- */
static uint32_t plPos(void)
{
    if (!gPlaying) return 0;
    return gPaused ? gPausedPos : (uint32_t)(millis() - gTick0);
}

static void plPushJson(void)
{
    if (!pl_ws || pl_ws->connectedClients() == 0) return;

    uint32_t pos = plPos();
    if (pos > gTotalMs) pos = gTotalMs;
    uint8_t pct = (gTotalMs > 0) ? (uint8_t)((uint64_t)pos * 100 / gTotalMs) : 0;
    if (pct > 100) pct = 100;

    String j = "{\"pl\":{\"s\":";
    j += gPlaying ? (gPaused ? 2 : 1) : 0;
    j += ",\"p\":";
    j += pct;
    j += ",\"ms\":";
    j += pos;
    j += ",\"tot\":";
    j += gTotalMs;
    j += ",\"n\":\"";
    j += gSongName;
    j += "\"}}";

    pl_ws->broadcastTXT(j);
}

/* 只推"正在响哪些音"，不和进度混在一起——高亮要跟手，50ms 一次；
   进度条 500ms 一次就够，两者分开省带宽。 */
static void plPushNotes(void)
{
    if (!pl_ws || pl_ws->connectedClients() == 0) return;

    String j = "{\"act\":[";
    bool first = true;
    for (int i = 0; i < 128; i++) {
        if (!gAct[i]) continue;
        if (!first) j += ',';
        j += i;
        first = false;
    }
    j += "]}";
    pl_ws->broadcastTXT(j);
}

static void plReport(bool force)
{
    uint32_t pos = plPos();
    if (pos > gTotalMs) pos = gTotalMs;

    uint8_t state = gPlaying ? (gPaused ? 2 : 1) : 0;
    uint8_t pct   = (gTotalMs > 0) ? (uint8_t)((uint64_t)pos * 100 / gTotalMs) : 0;
    if (pct > 100) pct = 100;

    if (!force && pct == gLastPct) return;      /* 百分比没变就不刷，省串口 */
    gLastPct = pct;

    uint8_t pay[2] = { state, pct };
    plSendFrame(0x0A, pay, 2);                  /* PLAYER 帧 */
}

static void plSendPanic(void)
{
    plSendFrame(0x0E, nullptr, 0);
}

static void plStop(void)
{
    bool was = gPlaying;

    gPlaying   = false;
    gPaused    = false;
    gIdx       = 0;
    gPausedPos = 0;
    gLastPct   = 0xFF;

    if (was || gEvtCount > 0) plSendPanic();

    /* 停曲时把高亮全部熄掉（有些 .mid 结尾有没配对 NoteOff 的音） */
    memset(gAct, 0, sizeof(gAct));
    plPushNotes();

    plReport(true);
    plPushJson();
}

/* ---------------------------------------------------------------------------
 *  调度：loop() 里每圈调一次
 * ------------------------------------------------------------------------- */
static void playerPump(void)
{
    if (!gPlaying || gPaused) {
        /* 停了也要定期把"已停止"推给网页，防止那边节奏条一直卡在中间 */
        if (!gPlaying && (uint32_t)(millis() - gReportTs) >= 2000) {
            gReportTs = millis();
            plPushJson();
        }
        return;
    }

    uint32_t now = millis() - gTick0;

    /* 单次 loop 最多处理 64 个事件。
       如果某次时钟跳变（暂停恢复、seek、或者上一圈被写 FAT 拖了几百毫秒），
       now 会一下子越过一大段，不设上限就会在这里连发几千帧，
       每帧一次 Serial1.write，直接把 loop 卡住，HTTP 请求全部超时。 */
    uint8_t budget = 64;
    while (gIdx < gEvtCount && gEvt[gIdx].t <= now && budget--) {
        const PlEvt &e = gEvt[gIdx++];

        if (e.k == 2) {
            uint8_t p[2] = { e.ch, e.a };
            plSendFrame(0x0D, p, 2);            /* CH_PROG：换通道音色 */
        } else if (e.k == 3) {
            uint8_t p[3] = { (uint8_t)(0xE0 | (e.ch & 0x0F)), e.a, e.b };
            plSendFrame(0x01, p, 3);            /* MIDI_RAW：弯音 0xE0|ch LSB MSB */
        } else {
            /* 力度整体抬 35%，并给个 45 的下限。
               扒谱出来的 .mid 力度几乎都堆在 40~90（实测《遇见》858 个音里
               422 个在 40~69），VS1053 的 MIDI 合成按力度线性缩放，
               听起来就只有"能听见"的程度。抬完以后强弱层次还在，
               但整体响度接近手弹。127 封顶，不会削顶失真。 */
            uint8_t vv = e.b;
            if (e.k && vv) {
                uint16_t g = (uint16_t)vv * 135 / 100;
                if (g < 45) g = 45;
                vv = (g > 127) ? 127 : (uint8_t)g;
            }

            /* 维护"正在响的音"，供网页高亮。NoteOn 的力度 0 已在解析阶段
               转成 NoteOff，所以这里 e.k 就代表真正的开/关。 */
            if (e.k) {
                if (gAct[e.a] < 200) gAct[e.a]++;
            } else {
                if (gAct[e.a]) gAct[e.a]--;
            }
            gActDirty = 1;

            uint8_t p[4] = { e.ch, e.a, vv, (uint8_t)(e.k ? 1 : 0) };
            plSendFrame(0x02, p, 4);            /* NOTE：发声 */
        }
    }

    /* 高亮最多 50ms 推一次，攒够变化再发，避免一个和弦几十次广播 */
    if (gActDirty && (uint32_t)(millis() - gActTs) >= 50) {
        gActDirty = 0;
        gActTs = millis();
        plPushNotes();
    }

    /* 最后一个事件是"最后一个音开始"，尾部还有余音，多等 1.5 秒再收 */
    if (gIdx >= gEvtCount && now > gTotalMs + 1500) {
        plStop();
        return;
    }

    if ((uint32_t)(millis() - gReportTs) >= 500) {
        gReportTs = millis();
        plReport(false);
        plPushJson();
    }
}

/* ---------------------------------------------------------------------------
 *  HTTP API
 * ------------------------------------------------------------------------- */
static String plJsonEscape(const String &s)
{
    String o;
    for (size_t i = 0; i < s.length(); i++) {
        char c = s[i];
        if (c == '"' || c == '\\') o += '\\';
        o += c;
    }
    return o;
}

/* 文件名只留安全字符：中文（UTF-8 高位）保留，路径分隔符和引号一律丢掉 */
static void plSafeName(char *dst, const char *src, size_t cap)
{
    size_t j = 0;
    for (size_t i = 0; src[i] && j + 1 < cap; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c < 0x20) continue;
        if (c == '/' || c == '\\' || c == '"' || c == ':' || c == '*' ||
            c == '?' || c == '<' || c == '>' || c == '|') continue;
        dst[j++] = (char)c;
    }
    dst[j] = 0;

    if (j == 0) {
        strncpy(dst, "song.mid", cap - 1);
        dst[cap - 1] = 0;
    }
}

static void plApiList(void)
{
    String j = "{\"ok\":1,\"fs\":";
    j += pl_fsok ? "1" : "0";
    j += ",\"free\":";
    j += String((uint32_t)(FFat.totalBytes() - FFat.usedBytes()));
    j += ",\"total\":";
    j += String((uint32_t)FFat.totalBytes());
    j += ",\"playing\":";
    j += gPlaying ? "1" : "0";
    j += ",\"paused\":";
    j += gPaused ? "1" : "0";
    j += ",\"cur\":\"";
    j += plJsonEscape(gSongName);
    j += "\",\"files\":[";

    File dir = FFat.open(PL_DIR);
    bool first = true;

    if (dir && dir.isDirectory()) {
        File f = dir.openNextFile();
        while (f) {
            if (!f.isDirectory()) {
                String nm = f.name();
                int slash = nm.lastIndexOf('/');
                if (slash >= 0) nm = nm.substring(slash + 1);

                if (!first) j += ",";
                first = false;
                j += "{\"n\":\"";
                j += plJsonEscape(nm);
                j += "\",\"s\":";
                j += String((uint32_t)f.size());
                j += "}";
            }
            f.close();
            f = dir.openNextFile();
        }
        dir.close();
    }

    j += "]}";
    pl_http->sendHeader("Cache-Control", "no-store");
    pl_http->send(200, "application/json", j);
}

static void plApiPlay(void)
{
    String nm = pl_http->arg("n");
    if (nm.length() == 0) {
        pl_http->send(400, "application/json", "{\"ok\":0,\"e\":\"no name\"}");
        return;
    }

    char safe[PL_NAME_MAX];
    plSafeName(safe, nm.c_str(), sizeof(safe));

    String path = String(PL_DIR) + "/" + safe;

    gPlaying = false;                     /* 先停，别让旧曲子继续吐音符 */
    gPaused  = false;
    plSendPanic();

    if (!plLoadFile(path.c_str())) {
        gSongName[0] = 0;
        plReport(true);
        pl_http->send(200, "application/json", "{\"ok\":0,\"e\":\"解析失败（不是标准 MIDI？）\"}");
        return;
    }

    strncpy(gSongName, safe, sizeof(gSongName) - 1);
    gSongName[sizeof(gSongName) - 1] = 0;

    gIdx       = 0;
    gPausedPos = 0;
    gTick0     = millis();
    gPlaying   = true;
    gPaused    = false;
    gLastPct   = 0xFF;
    gReportTs  = millis();
    plReport(true);

    String j = "{\"ok\":1,\"n\":\"";
    j += plJsonEscape(gSongName);
    j += "\",\"evt\":";
    j += String(gEvtCount);
    j += ",\"ms\":";
    j += String(gTotalMs);
    j += "}";
    pl_http->send(200, "application/json", j);
}

static void plApiCtl(void)
{
    String act = pl_http->arg("a");

    if (act == "stop") {
        plStop();
    } else if (act == "pause") {
        if (gPlaying && !gPaused) {
            gPausedPos = millis() - gTick0;
            gPaused    = true;
            /* 暂停必须掐音：VS1053 的 NoteOn 会一直响到 NoteOff，
               不发 All Notes Off 的话按了暂停整首曲子还在嗡。
               恢复后从暂停点继续，之前那几个音的 NoteOff 会照常发出去。 */
            plSendPanic();
            memset(gAct, 0, sizeof(gAct));
            plPushNotes();
            plReport(true);
            plPushJson();
        }
    } else if (act == "resume") {
        if (gPlaying && gPaused) {
            gTick0  = millis() - gPausedPos;
            gPaused = false;
            plReport(true);
            plPushJson();
        }
    }

    pl_http->sendHeader("Cache-Control", "no-store");
    pl_http->send(200, "application/json", "{\"ok\":1}");
}

static void plApiDel(void)
{
    String nm = pl_http->arg("n");

    char safe[PL_NAME_MAX];
    plSafeName(safe, nm.c_str(), sizeof(safe));

    if (gPlaying && strcmp(safe, gSongName) == 0) plStop();

    String path = String(PL_DIR) + "/" + safe;
    bool ok = FFat.remove(path.c_str());

    pl_http->send(200, "application/json", ok ? "{\"ok\":1}" : "{\"ok\":0}");
}

/* ---------------------------------------------------------------------------
 *  上传：multipart/form-data 分块进来，边收边写 FAT，不占 RAM
 * ------------------------------------------------------------------------- */
static File  gUpFile;
static bool  gUpOK = false;
static char  gUpName[PL_NAME_MAX];
static uint32_t gUpT0 = 0;      /* 上传起始时刻，结束时算实测速率 */

static void plUpload(void)
{
    HTTPUpload &up = pl_http->upload();

    if (up.status == UPLOAD_FILE_START) {
        gUpOK = false;
        gUpT0 = millis();

        /* 上传期间 loop 被 HTTP 占住，playerPump 不跑，
           在放的曲子会攒一堆过期事件、结束后一次性爆出来。先把播放停掉。 */
        if (gPlaying) plStop();

        plSafeName(gUpName, up.filename.c_str(), sizeof(gUpName));

        String low = String(gUpName);
        low.toLowerCase();
        if (!low.endsWith(".mid") && !low.endsWith(".midi")) {
            strncat(gUpName, ".mid", sizeof(gUpName) - strlen(gUpName) - 1);
        }

        if (!pl_fsok) {
            Log.println("[UP] 文件系统没挂上，拒收");
            return;
        }

        FFat.mkdir(PL_DIR);

        String path = String(PL_DIR) + "/" + gUpName;
        gUpFile = FFat.open(path.c_str(), FILE_WRITE);
        gUpOK   = (bool)gUpFile;
        Log.printf("[UP] %s (%u B) -> %s\n", gUpName, (unsigned)up.totalSize, gUpOK ? "ok" : "fail");

    } else if (up.status == UPLOAD_FILE_WRITE) {
        if (gUpOK && gUpFile) {
            if (gUpFile.write(up.buf, up.currentSize) != up.currentSize) gUpOK = false;
        }
    } else if (up.status == UPLOAD_FILE_END) {
        if (gUpFile) gUpFile.close();
        uint32_t ms = millis() - gUpT0;
        if (ms == 0) ms = 1;
        Log.printf("[UP] mid %u B / %u ms = %u KB/s\n",
                      (unsigned)up.totalSize, (unsigned)ms,
                      (unsigned)((up.totalSize / 1024u) * 1000u / ms));
        Log.printf("[UP] 完成，%u 字节\n", (unsigned)up.totalSize);
    } else if (up.status == UPLOAD_FILE_ABORTED) {
        if (gUpFile) gUpFile.close();
        String path = String(PL_DIR) + "/" + gUpName;
        FFat.remove(path.c_str());
        gUpOK = false;
    }
}

static void plUploadDone(void)
{
    String j = String("{\"ok\":") + (gUpOK ? "1" : "0") +
               ",\"n\":\"" + plJsonEscape(gUpName) + "\"}";
    pl_http->send(200, "application/json", j);
}

/* ---------------------------------------------------------------------------
 *  初始化：挂 FAT、注册路由
 * ------------------------------------------------------------------------- */
static void plBegin(WebServer *h, WebSocketsServer *w)
{
    pl_http = h;
    pl_ws   = w;

    pl_fsok = FFat.begin(true);          /* true = 挂不上就格式化，第一次用必然要走这一步 */
    if (pl_fsok) {
        FFat.mkdir(PL_DIR);
        Log.printf("[FS] 曲库就绪：总 %u B，可用 %u B\n",
                      (unsigned)FFat.totalBytes(),
                      (unsigned)(FFat.totalBytes() - FFat.usedBytes()));
    } else {
        Log.println("[FS] FAT 分区挂载失败 —— 检查分区方案是不是 Custom（工程自带 partitions.csv）");
    }

    pl_http->on("/api/list",    HTTP_GET,  plApiList);
    pl_http->on("/api/play",    HTTP_POST, plApiPlay);
    pl_http->on("/api/ctl",     HTTP_POST, plApiCtl);
    pl_http->on("/api/del",     HTTP_POST, plApiDel);
    pl_http->on("/api/upload",  HTTP_POST, plUploadDone, plUpload);
}

#endif /* MIDI_PLAYER_H */
