#include "MIDI.h"
#include "link.h"


MIDI_Parameters* MIDI_Param;                          //MIDI通道参数句柄

//自然大调的音程结构:全全半全全全半，15 键覆盖两个八度多一个音
const char Major_scale[15] = {
		0, 2, 4, 5, 7, 9, 11,
        12,14,16,17,19,21,23,
        24
};

uint8_t active_page = 1;   //当前显示哪个旋钮的参数页(旋钮回调写,MODE.c 只读)

//默认使用VS1053的MIDI合成器的的通道0
MIDI_Parameters Channel0_MIDI_param = {
		.Channel = 0,
		.Instrument_Index = 0,
		.Octave_Index = 5,
		.Major_Index = 0,
		.DamperPedal_state = Closed,
		.Modulation = 0,
		.Reverb = 0,
		.Chorus = 0,
		.Expression = 120,
		.Volume = 125,
};

BtnState keyboard[3][5] = {
      {Unpressed,Unpressed,Unpressed,Unpressed,Unpressed},
      {Unpressed,Unpressed,Unpressed,Unpressed,Unpressed},
      {Unpressed,Unpressed,Unpressed,Unpressed,Unpressed}
};

Knob1_SettingState  Knob1_settingstate = Instrument_setting;                //初始化编码器1设置状态为乐器设置.
Knob2_SettingState  Knob2_settingstate = DamperPedal_setting;                //初始化编码器2设置状态为延音踏板设置.

/* 最近按下的音高，0xFF = 没键按住。OLED 靠它显示"现在弹的是什么音"，
   让屏上的反馈和网页琴键的亮灯对得上。 */
volatile uint8_t MIDI_LastNote = 0xFF;

/* note(0~127) → 音名，如 60 → "C4"。MIDI 约定 60 是中央 C = C4，
   所以八度号取 note/12 - 1。 */
static const char *Note_Name[12] = {
	"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

const char* MIDI_NoteName(uint8_t note){
	static char buf[8];
	uint8_t oct;
	if (note > 127){
		return "";
	}
	oct = (uint8_t)(note / 12);
	oct = (oct == 0) ? 0 : (uint8_t)(oct - 1);          /* 避免 uint8 在 0 时下溢 */
	sprintf(buf, "%s%d", Note_Name[note % 12], oct);
	return buf;
}

/* 总音量只有一个入口：旋钮转、网页拖，全都落到这里。
   写三个地方 —— 参数结构体（真值）、SCI_VOL（芯片）、PARAM_RPT（告诉网页）。

   为什么不用 MIDI 的 CC7：CC7 是"每个通道的音量"，在 VS1053 的实时 MIDI 补丁下
   几乎听不出变化，而且管不了播放曲子的 1~15 通道。SCI_VOL 是 DAC 之后的全局衰减，
   一改立刻响遍全机，包括正在放的那首歌。 */
void MIDI_SetVolume(uint8_t vol){
	if (vol > 127){
		vol = 127;
	}
	if (MIDI_Param != 0){
		MIDI_Param->Volume = vol;
	}
	VS1053_SetOutputVolume(&hvs1053, vol);
	Link_SendParamReport();                 /* 网页滑块和 OLED 第 1 页第 4 行都吃这一包 */
}


//////////////////////////////////////////////////////////编码器处理函数部分////////////////////////////////////////////////////////////////////////////////
//编码器E1顺时针旋转的处理函数
void onKnob1Forward(){
	active_page = 1;
	if (Knob1_settingstate == Instrument_setting)
	{
		MIDI_Param->Instrument_Index++;
		if (MIDI_Param->Instrument_Index > 127){
			MIDI_Param->Instrument_Index = 0;
		}
		VS1053_MIDI_SetInstrument(&hvs1053, MIDI_Param->Channel, MIDI_Param->Instrument_Index);
	}
	else if (Knob1_settingstate == Octave_setting)
	{
		MIDI_Param->Octave_Index++;
		if (MIDI_Param->Octave_Index > 7){
			MIDI_Param->Octave_Index = 1;
		}
	}
	else if (Knob1_settingstate == Major_setting)
	{
		MIDI_Param->Major_Index++;
		if (MIDI_Param->Major_Index > 11){
			MIDI_Param->Major_Index = 0;
		}
	}
	else if (Knob1_settingstate == Volume_setting)
	{
		int16_t v = MIDI_Param->Volume + 6;
		if (v > 127){
			v = 127;
		}
		MIDI_SetVolume((uint8_t)v);
	}
}

//编码器E2顺时针旋转的处理函数
void onKnob2Forward(){
	active_page = 2;
	if (Knob2_settingstate == DamperPedal_setting)
	{
		MIDI_Param->DamperPedal_state = (MIDI_Param->DamperPedal_state == Open) ? Closed : Open;
		VS1053_MIDI_SetDamperPedal(&hvs1053, MIDI_Param->Channel, MIDI_Param->DamperPedal_state);
	}
	else if (Knob2_settingstate == Expression_setting)
	{
		MIDI_Param->Expression += 6;
		if (MIDI_Param->Expression > 127){
			MIDI_Param->Expression = 0;
		}
		VS1053_MIDI_SetExpression(&hvs1053, MIDI_Param->Channel, MIDI_Param->Expression);
	}
	else if (Knob2_settingstate == Reverb_setting)
	{
		MIDI_Param->Reverb += 6;
		if (MIDI_Param->Reverb > 127){
			MIDI_Param->Reverb = 0;
		}
		VS1053_MIDI_SetReverb(&hvs1053, MIDI_Param->Channel, MIDI_Param->Reverb);
	}
	else if (Knob2_settingstate == Chorus_setting)
	{
		MIDI_Param->Chorus += 6;
		if (MIDI_Param->Chorus > 127){
			MIDI_Param->Chorus = 0;
		}
		VS1053_MIDI_SetChorus(&hvs1053, MIDI_Param->Channel, MIDI_Param->Chorus);
	}
	else if (Knob2_settingstate == Modulation_setting)
	{
		MIDI_Param->Modulation += 6;
		if (MIDI_Param->Modulation > 127){
			MIDI_Param->Modulation = 0;
		}
		VS1053_MIDI_SetModulation(&hvs1053, MIDI_Param->Channel, MIDI_Param->Modulation);
	}
}

//编码器E1逆时针旋转的处理函数
void onKnob1Backward(){
	active_page = 1;
	if (Knob1_settingstate == Instrument_setting)
	{
		MIDI_Param->Instrument_Index--;
		if (MIDI_Param->Instrument_Index < 0){
			MIDI_Param->Instrument_Index = 127;
		}
		VS1053_MIDI_SetInstrument(&hvs1053, MIDI_Param->Channel, MIDI_Param->Instrument_Index);
	}
	else if (Knob1_settingstate == Octave_setting)
	{
		MIDI_Param->Octave_Index--;
		if (MIDI_Param->Octave_Index < 1){
			MIDI_Param->Octave_Index = 7;
		}
	}
	else if (Knob1_settingstate == Major_setting)
	{
		MIDI_Param->Major_Index--;
		if (MIDI_Param->Major_Index < 0){
			MIDI_Param->Major_Index = 11;
		}
	}
	else if (Knob1_settingstate == Volume_setting)
	{
		int16_t v = MIDI_Param->Volume - 6;
		if (v < 0){
			v = 0;
		}
		MIDI_SetVolume((uint8_t)v);
	}
}

//编码器E2逆时针旋转的处理函数
void onKnob2Backward(){
	active_page = 2;
	if (Knob2_settingstate == DamperPedal_setting)
	{
		MIDI_Param->DamperPedal_state = (MIDI_Param->DamperPedal_state == Open) ? Closed : Open;
		VS1053_MIDI_SetDamperPedal(&hvs1053, MIDI_Param->Channel, MIDI_Param->DamperPedal_state);
	}
	else if (Knob2_settingstate == Expression_setting)
	{
		MIDI_Param->Expression -= 6;
		if (MIDI_Param->Expression < 0){
			MIDI_Param->Expression = 127;
		}
		VS1053_MIDI_SetExpression(&hvs1053, MIDI_Param->Channel, MIDI_Param->Expression);
	}
	else if (Knob2_settingstate == Reverb_setting)
	{
		MIDI_Param->Reverb -= 6;
		if (MIDI_Param->Reverb < 0){
			MIDI_Param->Reverb = 127;
		}
		VS1053_MIDI_SetReverb(&hvs1053, MIDI_Param->Channel, MIDI_Param->Reverb);
	}
	else if (Knob2_settingstate == Chorus_setting)
	{
		MIDI_Param->Chorus -= 6;
		if (MIDI_Param->Chorus < 0){
			MIDI_Param->Chorus = 127;
		}
		VS1053_MIDI_SetChorus(&hvs1053, MIDI_Param->Channel, MIDI_Param->Chorus);
	}
	else if (Knob2_settingstate == Modulation_setting)
	{
		MIDI_Param->Modulation -= 6;
		if (MIDI_Param->Modulation < 0){
			MIDI_Param->Modulation = 127;
		}
		VS1053_MIDI_SetModulation(&hvs1053, MIDI_Param->Channel, MIDI_Param->Modulation);
	}
}

//编码器1按钮被按下时调用的函数
void onKnob1Pressed(void){
	//从一个编码器切到另一个编码器时，第一次按只完成切换、不动 settingstate，第二次按才切档位
	if (active_page == 2){
		 active_page = 1;
		 return;
	}
    Knob1_settingstate++;
    if (Knob1_settingstate > 3)
    {
        Knob1_settingstate = 0;
    }
}

//编码器2按钮被按下时调用的函数
void onKnob2Pressed(void){
	if (active_page == 1){
		 active_page = 2;
		 return;
	}
    Knob2_settingstate++;
    if (Knob2_settingstate > 4) {
    	Knob2_settingstate = 0;
    }
}

//////////////////////////////////////////////////////////编码器处理函数部分////////////////////////////////////////////////////////////////////////////////

//各种参数初始设置
void MIDI_Set_all(MIDI_Parameters* midi_param){
	  uint8_t ch;
	  /* 总音量走 SCI_VOL：实测 CC7 在实时 MIDI 补丁下几乎听不出变化，
	     能听见的是 CC11（表情），但它只能管一个通道，管不了播放用的 1~15 通道。
	     这里先把芯片音量铺到参数里的值（默认 125），再把 16 个通道的 CC7 都设满，双保险。 */
	  VS1053_SetOutputVolume(&hvs1053, (uint8_t)midi_param->Volume);
	  for (ch = 0; ch < 16; ch++){
		  VS1053_MIDI_SetVolume(&hvs1053, ch, 127);
	  }
	  VS1053_MIDI_SetInstrument(&hvs1053, midi_param->Channel, midi_param->Instrument_Index);             //初始化乐器
	  VS1053_MIDI_SetDamperPedal(&hvs1053, midi_param->Channel, midi_param->DamperPedal_state);           //开启延音踏板
	  VS1053_MIDI_SetModulation(&hvs1053, midi_param->Channel, midi_param->Modulation);                   //设置调制轮
	  VS1053_MIDI_SetReverb(&hvs1053, midi_param->Channel, midi_param->Reverb);                           //设置混响
	  VS1053_MIDI_SetChorus(&hvs1053, midi_param->Channel, midi_param->Chorus);                           //设置合唱
	  VS1053_MIDI_SetExpression(&hvs1053, midi_param->Channel, midi_param->Expression);                   //设置表情（音量）
}

//整机 App 层初始化(OLED/编码器/VS1053/回调绑定)
void APP_Init(){
	  /* SSD1306 上电后 VDD 稳定到能接受指令需要约 100ms（数据手册要求 100ms 上电延时）。
	     原来只给 30ms，属于"卡在边缘"，电源上升速度不同就会时好时坏：
	     上电快的时候能亮，上电慢的时候前几条命令被吞掉，屏就黑着。
	     这里放宽到 200ms，代价只是开机慢一瞬。 */
	  delay_ms(200);
	  OLED_Init();                                                                 //初始化OLED

	  OLED_NewFrame();
	  OLED_PrintASCIIString(0, 0, "OLED_INIT OK", &afont12x6, OLED_COLOR_NORMAL);
	  VS1053_Config();
	  OLED_PrintASCIIString(0, 20, "VS1053_Config OK", &afont12x6, OLED_COLOR_NORMAL);
	  OLED_ShowFrame();
	  delay_ms(100);

	  Knob_Init();                                                                 //初始化编码器
	  VS1053_MIDI_Init(&hvs1053);                                                  //开启VS1053的midi功能
	  VS1053_SetOutputVolume(&hvs1053, 125);                                       //芯片级总音量先拉满（CC7 在实时MIDI补丁下基本无效）

	  //设置编码器的顺时针、逆时针和按钮三种事件回调
	  Knob_BindRotate(&knob1, onKnob1Forward, onKnob1Backward);
	  Knob_BindRotate(&knob2, onKnob2Forward, onKnob2Backward);
	  Knob_BindPressed(&knob1, onKnob1Pressed);
	  Knob_BindPressed(&knob2, onKnob2Pressed);
}

//测试键盘按键检测是否正确：按键按下时显示1，松开时显示0.(调试用，未在主流程调用)
//void keyboard_test(){
//	char str[50];
//	OLED_NewFrame();
//	sprintf (str,"%d  %d  %d  %d  %d",keyboard[0][0],keyboard[0][1],keyboard[0][2],keyboard[0][3],keyboard[0][4]);
//	OLED_PrintASCIIString(0, 0, str, &afont8x6, OLED_COLOR_NORMAL);
//	sprintf (str,"%d  %d  %d  %d  %d",keyboard[1][0],keyboard[1][1],keyboard[1][2],keyboard[1][3],keyboard[1][4]);
//	OLED_PrintASCIIString(0, 20, str, &afont8x6, OLED_COLOR_NORMAL);
//	sprintf (str,"%d  %d  %d  %d  %d",keyboard[2][0],keyboard[2][1],keyboard[2][2],keyboard[2][3],keyboard[2][4]);
//	OLED_PrintASCIIString(0, 40, str, &afont8x6, OLED_COLOR_NORMAL);
//	OLED_ShowFrame();
//}

//记录上一次键盘按钮信息，防止一直按下一个按键时会重复输出音符
BtnState lastkeyboard[3][5] = {
    {Unpressed,Unpressed,Unpressed,Unpressed,Unpressed},
    {Unpressed,Unpressed,Unpressed,Unpressed,Unpressed},
    {Unpressed,Unpressed,Unpressed,Unpressed,Unpressed}
};

//第 idx 格在当前八度/大调下的 MIDI 音高。硬件扫键和网页 KEY_NOTE 共用，避免两边算法漂移。
int16_t MIDI_NoteByIndex(uint8_t idx, const MIDI_Parameters* p){
	int16_t note;

	if (p == 0 || idx > 14){
		return -1;
	}
	note = (int16_t)(12 * p->Octave_Index + p->Major_Index) + Major_scale[idx];
	if (note < 0 || note > 127){
		return -1;                                  //超出 MIDI 音高范围，宁可不发声也不要发脏数据
	}
	return note;
}

//MIDI弹奏函数:按下发NoteOn、松开发NoteOff
//带软件消抖:采样与已确认状态不同时连续 DEBOUNCE_TICKS 圈一致才翻转,
//滤掉机械键通断抖动在按下瞬间产生的假抬起/假按下,避免事件被打断。
#define DEBOUNCE_TICKS 2
void Play_ScanKeys(VS1053_HandleTypeDef *hvs, MIDI_Parameters* param, BtnState keyboard[3][5]){
	int i,j;
	int16_t note;
	static uint8_t deb_cnt[3][5];
	for (i = 0; i < 3; i++)
	{
		for (j = 0; j < 5; j++)
		{
			BtnState raw = keyboard[i][j];
			if (raw != lastkeyboard[i][j])
			{
				if (deb_cnt[i][j] < DEBOUNCE_TICKS) deb_cnt[i][j]++;
			}
			else
			{
				deb_cnt[i][j] = 0;
			}

			if (deb_cnt[i][j] >= DEBOUNCE_TICKS)
			{
				if (raw == Pressed && lastkeyboard[i][j] != Pressed)
				{
					note = MIDI_NoteByIndex((uint8_t)((i * 5) + j), param);   //计算音符值
					if (note >= 0)
					{
						VS1053_MIDI_NoteOn(hvs, 0 , (uint8_t)note, 100);
						MIDI_LastNote = (uint8_t)note;                          //给 OLED 显示用
					}
					/* 上行给网页：游戏按"第几格"判定，不依赖音域是否合法，所以无条件发 */
					Link_SendKeyNote((uint8_t)((i * 5) + j), 100, 1);
				}
				else if (raw == Unpressed && lastkeyboard[i][j] == Pressed)
				{
					note = MIDI_NoteByIndex((uint8_t)((i * 5) + j), param);
					if (note >= 0)
					{
						VS1053_MIDI_NoteOff(hvs, 0, (uint8_t)note, 0);
						if (MIDI_LastNote == (uint8_t)note)                  //松开的就是最后按的，清掉
						{
							MIDI_LastNote = 0xFF;
						}
					}
					Link_SendKeyNote((uint8_t)((i * 5) + j), 0, 0);
				}
				lastkeyboard[i][j] = raw; deb_cnt[i][j] = 0;
			}
		}
	}
}

//弹奏主任务(纯业务,不含屏幕绘制;参数页由 MODE 的 Loop 调 OLED_Param_Update 绘制)
void MIDI_Play(){
	Knob_Btn();                                                      //检测两个编码器按钮是否按下并进行处理

	Knob_Loop(&knob1);                                               //检测编码器是否有旋转并进行处理
	Knob_Loop(&knob2);

	keyboard3_5_Scan(keyboard);                                      //键盘扫描
	Play_ScanKeys(&hvs1053, MIDI_Param, keyboard);                   //MIDI弹奏
}
