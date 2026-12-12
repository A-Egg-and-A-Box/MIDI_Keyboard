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
 *   VER   : 协议版本，当前 0x01。以后改协议就改这个数，上位机据此兼容
 *   TYPE  : 报文类型，见下面的 LINK_T_xxx
 *   SEQ   : 发送序号，0~255 循环。上位机可以拿它发现丢帧（可选，不影响功能）
 *   LEN   : PAYLOAD 的字节数，最大 LINK_MAX_PAYLOAD
 *   CRC8  : 从 VER 一直算到 PAYLOAD 最后一个字节，多项式 0x07、初值 0x00
 *
 * 为什么这么设计：
 *   1. 二进制而不是 JSON —— F103 只有 20KB RAM、4KB 空闲 Flash，
 *      解析 JSON 要额外的库和缓冲区，得不偿失。JSON 交给 ESP32 去做。
 *   2. 带帧头 + 长度 + CRC —— 串口是裸线，插拔、上电、ESP32 复位都会吐垃圾，
 *      没有帧头和校验就没法可靠重同步。
 *   3. 载荷上限压到 16 字节 —— 目前所有报文都很短（最长的参数快照 12 字节），
 *      缓冲区开小一点省 RAM。
 *
 * 传输速率：115200 8N1。3 字节的 NoteOn 只占 0.26ms，
 *          一秒钟弹 10 个音也才 3% 带宽，完全够用。
 * ========================================================================== */

#define LINK_SOF1            0xA5
#define LINK_SOF2            0x5A
#define LINK_VER             0x01
#define LINK_MAX_PAYLOAD     16

/* USART3 的 DMA 环形接收缓冲长度，CubeMX 里 USART3_RX 的 DMA 也要设成这个数 */
#define LINK_RX_BUF          128

/* ---------------- 报文类型（TYPE） ---------------- */
#define LINK_T_MIDI_RAW      0x01   /* 直接透传原始 MIDI 消息：CMD, D1, D2      */
#define LINK_T_NOTE          0x02   /* 语义化音符：CH, NOTE, VEL, ON(1/0)       */
#define LINK_T_PARAM_SET     0x03   /* 改一个参数：ID, VALUE（各 1 字节，值域 0~127） */
#define LINK_T_PARAM_RPT     0x04   /* STM32 上报全部参数快照，9 字节                 */
#define LINK_T_STATE         0x05   /* STM32 上报状态：MODE, REC, TICK_L, TICK_H */
#define LINK_T_TRANSPORT     0x06   /* 控制录放：0=停, 1=走, 2=回卷              */
#define LINK_T_KEY_NOTE      0x07   /* 按"键盘第几格"发声：IDX(0~14), VEL, ON   */
#define LINK_T_KEY_EVENT     0x08   /* 模拟按一下 K1~K5：KEY(1~5)               */
#define LINK_T_UI_STATE      0x09   /* 上报当前界面与录制进度，6 字节           */
#define LINK_T_HELLO         0x0B   /* 握手：上位机发，STM32 回 ACK              */
#define LINK_T_DIAG          0x0C   /* 诊断上报：OLED_ONLINE, 保留                */
#define LINK_T_ACK           0x7F   /* 应答：被应答的 TYPE, 结果(0=成功)         */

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
#define LINK_P_COUNT         9      /* 参数个数，PARAM_RPT 用 */

/* ---------------- 界面编号（UI_STATE 第 1 字节） ----------------
 * 网页拿这个 ID 找到当前该显示哪一屏，以及 K1~K5 此刻分别是什么含义。
 * 编号顺序和 OLED 里实际出现的界面一一对应，不要在中间插值。
 */
#define LINK_SCR_NONE        0      /* 启动中 / 无界面           */
#define LINK_SCR_MODE        1      /* 选模式        K1~K4       */
#define LINK_SCR_REC_CH      2      /* 选录制通道    K1~K4 / K5 返回 */
#define LINK_SCR_REC_CONFIRM 3      /* 确认通道      K1=NO / K5=YES  */
#define LINK_SCR_REC_SETTING 4      /* 调参数待录    K5 开始录制      */
#define LINK_SCR_RECORDING   5      /* 录制中        编码器1 退出     */
#define LINK_SCR_REPLAY_CH   6      /* 选回放通道    K1~K4 切 / K5 下一步 */
#define LINK_SCR_SAVE        7      /* 存档确认      K1=NO / K5=YES  */
#define LINK_SCR_PLAY        8      /* 弹奏参数页    编码器切页       */

/* UI_STATE 的 FLAGS 位 */
#define LINK_UI_F_CH1        0x01   /* 回放通道 1 被选中 */
#define LINK_UI_F_CH2        0x02
#define LINK_UI_F_CH3        0x04
#define LINK_UI_F_CH4        0x08
#define LINK_UI_F_REC_BUSY   0x10   /* 录制/回放定时器在跑 */
#define LINK_UI_F_REC_FULL   0x20   /* 录制缓冲已满 */

/* ---------------- 对外接口 ---------------- */

/* 初始化链路：在 main 的 USER CODE 2 段里、HAL 初始化之后调用一次。
   内部只做"启动 DMA 接收 + 清解析状态"，不碰任何底层寄存器初始化。 */
void Link_Init(void);

/* 链路任务：主循环里每圈调用一次。
   从 DMA 环形缓冲里捞字节、拼帧、分发命令；顺带做周期性状态上报。 */
void Link_Poll(void);

/* 上报参数快照，网页端用来同步界面 */
void Link_SendParamReport(void);

/* 上报当前工作模式/录制状态 */
void Link_SendState(void);

/* 上报诊断信息（OLED 是否在线等），屏黑时用它区分"硬件没连上"还是"代码问题" */
void Link_SendDiag(void);

/* 上报当前界面：SCREEN(1) PAGE(1) CURSOR(1) FLAGS(1) REC_L(1) REC_H(1) */
void Link_SendUiState(void);

/* ---------------- UI 交互层 ----------------
 * 菜单本来是阻塞的 do{...}while(按键)，网页没法插手。这里在"读键盘"这一层
 * 加一个虚拟键队列：网页发 KEY_EVENT，STM32 把键值压进队列，UI_Key() 先读
 * 真实键盘、读不到再弹队列。菜单逻辑一行都不用改就支持网页操作。
 */
void    UI_SetScreen(uint8_t screen);   /* 进入某个界面时调用，网页据此换 UI */
uint8_t UI_GetScreen(void);
uint8_t UI_Key(void);                   /* 替代 keyboard3_5_State()：真实键优先 */
uint8_t Link_PopVirtualKey(void);       /* 取一个网页注入的键值，没有则 0 */

/* 物理链路是否活着（最近 3 秒内收到过任意合法帧） */
uint8_t Link_IsOnline(void);

#endif /* INC_LINK_H_ */
