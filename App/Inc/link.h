#ifndef INC_LINK_H_
#define INC_LINK_H_

#include "main.h"
#include <stdint.h>

/* ============================================================================
 * link.h —— STM32 与 ESP32 之间的串口通信协议（自己定的一套轻量二进制帧）
 *
 * 一帧长这样：
 *   +------+------+-----+------+-----+-----+------------------+-------+
 *   | 0xA5 | 0x5A | VER | TYPE | SEQ | LEN |   PAYLOAD[LEN]   | CRC8  |
 *   +------+------+-----+------+-----+-----+------------------+-------+
 *    帧头1  帧头2   版本   类型   序号   长度   载荷(0~16字节)   校验
 *
 *   帧头  : 固定 A5 5A，用来在收到乱码时重新对齐
 *   VER   : 协议版本，当前 0x01
 *   TYPE  : 报文类型，见下面的 LINK_T_xxx
 *   SEQ   : 发送序号，0~255 循环。上位机可以拿它发现丢帧（可选，不影响功能）
 *   LEN   : PAYLOAD 的字节数，最大 LINK_MAX_PAYLOAD
 *   CRC8  : 从 VER 一直算到 PAYLOAD 最后一个字节，多项式 0x07、初值 0x00
 *
 * 为什么这么设计：
 *   1. 二进制而不是 JSON —— F103 只有 20KB RAM，解析 JSON 要额外的库和缓冲区。
 *      JSON 全部交给 ESP32 去做。
 *   2. 带帧头 + 长度 + CRC —— 串口是裸线，插拔、上电、ESP32 复位都会吐垃圾。
 *   3. 载荷上限压到 255 字节 —— 参数快照仅 10 字节，大载荷只用于 MP3 码流分块。
 *
 * 传输速率：921600 8N1（MP3 码流共用同一条链路）。
 *          3 字节的 NoteOn 只占约 0.04ms，弹奏与曲库播放都有充足余量。
 *
 * --- 这一版跟前一版的差别（录制功能删了，曲库交给 ESP32） ---
 *   删掉：0x06 TRANSPORT（录放控制）、0x08 KEY_EVENT（模拟按 K1~K5）
 *         —— 没有录制、没有菜单，这两个没意义了
 *   收窄：0x05 STATE 从 6 字节变 1 字节（只剩工作模式）
 *         0x09 UI_STATE 从 6 字节变 4 字节（录制进度那两字节去掉）
 *   新增：0x0A PLAYER   ESP32 告诉 STM32"现在在放哪首、到百分之几"
 *         0x0D CH_PROG  给某个 MIDI 通道换音色（还原 .mid 里的 Program Change）
 *         0x0E PANIC    所有通道 All Notes Off（停止播放时清场）
 * ========================================================================== */

#define LINK_SOF1            0xA5
#define LINK_SOF2            0x5A
#define LINK_VER             0x01
#define LINK_MAX_PAYLOAD     255

/* USART3 的 DMA 环形接收缓冲长度。
   921600 下一字节 1.1us。ESP32 放 MP3 时会连着推 3 块（滑动窗口），
   3 × 247 = 741 字节，加上 STM32 喂 VS1053 期间的到达量，
   1024 只剩 0.3ms 余量，太薄。2048 能给到 2.2ms，才扛得住。 */
#define LINK_RX_BUF          2048

/* ---------------- 报文类型（TYPE） ---------------- */
#define LINK_T_MIDI_RAW      0x01   /* 直接透传原始 MIDI 消息：CMD, D1, D2              */
#define LINK_T_NOTE          0x02   /* 语义化音符：CH, NOTE, VEL, ON(1/0)               */
#define LINK_T_PARAM_SET     0x03   /* 改一个参数：ID, VALUE（各 1 字节，值域 0~127）     */
#define LINK_T_PARAM_RPT     0x04   /* STM32 上报全部参数快照，9 字节                    */
#define LINK_T_STATE         0x05   /* STM32 上报状态：MODE（恒为 0x21）                 */
#define LINK_T_KEY_NOTE      0x07   /* 网页按"键盘第几格"发声：IDX(0~14), VEL, ON        */
#define LINK_T_UI_STATE      0x09   /* 上报当前界面：SCREEN, PAGE, CURSOR, FLAGS, APP, LEVEL, LAST_NOTE */
#define LINK_T_PLAYER        0x0A   /* ESP32→STM32：STATE(0停/1播/2暂), PROGRESS(0~100) */
#define LINK_T_HELLO         0x0B   /* 握手：上位机发，STM32 回 ACK                       */
#define LINK_T_DIAG          0x0C   /* 诊断上报：OLED_ONLINE, 保留                       */
#define LINK_T_CH_PROG       0x0D   /* 换某个通道的音色：CH, PROG                        */
#define LINK_T_PANIC         0x0E   /* 所有通道 All Notes Off，无载荷                    */
#define LINK_T_AUDIO         0x0F   /* ESP32→STM32：一串 MP3 字节（最多 250 个）         */
#define LINK_T_AUDIO_CTL     0x10   /* ESP32→STM32：0=结束回MIDI 1=开始播MP3            */
#define LINK_T_AUDIO_ACK     0x11   /* STM32→ESP32：流控，2 字节=可用额度，1 字节 0=ring 满 */
#define LINK_T_APP_STATE     0x12   /* 网页→STM32：应用场景 STATE(0普通/1游戏), LEVEL(关卡或曲号)；
                                       游戏期间网页每 1.5s 续一次，超时 4s 自动退回普通，
                                       这样关掉网页/断线后 OLED 不会永远卡在「游戏中」 */
#define LINK_T_ACK           0x7F   /* 应答：被应答的 TYPE, 结果(0=成功)                  */

/* ---------------- 参数编号（PARAM_SET / PARAM_RPT 里的 ID） ---------------- */
#define LINK_P_INSTRUMENT    0      /* 音色 0~127      */
#define LINK_P_OCTAVE        1      /* 八度 1~7        */
#define LINK_P_MAJOR         2      /* 调式 0~11       */
#define LINK_P_DAMPER        3      /* 延音 0=关 1=开  */
#define LINK_P_MODULATION    4      /* 调制 0~127      */
#define LINK_P_REVERB        5      /* 混响 0~127      */
#define LINK_P_CHORUS        6      /* 合唱 0~127      */
#define LINK_P_EXPRESSION    7      /* 表情 0~127      */
#define LINK_P_VOLUME        8      /* 通道总音量 0~127*/
#define LINK_P_EARSPEAKER    9      /* EarSpeaker 空间效果 0关 1最少 2正常 3强悍          */
#define LINK_P_COUNT         10     /* 参数个数，PARAM_RPT 用 */
/* 说明：LINK_P_REVERB(5) 现在承载的是 VS1053 的混响房间大小 0~15
   （0=关，1~15 写进 WRAM config1 低 4 位；以前按 CC91 理解所以一直是空转）。 */

/* ---------------- 应用场景（UI_STATE 第 5 字节 / OLED 顶部状态栏） ---------------- */
#define LINK_APP_IDLE        0      /* 待机             */
#define LINK_APP_PLAY        1      /* 弹奏中           */
#define LINK_APP_MUSIC       2      /* 音乐中（MIDI/MP3）*/
#define LINK_APP_PAUSE       3      /* 暂停中           */
#define LINK_APP_GAME        4      /* 游戏中（网页游戏）*/

/* ---------------- 界面编号（UI_STATE 第 1 字节） ----------------
 * 现在只剩一屏，留着编号是为了网页能判断"板子已经启动完了"，
 * 以及以后要加界面时不用改协议。
 */
#define LINK_SCR_NONE        0      /* 启动中                    */
#define LINK_SCR_PLAY        8      /* 弹奏参数页（唯一一屏）      */

/* UI_STATE 的 FLAGS 位 */
#define LINK_UI_F_PLAYING    0x01   /* ESP32 正在放曲子            */
#define LINK_UI_F_PAUSED     0x02   /* 播放已暂停                  */
#define LINK_UI_F_OLED_OFF   0x04   /* OLED 判定离线               */

/* ---------------- MP3 流控（AUDIO_ACK 0x11 / DIAG 0x0C） ----------------
 * AUDIO_ACK 载荷 2 字节（小端）= STM32 ring 当前还能再收多少字节（已扣安全余量）。
 * ESP32 记下这个额度，之后每发一块就从额度里扣，扣完就停，等下一帧额度。
 * 这样发送节奏完全跟着 VS1053 实际消耗走：128k 慢、320k 快、VBR 抖动都能自适应，
 * 也不会再出现"发太快把 ring 灌满 → NAK → 丢块"的卡顿。
 * 老固件只会在满时回 1 字节 0（NAK），ESP32 靠 DIAG 能力位识别新旧。
 *
 * 余量 2304 的来历：ESP32 的 TX 环 2048B，额度上限 = 4095-2304 = 1791B，
 * 所以"上一帧额度还没到账时已经在串口里排队的旧数据"最多 2047B；
 * 任何时刻 ring 占用 ≤ 已用 + 在途(≤2047) + 新额度(≤1791) < 4096，永远不会溢。 */
#define LINK_DIAG_F_CREDIT   0x01   /* DIAG 第 2 字节：支持按字节额度流控 */
#define LINK_AUDIO_CRED_SAFE 2304U  /* 额度安全余量（>= ESP32 TX 环 2048） */
#define LINK_AUDIO_CRED_STEP 256U   /* ring 可用量每涨这么多就重新通告一次 */

/* ---------------- 对外接口 ---------------- */

/* 初始化链路：在 main 的 USER CODE 2 段里、HAL 初始化之后调用一次。
   内部只做"启动 DMA 接收 + 清解析状态"，不碰任何底层寄存器初始化。 */
void Link_Init(void);

/* 链路任务：主循环里每圈调用一次。
   从 DMA 环形缓冲里捞字节、拼帧、分发命令；顺带做周期性状态上报。 */
void Link_Poll(void);

/* MP3 额度通告：主循环里每圈、VS1053_Audio_Pump 之后调用。
   ring 被喂走一些后可用量每涨 LINK_AUDIO_CRED_STEP 字节，就上行一帧 AUDIO_ACK
   把新额度告诉 ESP32；没在放 MP3 时是空转。 */
void Link_AudioCreditPoll(void);

/* 上报参数快照，网页端用来同步界面 */
void Link_SendParamReport(void);

/* 上报工作模式（恒为 MODE_PLAY_ONLY） */
void Link_SendState(void);

/* 上报诊断信息（OLED 是否在线等） */
void Link_SendDiag(void);

/* 上报当前界面：SCREEN, PAGE, CURSOR, FLAGS, APP, LEVEL, LAST_NOTE（共 7 字节） */
void Link_SendUiState(void);

/* 板载键按下/抬起时上行给网页：IDX(0~14), VEL, ON(1/0)。
   网页收到后走和"网页琴键"完全相同的判定，游戏因此能识别硬件键盘。
   0x07 这一帧原本是网页下行发声，这里复用同一类型做上行，
   ESP32 只做字节透传、不区分方向，互不干扰。 */
void Link_SendKeyNote(uint8_t idx, uint8_t vel, uint8_t on);

/* 记录当前界面编号，网页据此判断板子处于什么状态 */
void    UI_SetScreen(uint8_t screen);
uint8_t UI_GetScreen(void);

/* 物理链路是否活着（最近 3 秒内收到过任意合法帧） */
uint8_t Link_IsOnline(void);

/* 当前总音量（0~127），就是 SCI_VOL 那一档。
   网页的音量滑块改的就是它，OLED 拿它显示同一行数字。 */
uint8_t Link_GetVolume(void);

/* 1 = 正在放 MP3（解码器模式），0 = MIDI 模式。
   音量函数据此给 MP3 留 headroom，MIDI 模式不受影响。 */
uint8_t Link_AudioMode(void);

/* 当前应用场景（LINK_APP_xxx）。OLED 顶部状态栏和网页 OLED 镜像都读它，
   level 返回游戏关卡/曲号（非游戏时为 0）。 */
uint8_t Link_AppState(uint8_t *level);

/* 有按键发声（物理键盘或网页 KEY_NOTE）时调用，用于「弹奏中」状态的 2 秒保持 */
void Link_NoteKeyActivity(void);

#endif /* INC_LINK_H_ */
