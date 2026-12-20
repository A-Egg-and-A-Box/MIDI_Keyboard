/**
 * @file    link.c
 * @brief   STM32 与 ESP32 之间的串口链路：收帧、校验、分发命令、上报状态
 *
 * 数据流：
 *   ESP32 ──USART3(PB11=RX)──► DMA1_Channel3 环形缓冲 ──► Link_Poll() 拼帧 ──► 命令分发
 *   ESP32 ◄─USART3(PB10=TX)── STM32 直接阻塞发送（帧都很短，3~12 字节）
 *
 * 为什么接收用 DMA 而不用串口中断：
 *   921600bps 下一个字节仅约 11us，逐字节进中断会严重占用 CPU，
 *   还会打断主循环的键盘扫描与 OLED 刷新。改用 DMA 环形缓冲 2048 字节 +
 *   主循环轮询，全程零中断，也能扛住 MP3 码流的突发分块。
 *
 * 为什么发送用阻塞：
 *   普通协议帧只有 3~23 字节，921600 下耗时不到 0.2ms；大块 MP3 数据由
 *   ESP32 下发，STM32 上行以短帧为主，阻塞发送实现最简单、时序也可控。
 */
#include "link.h"
#include "vs1053_midi.h"
#include "MIDI.h"
#include "MODE.h"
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

/* 播放中用户手动改了音色 —— 就锁住，不让曲子后面的 Program Change 再盖回去。
   锁在"开始放下一首"和"停止"时自动解开。 */
static uint8_t  player_prog_lock = 0;

/* 当前芯片总音量（0~127，写的是 SCI_VOL）的真值在 MIDI_Param->Volume，
   这里不再另存一份 —— 两份状态同步是最容易出 bug 的地方。 */

/* MP3 播放通道状态。VS1053 的实时 MIDI 补丁和 MP3 解码互斥，
   所以放歌时必须先卸补丁（audio_mode = 1），此时弹琴不出声；
   切回 0 会重新加载补丁并把参数重新铺一遍。 */
static uint8_t  audio_mode = 0;
static uint32_t last_audio_tick = 0;
/* 额度通告用的参考点：上次发额度帧时，累计喂进解码器多少字节。
   连同 audio_cred_init（刚进解码模式/清 ring 后先发一帧满额度）。 */
static uint32_t audio_cons_ref = 0;
static uint8_t  audio_cred_init = 0;

/* 应用场景状态：OLED 顶部状态栏和网页 OLED 镜像共用一份。
   · game_on/game_level 来自网页的 APP_STATE 帧，4 秒没续就自动失效
   · last_key_tick 记录最近一次按键发声，让「弹奏中」松开后还能停留 2 秒
     （不然点一下琴键屏幕闪一下就回待机，看不清） */
static uint8_t  game_on = 0;
static uint8_t  game_level = 0;
static uint32_t game_tick = 0;
static uint32_t last_key_tick = 0;

void Link_NoteKeyActivity(void)
{
	last_key_tick = HAL_GetTick();
}

uint8_t Link_AppState(uint8_t *level)
{
	uint32_t now = HAL_GetTick();
	uint8_t out = LINK_APP_IDLE;

	if (level != 0)
	{
		*level = 0;
	}
	if (game_on && (uint32_t)(now - game_tick) < 4000)
	{
		if (level != 0) *level = game_level;
		return LINK_APP_GAME;
	}
	if (audio_mode)
	{
		return LINK_APP_MUSIC;
	}
	if (player_state == 1)
	{
		return LINK_APP_MUSIC;
	}
	if (player_state == 2)
	{
		return LINK_APP_PAUSE;
	}
	if (MIDI_LastNote != 0xFF || (uint32_t)(now - last_key_tick) < 2000)
	{
		out = LINK_APP_PLAY;
	}
	return out;
}

/* 进/出 MP3 模式都集中在这里，避免多处切换导致补丁状态错乱 */
static void link_audio_switch(uint8_t on)
{
	if (on && !audio_mode)
	{
		VS1053_Audio_Clear();              /* 上一首的残渣不能带进新解码器 */
		VS1053_Audio_Enter(&hvs1053);
		audio_mode = 1;
		/* Audio_Enter 内部把音量写死成 125，这里按当前音量重铺一次，
		   让 MP3 的 headroom 映射生效（SetOutputVolume 看到 audio_mode=1 会加余量） */
		if (MIDI_Param != 0)
		{
			VS1053_SetOutputVolume(&hvs1053, MIDI_Param->Volume);
		}
	}
	else if (!on && audio_mode)
	{
		VS1053_Audio_Clear();
		VS1053_Audio_Exit(&hvs1053);
		audio_mode = 0;
		if (MIDI_Param != 0)
		{
			MIDI_Set_all(MIDI_Param);        /* 补丁重载后参数是默认值，要重新铺 */
		}
	}
	else if (on && audio_mode)
	{
		/* 已经在解码模式又收到 CTL=1（暂停恢复 / 重发）：把残留码流清掉，
		   ESP32 收到应答后会从新的额度重新开始喂 */
		VS1053_Audio_Clear();
	}
	audio_cons_ref = 0;
	audio_cred_init = 1;                   /* 下一圈先通告一帧额度，让 ESP32 起播 */
	last_audio_tick = HAL_GetTick();
}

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
	/* 静态而不是栈上：LEN 上限提到 255 之后这个数组有 262 字节，
	   而栈总共 1KB，放栈上一嵌套就危险。发送路径是单线程的，静态安全。 */
	static uint8_t buf[6 + LINK_MAX_PAYLOAD + 1];   /* 帧头2 + 版本 + 类型 + 序号 + 长度 + 载荷 + 校验 */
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
 * 界面编号：网页据此判断板子走到哪一步了
 * 菜单删掉之后只剩下"弹奏参数页"这一屏，但编号机制留着 —— 以后加界面不用改协议
 * ========================================================================= */
static uint8_t ui_screen = LINK_SCR_NONE;

void UI_SetScreen(uint8_t screen)
{
	ui_screen = screen;
}

uint8_t UI_GetScreen(void)
{
	return ui_screen;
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
		/* 自动演奏时也要跟着变，而且要盖过 .mid 自带的配器：
		   否则用户转了旋钮，只有手上 15 个键换了音色，播放的还是原曲的音色。
		   鼓通道 9 不动（它是 GM 打击乐组，改了就成了敲钢琴）。 */
		{
			uint8_t i;
			for (i = 1; i < 16; i++)
			{
				if (i != 9)
				{
					VS1053_MIDI_SetInstrument(&hvs1053, i, value);
				}
			}
		}
		player_prog_lock = 1;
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

	case LINK_P_MODULATION:                  /* 调制轮：VS1053 内置合成器不实现，保留 ID 不再下发 */
		if (value > 127) value = 127;
		p->Modulation = value;
		break;

	case LINK_P_REVERB:                      /* 混响：VS1053 WRAM config1 低 4 位（房间大小 0~15，0=关） */
		if (value > 15) value = 15;
		p->Reverb = value;
		VS1053_SetReverb(&hvs1053, value);
		break;

	case LINK_P_EARSPEAKER:                  /* EarSpeaker 空间效果：0关 1最少 2正常 3强悍 */
		if (value > 3) value = 3;
		p->EarSpeaker = value;
		VS1053_SetEarSpeaker(&hvs1053, value);
		break;

	case LINK_P_CHORUS:                      /* 合唱：同上 */
		if (value > 127) value = 127;
		p->Chorus = value;
		break;

	case LINK_P_EXPRESSION:                  /* 力度（原表情 CC11）：作 NoteOn 触键力度，不再发 CC11 */
		if (value > 127) value = 127;
		p->Expression = value;
		break;

	case LINK_P_VOLUME:                      /* 总音量 0~127
	                                            走 SCI_VOL，不走 CC7。
	                                            CC7 在实时 MIDI 补丁下几乎听不出变化（实测），
	                                            SCI_VOL 是 DAC 后的衰减，全局立刻生效，
	                                            连播放中的 1~15 通道一起变响。
	                                            真值只存在 MIDI_Param->Volume 里，
	                                            MIDI_SetVolume 负责写芯片 + 回发 PARAM_RPT，
	                                            所以网页、旋钮、OLED 三处永远是同一个数。 */
		if (value > 127) value = 127;
		MIDI_SetVolume(value);
		break;

	default:
		break;
	}
}

/**
 * @brief 回复通用 ACK 帧：被应答的 TYPE + 结果（0=成功，非 0=失败）
 */
static void link_send_ack(uint8_t type, uint8_t result)
{
    uint8_t ack[2];
    ack[0] = type;
    ack[1] = result;
    link_send(LINK_T_ACK, ack, 2);
}

/* ===========================================================================
 * 收到一整帧、校验通过之后，按类型分发
 * ========================================================================= */
static void link_on_frame(uint8_t type, const uint8_t *pay, uint8_t len)
{
    /* 只要有人要弹琴（网页按键 / 曲库演奏），而芯片还停在 MP3 解码模式，
	   先立刻切回 MIDI。否则 MIDI 字节会被当作 MP3 码流吃掉，表现为"完全不出声"。 */
	if (audio_mode &&
	    (type == LINK_T_KEY_NOTE || type == LINK_T_NOTE || type == LINK_T_MIDI_RAW))
	{
		link_audio_switch(0);
	}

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
					MIDI_LastNote = (uint8_t)n;            /* 网页按也要让 OLED 亮音名 */
					Link_NoteKeyActivity();                 /* 「弹奏中」保持 2 秒 */
				}
				else
				{
					VS1053_MIDI_NoteOff(&hvs1053, 0, (uint8_t)n, 0);
					if (MIDI_LastNote == (uint8_t)n)
					{
						MIDI_LastNote = 0xFF;
					}
				}
			}
		}
		break;

	case LINK_T_APP_STATE:
		/* 网页进入/退出游戏时告知，游戏期间每 1.5s 续一次。
		   0=普通场景，1=游戏中（LEVEL 是关卡或曲号）。不回应答，避免游戏里刷 ACK */
		if (len >= 2)
		{
			game_on = pay[0] ? 1 : 0;
			game_level = pay[1];
			game_tick = HAL_GetTick();
		}
		break;

	case LINK_T_PARAM_SET:
		/* 改一个参数 */
		if (len >= 2)
		{
			link_apply_param(pay[0], pay[1]);
			link_send_ack(type, 0);
		}
		break;

	case LINK_T_PLAYER:
		/* ESP32 报告播放状态，只用来在 OLED 上显示"正在放什么"，不影响发声 */
		if (len >= 2)
		{
			/* 从"没在放"进入"在放" = 换了一首，解开音色锁，让新曲子还原自己的配器 */
			if (pay[0] == 1 && player_state != 1)
			{
				player_prog_lock = 0;
			}
			player_state    = pay[0];
			player_progress = (pay[1] > 100) ? 100 : pay[1];
		}
		break;

	case LINK_T_CH_PROG:
		/* 还原 .mid 里的 Program Change：给指定通道换音色。
		   不走 link_apply_param，因为那条路只改通道 0 的 MIDI_Param，
		   而播放用的是通道 1~15，改了反而会污染用户手上那 15 个键的音色。
		   用户中途手动转过音色就跳过——他的选择优先级更高。 */
		if (len >= 2 && !player_prog_lock)
		{
			VS1053_MIDI_SetInstrument(&hvs1053, (uint8_t)(pay[0] & 0x0F), (uint8_t)(pay[1] & 0x7F));
		}
		break;

	case LINK_T_PANIC:
		/* 停止播放时清场。只发通道 1~15 的 All Notes Off，
		   通道 0 是手上正在按的键，不能连带掐掉。 */
		{
			uint8_t ch;
			for (ch = 1; ch < 16; ch++)
			{
				VS1053_MIDI_ControlChange(&hvs1053, ch, 123, 0);   /* All Notes Off       */
				VS1053_MIDI_ControlChange(&hvs1053, ch, 121, 0);   /* Reset All Controllers */
				VS1053_MIDI_Raw(&hvs1053, (uint8_t)(0xE0 | ch), 0x00, 0x40); /* 弯音回中，免得下一首跑调 */
			}
		}
		player_state    = 0;
		player_progress = 0;
		player_prog_lock = 0;              /* 停了就解开，下一首照常还原配器 */
		break;

	case LINK_T_AUDIO_CTL:
		/* ESP32 控制音频模式，三档：
		   0 = 回 MIDI 模式（卸补丁）
		   1 = 进 MP3 解码（加载解码器）
		   2 = 只清缓冲，不退模式 —— 拖动进度条时用这个。
		       不能复用 1：那会把 MIDI 补丁重新加载再卸掉，白丢半秒；
		       而 ring 清空后 VS1053 会自己在 SDI 上重新找 0xFFEx 帧同步，
		       从新位置接上，中间最多丢一两帧（20ms），听感就是"顿一下"。 */
		if (len >= 1)
		{
			if (pay[0] == 2)
			{
				if (audio_mode)
				{
					VS1053_Audio_Clear();
					audio_cons_ref = 0;
					audio_cred_init = 1;   /* 清完重新通告一帧额度 */
				}
			}
			else
			{
				link_audio_switch(pay[0] ? 1 : 0);
			}
			link_send_ack(type, 0);
		}
		break;

	case LINK_T_AUDIO:
		/* 一块 MP3 码流：只往 ring 里拷，不在这里碰 VS1053。
		   真正喂芯片是主循环里的 VS1053_Audio_Pump 按 DREQ 走的。
		   流控改成"额度制"：接收本身不回应答（不然一秒上百个小帧），
		   由 Link_AudioCreditPoll 在 ring 被喂走、可用量上涨时主动通告额度；
		   只有意外收到满 ring 时才回 1 字节 0（NAK）兜底。 */
		if (len > 0)
		{
			if (!audio_mode)
			{
				link_audio_switch(1);
			}
			if (VS1053_Audio_Free() >= len)
			{
				VS1053_Audio_Push(pay, len);
			}
			else
			{
				uint8_t nak = 0;           /* ring 满了，兜底让 ESP32 把额度清零 */
				link_send(LINK_T_AUDIO_ACK, &nak, 1);
			}
			last_audio_tick = HAL_GetTick();
		}
		break;

	case LINK_T_HELLO:
		/* 上位机握手：回 ACK，并把当前状态和参数全推一遍，网页拿到的就是真值 */
		link_send_ack(type, 0);
		Link_SendState();
		Link_SendParamReport();
		break;

	default:
		/* 不认识的类型：回一个"不支持"，方便上位机调试时看得出来 */
		link_send_ack(type, 1);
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

	/* 周期上报放在最前面：DMA 没起来也得先把状态推出去，
	   否则网页端只会看到"连不上 STM32"，根本分不清是收坏了还是板子没跑。 */
	now = HAL_GetTick();

	/* MP3 看门狗：ESP32 断线/网页关掉后不会再有 AUDIO 帧，
	   如果不自动退出，芯片会一直停在"放歌模式"，琴就永远弹不响了。 */
	if (audio_mode && (uint32_t)(now - last_audio_tick) > 3000)
	{
		link_audio_switch(0);
	}

	if ((uint32_t)(now - last_report_tick) >= 500)
	{
		last_report_tick = now;
		Link_SendState();
		Link_SendParamReport();
		Link_SendDiag();
		Link_SendUiState();
	}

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
}

/**
 * @brief  MP3 字节额度通告（每圈主循环、VS1053_Audio_Pump 之后调用）
 * @note   额度 = ring 可用字节 - 安全余量。ESP32 每发一块就扣额度，扣完等下一帧。
 *         是否该发下一帧，看"累计喂进解码器的字节数"是否又涨了一个步长，
 *         不再拿瞬时剩余空间去比：
 *           旧写法（adv 与上次通告值比较，涨 256 才发）有个致命漏洞——
 *           ESP32 一次推 1680 字节进来、主循环一两圈就把它全喂空，
 *           两次比较看到的都是同一个满值 1791，条件永远不成立，一帧额度都不发；
 *           ESP32 停在 used=1680/adv=1791（room=111 < 240）干等，6 秒后被看门狗收掉。
 *           这就是"第一次点 play 卡住、第二次才正常"的根因。
 *         现在只要确实喂走 ≥ 一个步长，就按当下剩余空间发一帧新额度。
 *         刚进解码模式/清 ring 后先发一帧满额度（audio_cred_init）。
 */
void Link_AudioCreditPoll(void)
{
	uint16_t free_b, adv;
	uint32_t cons;
	uint8_t buf[2];

	if (!audio_mode)
	{
		return;
	}

	cons = VS1053_Audio_Consumed();

	if (audio_cred_init)
	{
		/* 刚进解码模式 / 清过 ring：先通告一次满额度，让 ESP32 起播 */
		audio_cred_init = 0;
		audio_cons_ref = cons;
	}
	else if ((uint32_t)(cons - audio_cons_ref) >= LINK_AUDIO_CRED_STEP)
	{
		audio_cons_ref = cons;             /* 喂走够多了，发一帧新额度 */
	}
	else
	{
		return;                            /* 涨幅还不够，攒一攒再报 */
	}

	free_b = VS1053_Audio_Free();
	adv = (free_b > LINK_AUDIO_CRED_SAFE) ? (uint16_t)(free_b - LINK_AUDIO_CRED_SAFE) : 0;

	buf[0] = (uint8_t)(adv & 0xFF);
	buf[1] = (uint8_t)(adv >> 8);
	link_send(LINK_T_AUDIO_ACK, buf, 2);
}

/**
 * @brief 上报诊断信息（2 字节：OLED 在线 0/1、能力位）
 * @note  屏黑的时候，只要这一帧的 OLED 位是 1，就说明 I2C 通了、芯片答应了，
 *        问题在驱动/数据；是 0 就说明根本没连上，属于硬件（排线/供电/上拉）。
 *        第 2 字节是能力标记（LINK_DIAG_F_xxx），ESP32 据此选 MP3 流控方式。
 */
void Link_SendDiag(void)
{
	uint8_t buf[2];

	buf[0] = OLED_IsOnline();
	buf[1] = LINK_DIAG_F_CREDIT;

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
	buf[LINK_P_VOLUME]     = (uint8_t)p->Volume;   /* 真实的总音量（SCI_VOL 那一档） */
	buf[LINK_P_EARSPEAKER] = (uint8_t)p->EarSpeaker;

	link_send(LINK_T_PARAM_RPT, buf, LINK_P_COUNT);
}

/**
 * @brief 上报工作模式
 * @note  现在只剩弹奏一个模式，这个字段的用处是让网页确认"板子启动完了"。
 *        以前这里还有 record_tick / time 两个字段，随录制功能一起删了。
 */
void Link_SendState(void)
{
	uint8_t buf[1];

	buf[0] = CurrMode;                          /* 恒为 MODE_PLAY_ONLY(0x21) */
	link_send(LINK_T_STATE, buf, 1);
}

/**
 * @brief 上报当前界面，网页据此把"OLED 上这一屏"原样画出来
 * @note  载荷：SCREEN, PAGE, CURSOR, FLAGS
 *        SCREEN 见 LINK_SCR_xxx（现在只有 PLAY）；PAGE 1/2 是旋钮参数页；
 *        CURSOR 0~4 是当前在调哪一行；FLAGS 见 LINK_UI_F_xxx。
 */
void Link_SendUiState(void)
{
	uint8_t buf[7];
	uint8_t flags = 0;
	uint8_t lvl = 0;
	uint8_t app = Link_AppState(&lvl);

	if (player_state == 1)                        flags |= LINK_UI_F_PLAYING;
	if (player_state == 2)                        flags |= LINK_UI_F_PAUSED;
	if (OLED_IsOnline() == 0)                     flags |= LINK_UI_F_OLED_OFF;

	buf[0] = ui_screen;
	buf[1] = active_page;
	buf[2] = (active_page == 2) ? (uint8_t)Knob2_settingstate : (uint8_t)Knob1_settingstate;
	buf[3] = flags;
	buf[4] = app;                                 /* 应用场景：待机/弹奏/音乐/暂停/游戏 */
	buf[5] = lvl;                                 /* 游戏关卡或曲号，非游戏为 0 */
	buf[6] = MIDI_LastNote;                       /* 当前按住的音，0xFF=没有（弹奏中显示音名） */

	link_send(LINK_T_UI_STATE, buf, 7);
}

/* 板载键上行：把"第几格、力度、按下/抬起"发给网页。
   复用 0x07 类型，和网页下行发声同一帧格式，ESP32 透传不辨方向。 */
void Link_SendKeyNote(uint8_t idx, uint8_t vel, uint8_t on)
{
	uint8_t buf[3];
	buf[0] = idx;
	buf[1] = vel;
	buf[2] = on ? 1 : 0;
	link_send(LINK_T_KEY_NOTE, buf, 3);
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

/**
 * @brief 当前总音量（SCI_VOL 那一档，0~127）
 * @note  真值放在 MIDI_Param->Volume，这里只是给外部一个不用管空指针的口子
 */
uint8_t Link_GetVolume(void)
{
	return (MIDI_Param != 0) ? (uint8_t)MIDI_Param->Volume : 125;
}

/* 1 = MP3 解码器模式，0 = MIDI 模式。音量函数据此给 MP3 留 headroom。 */
uint8_t Link_AudioMode(void)
{
	return audio_mode;
}
