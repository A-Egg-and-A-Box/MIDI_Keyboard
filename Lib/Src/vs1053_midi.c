/**
 * @file    vs1053_midi.c
 * @brief   VS1053 实时 MIDI 合成、全局音效与 MP3 解码模式实现
 */

#include "vs1053_midi.h"
#include "spi.h"

//////////////////////////////////////////////////////////VLSI 官方提供的VS1053实时MIDI补丁/////////////////////////////////////////////////////////////////////

static const unsigned short plugin[28] = { /* Compressed plugin */
  0x0007, 0x0001, 0x8050, 0x0006, 0x0014, 0x0030, 0x0715, 0xb080, /*    0 */
  0x3400, 0x0007, 0x9255, 0x3d00, 0x0024, 0x0030, 0x0295, 0x6890, /*    8 */
  0x3400, 0x0030, 0x0495, 0x3d00, 0x0024, 0x2908, 0x4d40, 0x0030, /*   10 */
  0x0200, 0x000a, 0x0001, 0x0050,
};

static void LoadUserCode(VS1053_HandleTypeDef *hvs) {
  int i = 0;

  while (i<sizeof(plugin)/sizeof(plugin[0])) {
    unsigned short addr, n, val;
    addr = plugin[i++];
    n = plugin[i++];
    if (n & 0x8000U) { /* RLE run, replicate n samples */
      n &= 0x7FFF;
      val = plugin[i++];
      while (n--) {
        VS1053_WriteRegister(hvs, addr, val);
      }
    } else {           /* Copy run, copy n samples */
      while (n--) {
        val = plugin[i++];
        VS1053_WriteRegister(hvs, addr, val);
      }
    }
  }
}
//////////////////////////////////////////////////////////vs1053的实时midi补丁////////////////////////////////////////////////////////////////////////////////


//VS1053的MIDI功能开启
void VS1053_MIDI_Init(VS1053_HandleTypeDef *hvs){
	VS1053_Init(hvs);
    SPI2_setspeed(SPI_BAUDRATEPRESCALER_32);          //频率为：36MHZ/32
	LoadUserCode(hvs);
}

//VS1053的数据手册要求发送MIDI数据字节前需要发送0x00
static void VS1053_MIDI_SendByte(uint8_t data){
	spi2_readwrite(0x00);
	spi2_readwrite(data);
}

//发送midi数据
/* ============================================================================
 *  合成器全局音效（不经过 MIDI 消息，直接操作 SCI 寄存器 / WRAM）
 * ========================================================================== */

/* SRAM/WRAM 写：先往 WRAMADDR 写地址，再把数据写到 WRAM 数据口。
   VS1053 的寄存器 0x06/0x07 是 16 位地址/数据接口，依次写一次就是一次 16 位写。 */
static void VS1053_WriteWram(VS1053_HandleTypeDef *hvs, uint16_t addr, uint16_t data)
{
	VS1053_WriteRegister(hvs, VS1053_REG_WRAMADDR, addr);
	VS1053_WriteRegister(hvs, VS1053_REG_WRAM, data);
}

/* 混响：config1 (WRAM 0x1E03) 低 4 位 = 混响模式。
   0 = 自动，1 = 关，2~15 = 房间大小（越大越空、尾音越长）。
   网页上「混响」滑块 0 表示关，1~15 直接对应房间大小。
   config1 同时管别的高 12 位，所以先读出来改低 4 位再写回去，别把别的设置抹了。 */
void VS1053_SetReverb(VS1053_HandleTypeDef *hvs, uint8_t room)
{
	uint16_t v;
	if (room > 15) room = 15;
	VS1053_WriteRegister(hvs, VS1053_REG_WRAMADDR, 0x1E03);
	v = VS1053_ReadRegister(hvs, VS1053_REG_WRAM);
	v = (uint16_t)((v & 0xFFF0) | (room == 0 ? 1 : room));
	VS1053_WriteWram(hvs, 0x1E03, v);
}

/* EarSpeaker：SCI_MODE 的 bit7(EARSPEAKER_HI)/bit4(EARSPEAKER_LO) 两位组合出 4 档。
   0x0800 是 SM_SDINEW（新命令格式）必须一直置 1，不能整个寄存器覆盖成 0。 */
void VS1053_SetEarSpeaker(VS1053_HandleTypeDef *hvs, uint8_t mode)
{
	static const uint16_t bits[4] = { 0x0000, 0x0010, 0x0080, 0x0090 };
	if (mode > 3) mode = 3;
	VS1053_WriteRegister(hvs, VS1053_SCI_MODE, (uint16_t)(0x0800 | bits[mode]));
}static void VS1053_MIDI_WriteData(VS1053_HandleTypeDef *hvs, uint8_t cmd, uint8_t high, uint8_t low){
	VS1053_WaitForDREQ(hvs);

	HAL_GPIO_WritePin(hvs->dcs_port, hvs->dcs_pin, GPIO_PIN_RESET);
	VS1053_MIDI_SendByte(cmd);
	//0x80–0xB0、0xE0 是三字节消息；0xC0/0xD0（音色切换等）是两字节
	if ((cmd & 0xF0) <= 0xB0 || (cmd & 0xF0) >= 0xE0){
		VS1053_MIDI_SendByte(high);
		VS1053_MIDI_SendByte(low);
	}else{
		VS1053_MIDI_SendByte(high);
	}
	HAL_GPIO_WritePin(hvs->dcs_port, hvs->dcs_pin, GPIO_PIN_SET);
}

//底层发送入口:把 1~3 字节的原始 MIDI 消息直接写进 VS1053 的 MIDI 数据口
//上层的 NoteOn/NoteOff/SetXxx 最终都走这里,所以只要开放这一个函数,
//就能让任意外部数据源(串口、网络、曲库回放、上位机)接管整台琴的发声,
//不必再为每种消息单独加一个上层函数。
void VS1053_MIDI_Raw(VS1053_HandleTypeDef *hvs, uint8_t cmd, uint8_t high, uint8_t low){
	VS1053_MIDI_WriteData(hvs, cmd, high, low);
}

//开始输出音符, 参数velocity表示 MIDI 音符的触发力度,数值越大，通常声音越响、力度越强
//内部维护"哪些音正在响"的位图：同一音重复 NoteOn 时先收掉旧音再放，
//否则旧音还在响时第二次 NoteOn 可能被合成器忽略，表现为"按了没声"。
static uint8_t noteMap[16][16];   /* [channel][note>>3] 位图，128 个音对应 16 字节 */

/* --- 触键最短发声时长保护 ------------------------------------------------
   网页/游戏里一次点按可能只有几十毫秒：keydown 发 NoteOn，keyup 立刻发 NoteOff，
   两个帧在同一个 Link_Poll 里被处理，合成器几乎同时收到 On/Off，声音只有一两个
   毫秒，人耳听不出来——表现就是"按了没声/大部分没声"。
   这里给通道 0（实时弹奏）加一个地板：NoteOff 来得太早就先记下，等够
   NOTE_MIN_MS 再真正下发。播放曲子走 1~15 通道，完全不受影响。 */
#define NOTE_MIN_MS   120
#define LIVE_CH       0

static uint32_t liveTick[128];    /* 通道 0 每个音的 NoteOn 时刻 */
static uint8_t  liveOn[16];       /* 通道 0 正在响的音 */
static uint8_t  livePend[16];     /* 通道 0 待补发 NoteOff 的音 */

void VS1053_MIDI_NoteOn(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t note, uint8_t velocity){
	uint8_t b=(note>>3), m=(uint8_t)(1<<(note&7));
	/* MIDI 规范里 NoteOn 的力度 0 等于 NoteOff：力度滑块拉到 0 时会变成“按了没声”，
	   但按键反馈（OLED/网页）照常走，看起来像硬件失灵。这里给个最小底，不再归零。 */
	if (velocity==0) velocity=1;
	if (noteMap[channel][b] & m){
		VS1053_MIDI_WriteData(hvs, (0x80 | channel), note, 0);   /* 旧音先收掉，强制重新触发 */
	}
	noteMap[channel][b] |= m;
	if (channel == LIVE_CH){
		liveTick[note] = HAL_GetTick();
		liveOn[b]   |= m;
		livePend[b] &= (uint8_t)~m;                              /* 重新按下，取消待收 */
	}
	VS1053_MIDI_WriteData(hvs, (0x90 | channel), note, velocity);
}

//结束输出音符
void VS1053_MIDI_NoteOff(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t note, uint8_t velocity) {
	uint8_t b=(note>>3), m=(uint8_t)(1<<(note&7));

	if (channel == LIVE_CH && (liveOn[b] & m) &&
	    (uint32_t)(HAL_GetTick() - liveTick[note]) < NOTE_MIN_MS){
		livePend[b] |= m;                                        /* 太短，先记下，Tick 里补发 */
		return;
	}
	noteMap[channel][b] &= ~m;
	if (channel == LIVE_CH){
		liveOn[b]   &= (uint8_t)~m;
		livePend[b] &= (uint8_t)~m;
	}
	VS1053_MIDI_WriteData(hvs, (0x80 | channel), note, velocity);
}

/* 主循环每圈调一次：把到期的"待补发 NoteOff"发出去 */
void VS1053_MIDI_Tick(VS1053_HandleTypeDef *hvs)
{
	uint8_t b, m;
	uint32_t now = HAL_GetTick();

	for (b = 0; b < 16; b++)
	{
		if (!livePend[b]) continue;
		for (m = 0; m < 8; m++)
		{
			uint8_t bit = (uint8_t)(1 << m);
			uint8_t note;
			if (!(livePend[b] & bit)) continue;
			note = (uint8_t)((b << 3) | m);
			if ((uint32_t)(now - liveTick[note]) < NOTE_MIN_MS) continue;

			livePend[b] &= (uint8_t)~bit;
			liveOn[b]   &= (uint8_t)~bit;
			noteMap[LIVE_CH][b] &= (uint8_t)~bit;
			VS1053_MIDI_WriteData(hvs, (0x80 | LIVE_CH), note, 0);
		}
	}
}

//更改乐器
static void VS1053_MIDI_ProgramChange(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t instrument){
	VS1053_MIDI_WriteData(hvs, (0xC0 | channel), instrument, 0);
}

//发送控制器指令
void VS1053_MIDI_ControlChange(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t Controller_number, uint8_t Controller_value){
	VS1053_MIDI_WriteData(hvs, (0xB0 | channel), Controller_number, Controller_value);
}

//设置指定通道的总音量
void VS1053_MIDI_SetVolume(VS1053_HandleTypeDef *hvs, uint8_t channel,uint8_t volume){
		VS1053_MIDI_ControlChange(hvs, channel, 0x07, volume);
}

//设置指定通道的乐器
void VS1053_MIDI_SetInstrument(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t instrument){
		VS1053_MIDI_ProgramChange(hvs, channel, instrument);
}

//开关指定通道的延音踏板
void VS1053_MIDI_SetDamperPedal(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t state){
		VS1053_MIDI_ControlChange(hvs, channel, 64, state);           //state >= 64为开启, < 64为关闭
}

//设置指定通道的调制轮
void VS1053_MIDI_SetModulation(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t modulation_wheel){
		VS1053_MIDI_ControlChange(hvs, channel, 1, modulation_wheel);           //设置调制轮
}

//设置指定通道的混响
void VS1053_MIDI_SetReverb(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t reverberation){
		VS1053_MIDI_ControlChange(hvs, channel, 91, reverberation);           //设置混响
}

//设置指定通道的合唱
void VS1053_MIDI_SetChorus(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t chorus){
		VS1053_MIDI_ControlChange(hvs, channel, 93, chorus);                  //设置合唱
}

//设置指定通道的表情(音量)
void VS1053_MIDI_SetExpression(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t expression){
		VS1053_MIDI_ControlChange(hvs, channel, 11, expression);                  //设置表情
}

/* ===========================================================================
 *  MP3 解码模式（和实时 MIDI 模式互斥）
 *
 *  VS1053 的行为是二选一：
 *    - 加载了 realtime MIDI 补丁 → 只能吃 MIDI 消息，不认 MP3 码流
 *    - 没加载补丁（SCI_MODE 只有 SDINEW）→ 是普通解码器，吃 MP3/WAV
 *  所以"放歌"和"弹琴"不能同时。切一次要复位重来，几百毫秒。
 * ========================================================================= */

/* 进入 MP3 解码模式：复位芯片、不加载 MIDI 补丁 */
void VS1053_Audio_Enter(VS1053_HandleTypeDef *hvs){
	VS1053_Init(hvs);                          /* 硬件复位 + soft_reset，SCI_MODE=0x0890 */
	/* 0x0800 = SM_SDINEW (bit11) 只有这一位，等于芯片的复位默认值。
	   手册 8.7.1（SCI_MODE 位表 / p39）：
	     bit5 = SM_TESTS  —— SDI 测试模式，开了之后芯片不做正常解码
	     bit6 = SM_STREAM —— 流模式："VS1053b 将会试图修改它的播放速度
	                         最多 5% 来使输入缓冲区保持一半是满的"
	   之前写的是 0x0840（SDINEW|STREAM，更早是 0x0820 误开 bit5）：
	   开着 SM_STREAM 时芯片会自己给歌曲变速来追缓冲水位，听感就是
	   整首歌变调（实测 AUDATA 报到 ~46790Hz，比源 44100Hz 高了约 6%）；
	   我们已经有字节额度流控保证喂数均匀，不需要流模式的自动调速。
	   所以这里把 SM_STREAM、SM_TESTS、EarSpeaker(bit7|4) 全部清零，
	   只保留 SM_SDINEW（普通本地解码模式）。MIDI 模式仍用 0x0890，
	   那是为了合成音色的空间感，两回事。 */
	VS1053_WriteRegister(hvs, VS1053_SCI_MODE, 0x0800);
	VS1053_SetOutputVolume(hvs, 125);
	VS1053_WaitForDREQ(hvs);
}

/* 退出 MP3，回到实时 MIDI：重新加载补丁 */
void VS1053_Audio_Exit(VS1053_HandleTypeDef *hvs){
	VS1053_MIDI_Init(hvs);
}

/* 往 SDI 口连续写一段码流。
   和 MIDI 的区别：MIDI 每个字节前要垫一个 0x00，MP3 是纯数据直接灌。
   每 32 字节等一次 DREQ，避免把芯片内部的流缓冲冲爆。
   注意：DREQ 超时就别再写了。硬灌进满缓冲只会让芯片内部的
   帧同步彻底乱掉，之后它干脆停止解码、DREQ 一直低，
   越写越死。宁可丢这一块。 */
void VS1053_SendData(VS1053_HandleTypeDef *hvs, const uint8_t *buf, uint16_t len){
	HAL_GPIO_WritePin(hvs->dcs_port, hvs->dcs_pin, GPIO_PIN_RESET);
	while (len){
		uint16_t chunk = (len > 32) ? 32 : len;
		if (VS1053_WaitForDREQ(hvs)) break;
		HAL_SPI_Transmit(hvs->hspi, (uint8_t *)buf, chunk, 100);
		buf += chunk;
		len -= chunk;
	}
	HAL_GPIO_WritePin(hvs->dcs_port, hvs->dcs_pin, GPIO_PIN_SET);
}

/* ============================================================================
 *  MP3 码流环形缓冲
 *
 *  为什么要这一层：
 *    原来收到 AUDIO 帧就当场往 VS1053 灌，灌的时候要一次次等 DREQ。
 *    一旦芯片缓冲满（解码跟不上、或者前面丢过字节导致它停止解码），
 *    一块 240 字节最坏要等 7.5 × 100ms = 750ms。
 *    这 750ms 里主循环完全停摆：DMA 接收环只有 22ms 的余量，
 *    溢出之后丢字节、CRC 失败、整帧被扔掉、码流又缺一块，
 *    芯片更解不出来 —— 自己把自己越锁越死。
 *    拆成"收进 ring"和"按需喂出"两件事，主循环就再也不会被卡住。
 * ========================================================================= */
#define AUD_RING   4096                     /* 必须是 2 的幂 */
static uint8_t  aud_buf[AUD_RING];
static uint16_t aud_head = 0, aud_tail = 0; /* head=写入位置，tail=读出位置 */
/* 累计喂进解码器的字节数（从上次 Clear 起算）。
   额度通告靠它判断"ring 确实被消费掉了多少"——不能看某一时刻的剩余空间，
   因为 ring 可能在一圈之内被灌满又喂空，那样瞬时值会骗过比较。 */
static uint32_t aud_consumed = 0;

static uint16_t aud_used(void)
{
	return (uint16_t)((aud_head - aud_tail) & (AUD_RING - 1));
}

uint32_t VS1053_Audio_Consumed(void)
{
	return aud_consumed;
}

uint16_t VS1053_Audio_Free(void)
{
	return (uint16_t)(AUD_RING - 1 - aud_used());
}

void VS1053_Audio_Clear(void)
{
	aud_head = 0;
	aud_tail = 0;
	aud_consumed = 0;
}

void VS1053_Audio_Push(const uint8_t *buf, uint16_t len)
{
	while (len--){
		aud_buf[aud_head] = *buf++;
		aud_head = (uint16_t)((aud_head + 1) & (AUD_RING - 1));
	}
}

/* 主循环每圈调一次。一次最多喂 16×32=512 字节，DREQ 一低立刻撒手。
   预算原来只有 8 块(256B)：一圈 ~5ms 算下来上限才 50KB/s，320kbps 的歌
   (40KB/s) 稍一抖动就供不上。提到 16 块后上限翻倍；芯片缓冲满时 DREQ
   本来就是低的，多出来的预算不会真的花掉时间。 */
#define AUD_PUMP_BUDGET 16
void VS1053_Audio_Pump(VS1053_HandleTypeDef *hvs)
{
	uint8_t budget = AUD_PUMP_BUDGET;

	if (aud_head == aud_tail) return;

	HAL_GPIO_WritePin(hvs->dcs_port, hvs->dcs_pin, GPIO_PIN_RESET);
	while (budget-- && aud_head != aud_tail){
		if (HAL_GPIO_ReadPin(hvs->dreq_port, hvs->dreq_pin) == GPIO_PIN_RESET) break;

		uint8_t chunk[32];
		uint8_t k = 0;
		while (k < 32 && aud_head != aud_tail){
			chunk[k++] = aud_buf[aud_tail];
			aud_tail = (uint16_t)((aud_tail + 1) & (AUD_RING - 1));
		}
		HAL_SPI_Transmit(hvs->hspi, chunk, k, 100);
		aud_consumed += k;
	}
	HAL_GPIO_WritePin(hvs->dcs_port, hvs->dcs_pin, GPIO_PIN_SET);
}

//测试midi功能是否正常工作
//void VS1053_MIDI_Test(VS1053_HandleTypeDef *hvs){
////《蒲公英的约定》的旋律
//    VS1053_MIDI_NoteOn(hvs, 0, 64, 127);
//    delay_ms(500);
//    VS1053_MIDI_NoteOn(hvs, 0, 67, 127);
//    delay_ms(500);
//    VS1053_MIDI_NoteOn(hvs, 0, 72, 127);
//    delay_ms(500);
//    VS1053_MIDI_NoteOn(hvs, 0, 76, 127);
//    delay_ms(500);
//    VS1053_MIDI_NoteOn(hvs, 0, 76, 127);
//    delay_ms(1000);
//    VS1053_MIDI_NoteOn(hvs, 0, 77, 127);
//    delay_ms(500);
//    VS1053_MIDI_NoteOn(hvs, 0, 74, 127);
//    delay_ms(500);
//    VS1053_MIDI_NoteOn(hvs, 0, 74, 0);
//}
