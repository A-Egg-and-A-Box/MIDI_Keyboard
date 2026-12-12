/**
 * @file    link.c
 * @brief   STM32 与 ESP32 之间的串口链路：收帧、校验、分发命令、上报状态
 *
 * 数据流：
 *   ESP32 ──USART3(PB11=RX)──► DMA1_Channel3 环形缓冲 ──► Link_Poll() 拼帧 ──► 命令分发
 *   ESP32 ◄─USART3(PB10=TX)── STM32 直接阻塞发送（帧都很短，3~12 字节）
 *
 * 为什么接收用 DMA 而不用串口中断：
 *   115200 下一个字节只要 87us，若逐字节进中断，网页连发一串音符时中断太密，
 *   而且和 TIM1 的 20ms 录放中断抢时间。用 DMA 环形缓冲 + 主循环轮询，
 *   全程零中断，主循环每 4ms 左右来捞一次就够了（缓冲 128 字节，够撑 10ms 以上）。
 *
 * 为什么发送用阻塞：
 *   一帧最长 23 字节，115200 下约 2ms。这个耗时和刷一页 OLED 差不多，
 *   放在主循环里可以接受，还省掉一套 DMA 发送状态机。
 */
#include "link.h"
#include "tim.h"
#include "vs1053_midi.h"
#include "MIDI.h"
#include "MODE.h"
#include "RECORD.h"
#include "oled.h"       /* 只为 OLED_IsOnline()：把屏的在线状态通过 DIAG 帧报出去 */

/* ---------------------------------------------------------------------------
 * 外部对象：由 CubeMX 生成的 usart.c / dma.c 定义
 * ------------------------------------------------------------------------- */
extern UART_HandleTypeDef huart3;          /* USART3：PB10=TX, PB11=RX */
extern DMA_HandleTypeDef  hdma_usart3_rx;  /* USART3_RX 对应的 DMA 通道（DMA1_Channel3） */

/* ---------------------------------------------------------------------------
 * 接收侧状态
 * ------------------------------------------------------------------------- */
static uint8_t  rx_dma_buf[LINK_RX_BUF];   /* DMA 直接往里写的环形缓冲 */
static uint16_t rx_tail = 0;               /* 软件读指针：已经解析到哪了 */
static uint8_t  rx_armed = 0;              /* DMA 是否已经启动过 */

/* 帧解析状态机的状态 */
typedef enum {
	PS_SOF1 = 0,   /* 等第一个帧头 0xA5 */
	PS_SOF2,       /* 等第二个帧头 0x5A */
	PS_VER,        /* 版本号 */
	PS_TYPE,       /* 报文类型 */
	PS_SEQ,        /* 序号 */
	PS_LEN,        /* 载荷长度 */
	PS_PAYLOAD,    /* 载荷 */
	PS_CRC         /* 校验 */
} ParseState;

static ParseState ps = PS_SOF1;
static uint8_t f_ver, f_type, f_seq, f_len, f_idx, f_crc;
static uint8_t f_pay[LINK_MAX_PAYLOAD];

/* ---------------------------------------------------------------------------
 * 发送侧 / 链路状态
 * ------------------------------------------------------------------------- */
static uint8_t  tx_seq = 0;                /* 发送序号，0~255 循环 */
static uint32_t last_rx_tick = 0;          /* 最近一次收到合法帧的时刻，用于判断链路是否活着 */
static uint32_t last_report_tick = 0;      /* 最近一次周期上报的时刻 */

/* ===========================================================================
 * CRC8：多项式 0x07，初值 0x00（和常见的 Dallas/1-Wire CRC8 同一套参数）
 * 逐位算，不用查表 —— 16 字节的表能省，但代码更短更清楚。
 * ========================================================================= */
static uint8_t crc8_update(uint8_t crc, uint8_t data)
{
	uint8_t i;
	crc ^= data;
	for (i = 0; i < 8; i++)
	{
		if (crc & 0x80)
		{
			crc = (uint8_t)((crc << 1) ^ 0x07);
		}
		else
		{
			crc = (uint8_t)(crc << 1);
		}
	}
	return crc;
}

/* ===========================================================================
 * 发送一帧
 * @param type 报文类型
 * @param pay  载荷首地址，可为 NULL（len 为 0 时）
 * @param len  载荷长度，0 ~ LINK_MAX_PAYLOAD
 * ========================================================================= */
static void link_send(uint8_t type, const uint8_t *pay, uint8_t len)
{
	uint8_t buf[6 + LINK_MAX_PAYLOAD + 1];   /* 帧头2 + 版本 + 类型 + 序号 + 长度 + 载荷 + 校验 */
	uint8_t n = 0;
	uint8_t crc = 0;
	uint8_t i;

	if (len > LINK_MAX_PAYLOAD)
	{
		return;                              /* 载荷超长，属于调用方 bug，直接不发 */
	}

	buf[n++] = LINK_SOF1;
	buf[n++] = LINK_SOF2;

	buf[n++] = LINK_VER;
	crc = crc8_update(crc, LINK_VER);

	buf[n++] = type;
	crc = crc8_update(crc, type);

	buf[n++] = tx_seq;
	crc = crc8_update(crc, tx_seq);

	buf[n++] = len;
	crc = crc8_update(crc, len);

	for (i = 0; i < len; i++)
	{
		buf[n++] = pay[i];
		crc = crc8_update(crc, pay[i]);
	}

	buf[n++] = crc;

	/* 阻塞发送，超时 20ms。串口线正常时 3ms 内一定发完 */
	HAL_UART_Transmit(&huart3, buf, n, 20);
	tx_seq++;
}

/* ===========================================================================
 * UI 交互层：当前界面编号 + 网页注入的虚拟按键
 *
 * 菜单全是阻塞的 do{...}while(KeyNum != x)，网页不按硬件键就永远卡在那儿。
 * 这里不重写菜单，只在"读键盘"这一层开个口子：网页发 KEY_EVENT，键值进队列，
 * UI_Key() 先看真实键盘（真键盘优先，避免网页和手同时操作时打架），
 * 读不到再弹队列。菜单里的 keyboard3_5_State() 全部换成 UI_Key() 即可。
 * ========================================================================= */
#define VKEY_Q_LEN   8

static uint8_t  vkey_q[VKEY_Q_LEN];
static uint8_t  vkey_head = 0;
static uint8_t  vkey_tail = 0;
static uint8_t  ui_screen = LINK_SCR_NONE;

void UI_SetScreen(uint8_t screen)
{
	ui_screen = screen;
}

uint8_t UI_GetScreen(void)
{
	return ui_screen;
}

uint8_t Link_PopVirtualKey(void)
{
	uint8_t k;

	if (vkey_head == vkey_tail)
	{
		return 0;
	}
	k = vkey_q[vkey_tail];
	vkey_tail = (uint8_t)((vkey_tail + 1) % VKEY_Q_LEN);
	return k;
}

static void vkey_push(uint8_t key)
{
	uint8_t next = (uint8_t)((vkey_head + 1) % VKEY_Q_LEN);

	if (next == vkey_tail)
	{
		return;                                  /* 队满，丢最老的意图，反正菜单也消费不过来 */
	}
	vkey_q[vkey_head] = key;
	vkey_head = next;
}

uint8_t UI_Key(void)
{
	uint8_t k = keyboard3_5_State(keyboard);

	if (k != 0)
	{
		return k;                                /* 手按的优先 */
	}
	return Link_PopVirtualKey();
}

/* ===========================================================================
 * 把网页/ESP32 下发的参数写进 MIDI_Parameters，并立刻生效到 VS1053
 * 参数值统一按 1 字节传，越界的钳一下，防止网页传脏数据把音色搞飞
 * ========================================================================= */
static void link_apply_param(uint8_t id, uint8_t value)
{
	MIDI_Parameters *p = MIDI_Param;
	uint8_t ch;

	if (p == 0)
	{
		return;                              /* 还没进任何模式，参数对象是空的 */
	}
	ch = (uint8_t)p->Channel;

	switch (id)
	{
	case LINK_P_INSTRUMENT:                  /* 音色 0~127 */
		if (value > 127) value = 127;
		p->Instrument_Index = value;
		VS1053_MIDI_SetInstrument(&hvs1053, ch, value);
		break;

	case LINK_P_OCTAVE:                      /* 八度 1~7，和旋钮的取值范围保持一致 */
		if (value < 1) value = 1;
		if (value > 7) value = 7;
		p->Octave_Index = value;
		break;

	case LINK_P_MAJOR:                       /* 调式 0~11 */
		if (value > 11) value = 11;
		p->Major_Index = value;
		break;

	case LINK_P_DAMPER:                      /* 延音脚踏：0=关, 非0=开 */
		p->DamperPedal_state = value ? Open : Closed;
		VS1053_MIDI_SetDamperPedal(&hvs1053, ch, (uint8_t)p->DamperPedal_state);
		break;

	case LINK_P_MODULATION:                  /* 调制轮 0~127 */
		if (value > 127) value = 127;
		p->Modulation = value;
		VS1053_MIDI_SetModulation(&hvs1053, ch, value);
		break;

	case LINK_P_REVERB:                      /* 混响 0~127 */
		if (value > 127) value = 127;
		p->Reverb = value;
		VS1053_MIDI_SetReverb(&hvs1053, ch, value);
		break;

	case LINK_P_CHORUS:                      /* 合唱 0~127 */
		if (value > 127) value = 127;
		p->Chorus = value;
		VS1053_MIDI_SetChorus(&hvs1053, ch, value);
		break;

	case LINK_P_EXPRESSION:                  /* 表情 0~127 */
		if (value > 127) value = 127;
		p->Expression = value;
		VS1053_MIDI_SetExpression(&hvs1053, ch, value);
		break;

	case LINK_P_VOLUME:                      /* 通道总音量 0~127，不进参数结构体，直接下发 */
		if (value > 127) value = 127;
		VS1053_MIDI_SetVolume(&hvs1053, ch, value);
		break;

	default:
		break;
	}
}

/* ===========================================================================
 * 收到一整帧、校验通过之后，按类型分发
 * ========================================================================= */
static void link_on_frame(uint8_t type, const uint8_t *pay, uint8_t len)
{
	uint8_t ack[2];

	switch (type)
	{
	case LINK_T_MIDI_RAW:
		/* 网页直接给 MIDI 字节：0x90/0x80/0xB0/0xC0... 全都走这一个口子 */
		if (len >= 2 && len <= 3)
		{
			VS1053_MIDI_Raw(&hvs1053, pay[0], pay[1], (len == 3) ? pay[2] : 0);
		}
		break;

	case LINK_T_NOTE:
		/* 语义化发note：通道, 音高, 力度, 1=按下 0=松开 */
		if (len >= 4)
		{
			if (pay[3])
			{
				VS1053_MIDI_NoteOn(&hvs1053, pay[0], pay[1], pay[2]);
			}
			else
			{
				VS1053_MIDI_NoteOff(&hvs1053, pay[0], pay[1], 0);
			}
		}
		break;

	case LINK_T_KEY_NOTE:
		/* 网页按"第几格"发声，音高由 MIDI_NoteByIndex 现算，
		   和硬件扫键走同一个函数，所以八度/大调一改两边一起变，永远不会错位。
		   通道固定 0，与 Play_ScanKeys 保持一致。 */
		if (len >= 3)
		{
			int16_t n = MIDI_NoteByIndex(pay[0], MIDI_Param);
			if (n >= 0)
			{
				if (pay[2])
				{
					VS1053_MIDI_NoteOn(&hvs1053, 0, (uint8_t)n, pay[1]);
				}
				else
				{
					VS1053_MIDI_NoteOff(&hvs1053, 0, (uint8_t)n, 0);
				}
			}
		}
		break;

	case LINK_T_KEY_EVENT:
		/* 网页模拟按一下硬件键盘上的 K1~K5 */
		if (len >= 1 && pay[0] >= 1 && pay[0] <= 5)
		{
			vkey_push(pay[0]);
			ack[0] = type;
			ack[1] = 0;
			link_send(LINK_T_ACK, ack, 2);
		}
		break;

	case LINK_T_PARAM_SET:
		/* 改一个参数 */
		if (len >= 2)
		{
			link_apply_param(pay[0], pay[1]);
			ack[0] = type;
			ack[1] = 0;
			link_send(LINK_T_ACK, ack, 2);
		}
		break;

	case LINK_T_TRANSPORT:
		/* 录放控制，和拧编码器/按编码器按钮是同一套动作，不引入新行为 */
		if (len >= 1)
		{
			if (pay[0] == 0)
			{
				HAL_TIM_Base_Stop_IT(&htim1);       /* 暂停 */
			}
			else if (pay[0] == 1)
			{
				HAL_TIM_Base_Start_IT(&htim1);      /* 开始 / 继续 */
			}
			else
			{
				Replay_Init();                      /* 回卷到开头 */
			}
			ack[0] = type;
			ack[1] = 0;
			link_send(LINK_T_ACK, ack, 2);
		}
		break;

	case LINK_T_HELLO:
		/* 上位机握手：回 ACK，并把当前状态和参数全推一遍，网页拿到的就是真值 */
		ack[0] = type;
		ack[1] = 0;
		link_send(LINK_T_ACK, ack, 2);
		Link_SendState();
		Link_SendParamReport();
		break;

	default:
		/* 不认识的类型：回一个"不支持"，方便上位机调试时看得出来 */
		ack[0] = type;
		ack[1] = 1;
		link_send(LINK_T_ACK, ack, 2);
		break;
	}
}

/* ===========================================================================
 * 喂一个字节给解析状态机
 * ========================================================================= */
static void link_feed(uint8_t b)
{
	switch (ps)
	{
	case PS_SOF1:
		if (b == LINK_SOF1)
		{
			ps = PS_SOF2;
		}
		break;

	case PS_SOF2:
		/* 连续收到 A5 A5 时留在 PS_SOF2，避免漏掉真正的帧头 */
		if (b == LINK_SOF2)
		{
			ps = PS_VER;
		}
		else if (b != LINK_SOF1)
		{
			ps = PS_SOF1;
		}
		break;

	case PS_VER:
		f_ver = b;
		f_crc = crc8_update(0, b);
		ps = PS_TYPE;
		break;

	case PS_TYPE:
		f_type = b;
		f_crc = crc8_update(f_crc, b);
		ps = PS_SEQ;
		break;

	case PS_SEQ:
		f_seq = b;
		f_crc = crc8_update(f_crc, b);
		ps = PS_LEN;
		break;

	case PS_LEN:
		f_len = b;
		f_crc = crc8_update(f_crc, b);
		if (f_len > LINK_MAX_PAYLOAD)
		{
			ps = PS_SOF1;                       /* 长度离谱，肯定是串错了，丢弃重来 */
			break;
		}
		f_idx = 0;
		ps = (f_len == 0) ? PS_CRC : PS_PAYLOAD;
		break;

	case PS_PAYLOAD:
		f_pay[f_idx++] = b;
		f_crc = crc8_update(f_crc, b);
		if (f_idx >= f_len)
		{
			ps = PS_CRC;
		}
		break;

	case PS_CRC:
		ps = PS_SOF1;                           /* 无论对错都从头开始找下一帧 */
		if (f_ver == LINK_VER && b == f_crc)
		{
			last_rx_tick = HAL_GetTick();
			link_on_frame(f_type, f_pay, f_len);
		}
		break;

	default:
		ps = PS_SOF1;
		break;
	}
}

/* ===========================================================================
 * 对外接口
 * ========================================================================= */

/**
 * @brief 启动链路接收
 * @note  必须在 MX_USART3_UART_Init() 之后调用（放在 main 的 USER CODE 2 段）
 */
void Link_Init(void)
{
	rx_tail = 0;
	ps = PS_SOF1;
	tx_seq = 0;
	last_rx_tick = 0;

	/* CubeMX 里 USART3_RX 的 DMA 必须配成 Circular，长度 = LINK_RX_BUF */
	if (HAL_UART_Receive_DMA(&huart3, rx_dma_buf, LINK_RX_BUF) == HAL_OK)
	{
		rx_armed = 1;
	}
	else
	{
		rx_armed = 0;                           /* 失败了 Link_Poll 里会重试 */
	}
}

/**
 * @brief 链路任务：捞字节、拼帧、分发；顺带做周期性状态上报
 * @note  主循环里每圈调用，耗时 <100us（正常情况下只有几次循环判断）
 */
void Link_Poll(void)
{
	uint16_t pos;
	uint32_t now;

	/* DMA 没起来就再试一次，防止上电顺序问题导致串口收不到东西 */
	if (!rx_armed)
	{
		if (HAL_UART_Receive_DMA(&huart3, rx_dma_buf, LINK_RX_BUF) == HAL_OK)
		{
			rx_armed = 1;
		}
		return;
	}

	/* 环形缓冲的写指针 = 总长 - DMA 剩余传输个数 */
	pos = (uint16_t)(LINK_RX_BUF - __HAL_DMA_GET_COUNTER(&hdma_usart3_rx));
	if (pos > LINK_RX_BUF)
	{
		pos = 0;                                 /* 异常值保护 */
	}

	while (rx_tail != pos)
	{
		link_feed(rx_dma_buf[rx_tail]);
		rx_tail++;
		if (rx_tail >= LINK_RX_BUF)
		{
			rx_tail = 0;
		}
	}

	/* 每 500ms 主动推一次状态和参数，网页端即使自己不轮询也能保持同步 */
	now = HAL_GetTick();
	if ((uint32_t)(now - last_report_tick) >= 500)
	{
		last_report_tick = now;
		Link_SendState();
		Link_SendParamReport();
		Link_SendDiag();
		Link_SendUiState();
	}
}

/**
 * @brief 上报诊断信息（2 字节：OLED 在线 0/1、保留位）
 * @note  屏黑的时候，只要这一帧的 OLED 位是 1，就说明 I2C 通了、芯片答应了，
 *        问题在驱动/数据；是 0 就说明根本没连上，属于硬件（排线/供电/上拉）。
 */
void Link_SendDiag(void)
{
	uint8_t buf[2];

	buf[0] = OLED_IsOnline();
	buf[1] = 0;

	link_send(LINK_T_DIAG, buf, 2);
}

/**
 * @brief 上报 9 个参数的当前值（1 字节一个，顺序就是 LINK_P_xxx 的编号）
 */
void Link_SendParamReport(void)
{
	uint8_t buf[LINK_P_COUNT];
	MIDI_Parameters *p = MIDI_Param;

	if (p == 0)
	{
		return;
	}

	buf[LINK_P_INSTRUMENT] = (uint8_t)p->Instrument_Index;
	buf[LINK_P_OCTAVE]     = (uint8_t)p->Octave_Index;
	buf[LINK_P_MAJOR]      = (uint8_t)p->Major_Index;
	buf[LINK_P_DAMPER]     = (p->DamperPedal_state == Open) ? 1 : 0;
	buf[LINK_P_MODULATION] = (uint8_t)p->Modulation;
	buf[LINK_P_REVERB]     = (uint8_t)p->Reverb;
	buf[LINK_P_CHORUS]     = (uint8_t)p->Chorus;
	buf[LINK_P_EXPRESSION] = (uint8_t)p->Expression;
	buf[LINK_P_VOLUME]     = 125;               /* 目前音量固定 125，见 MIDI_Set_all() */

	link_send(LINK_T_PARAM_RPT, buf, LINK_P_COUNT);
}

/**
 * @brief 上报工作模式与录制进度
 * @note  载荷：MODE(1) REC_STATE(1) TICK_L(1) TICK_H(1) TIME_L(1) TIME_H(1)
 *        TICK 是 record_tick（距上一个音符事件的间隔，每录一个音就清零）；
 *        TIME 是 time（本次录制/回放累计时长，单位 20ms，OLED 上那个 Time 就是它）。
 *        这两个以前混用了：只发 record_tick 的话，网页上的时间会在每次按键时跳回 0。
 */
void Link_SendState(void)
{
	uint8_t buf[6];
	uint16_t tick = (uint16_t)(record_tick & 0xFFFF);
	uint16_t t    = (uint16_t)(time & 0xFFFF);

	buf[0] = CurrMode;                          /* 0x11/0x12/0x21/0x22 */
	buf[1] = (uint8_t)(HAL_TIM_Base_GetState(&htim1) == HAL_TIM_STATE_BUSY) ? 1 : 0;
	buf[2] = (uint8_t)(tick & 0xFF);
	buf[3] = (uint8_t)(tick >> 8);
	buf[4] = (uint8_t)(t & 0xFF);
	buf[5] = (uint8_t)(t >> 8);

	link_send(LINK_T_STATE, buf, 6);
}

/**
 * @brief 上报当前界面，网页据此把"OLED 上这一屏"原样画出来
 * @note  载荷：SCREEN, PAGE, CURSOR, FLAGS, REC_L, REC_H
 *        SCREEN 见 LINK_SCR_xxx；PAGE 1/2 是旋钮参数页；CURSOR 0~4 是当前在调哪一行；
 *        FLAGS 低 4 位是回放通道勾选，bit4 定时器在跑，bit5 录制缓冲已满；
 *        REC_L/H 是已录字节数（小端），配合固定的 Recordable_bytes 算剩余。
 */
void Link_SendUiState(void)
{
	uint8_t buf[6];
	uint8_t flags = 0;
	uint16_t used = write_idx;

	if (CH1_Chosen) flags |= LINK_UI_F_CH1;
	if (CH2_Chosen) flags |= LINK_UI_F_CH2;
	if (CH3_Chosen) flags |= LINK_UI_F_CH3;
	if (CH4_Chosen) flags |= LINK_UI_F_CH4;
	if (HAL_TIM_Base_GetState(&htim1) == HAL_TIM_STATE_BUSY) flags |= LINK_UI_F_REC_BUSY;
	if (used >= Recordable_bytes) flags |= LINK_UI_F_REC_FULL;

	buf[0] = ui_screen;
	buf[1] = active_page;
	buf[2] = (active_page == 2) ? (uint8_t)Knob2_settingstate : (uint8_t)Knob1_settingstate;
	buf[3] = flags;
	buf[4] = (uint8_t)(used & 0xFF);
	buf[5] = (uint8_t)(used >> 8);

	link_send(LINK_T_UI_STATE, buf, 6);
}

/**
 * @brief 物理链路是否活着
 * @return 1 = 最近 3 秒内收到过合法帧；0 = 没收到
 */
uint8_t Link_IsOnline(void)
{
	if (last_rx_tick == 0)
	{
		return 0;
	}
	return ((uint32_t)(HAL_GetTick() - last_rx_tick) < 3000) ? 1 : 0;
}
