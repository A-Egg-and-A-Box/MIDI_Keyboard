
#ifndef INC_MIDI_H_
#define INC_MIDI_H_

#include "oled.h"
#include "stdio.h"
#include "string.h"
#include "vs1053_midi.h"
#include "keyboard.h"
#include "my_knob.h"

//延音踏板开关状态    在MIDI协议中,>= 64为开启, < 64为关闭
typedef enum{
	Closed = 0,
	Open = 100
}DamperPedal_State;

typedef struct{
	//MIDI通道,VS1053模块拥有15个MIDI通道,在弹奏功能中,总是使用的是通道0.实现录制与回放功能交给了通道1-4
	signed short Channel;
	//通道输出何种乐器音色
	signed short Instrument_Index;
	//通道音高范围
	signed short Octave_Index;
	//通道为哪个大调(如C大调)
	signed short Major_Index;
	//通道是否开启延音踏板音效
	DamperPedal_State DamperPedal_state;
	//通道是否开启调制轮音效
	signed short Modulation;
	//通道的混响效果为多少 / 混响房间大小：0=关，1~15=VS1053 config1 房间大小
	signed short Reverb;
	//通道的合唱效果（VS1053 不支持，保留字段兼容协议）
	signed short Chorus;
	//通道的表情(音量)为多少
	signed short Expression;
	/* 芯片总音量 0~127，写进 VS1053 的 SCI_VOL（0dB 到 -30dB 的衰减）。
	   和网页那根「音量」滑块是同一个值：网页改它，旋钮也改它，
	   谁改完都上报一条 PARAM_RPT，两边和 OLED 都跟着变。 */
	signed short Volume;
	//EarSpeaker 空间效果：0关 1最少 2正常 3强悍
	signed short EarSpeaker;
}MIDI_Parameters;

/* 两个旋钮的"当前设置档位"状态:由 MIDI.c 的旋钮回调写入,UI 层(MODE.c)只读 */
typedef enum{
	Instrument_setting = 0,
	Octave_setting,
	Major_setting,
	Volume_setting          /* 第 4 档：总音量。旋钮能调，网页也能调，双方同步 */
}Knob1_SettingState;

typedef enum{
	DamperPedal_setting = 0,
	Expression_setting,       /* 第 2 档：弹奏力度（原表情） */
	Reverb_setting,           /* 第 3 档：混响房间大小 0~15 */
	EarSpeaker_setting        /* 第 4 档：EarSpeaker 空间效果 0~3 */
}Knob2_SettingState;

extern Knob1_SettingState Knob1_settingstate;  //旋钮1当前设置档位
extern Knob2_SettingState Knob2_settingstate;  //旋钮2当前设置档位

extern BtnState keyboard[3][5];
extern BtnState lastkeyboard[3][5];   //记录上一次键盘按钮信息，防止一直按下一个按键时会重复输出音符
extern MIDI_Parameters* MIDI_Param;
extern MIDI_Parameters Channel0_MIDI_param;
extern const char Major_scale[15];

/* 最近一次按下的音高（0~127），0xFF = 现在没有键按住。
   硬件扫键和网页的 KEY_NOTE 都往这里写，OLED 拿它显示音名，
   这样"板上按"和"网页按"在屏上是同一个反馈。 */
extern volatile uint8_t MIDI_LastNote;

extern uint8_t active_page;                    //当前显示哪个旋钮的参数页(旋钮回调写,UI 只读)

/* 音名：note → "C4"/"C#4"。OLED 第 1 页最后一行和网页琴键用的是同一套算法。 */
const char* MIDI_NoteName(uint8_t note);

/* 改总音量：写 SCI_VOL、同步网页滑块、更新 OLED 那一行。
   旋钮和网页都走这一个入口，保证只有一份真值。 */
void MIDI_SetVolume(uint8_t vol);
/* 混响房间大小（0=关 1~15）与 EarSpeaker 空间效果（0~3）：
   旋钮 2 第 3/4 档和网页滑块共用，写参数 + 写芯片 + 回 PARAM_RPT。 */
void MIDI_SetReverb(uint8_t room);
void MIDI_SetEarSpeaker(uint8_t mode);

void onKnob1Pressed();
void onKnob2Pressed();
void APP_Init();
void MIDI_Set_all(MIDI_Parameters* midi_param);
void MIDI_Play();

/* 第 idx 格（0~14，对应 3×5 键盘的 i*5+j）在当前八度/大调下的 MIDI 音高。
   硬件扫键和网页下发 KEY_NOTE 都走这一个函数，保证同一格永远同一个音。
   返回 -1 表示越界（正常情况下不会，就已忽略）。 */
int16_t MIDI_NoteByIndex(uint8_t idx, const MIDI_Parameters* p);

#endif /* INC_MIDI_H_ */
