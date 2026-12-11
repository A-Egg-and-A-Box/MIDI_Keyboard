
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
	//通道的混响效果为多少
	signed short Reverb;
	//通道的合唱效果为多少
	signed short Chorus;
	//通道的表情(音量)为多少
	signed short Expression;
}MIDI_Parameters;

/* 两个旋钮的"当前设置档位"状态:由 MIDI.c 的旋钮回调写入,UI 层(MENU.c)只读 */
typedef enum{
	Instrument_setting = 0,
	Octave_setting,
	Major_setting,
	replay_paused,
	restart_replay
}Knob1_SettingState;

typedef enum{
	DamperPedal_setting = 0,
	Expression_setting,
	Reverb_setting,
	Chorus_setting,
	Modulation_setting,
}Knob2_SettingState;

extern Knob1_SettingState Knob1_settingstate;  //旋钮1当前设置档位
extern Knob2_SettingState Knob2_settingstate;  //旋钮2当前设置档位

extern BtnState keyboard[3][5];
extern BtnState lastkeyboard[3][5];   //记录上一次键盘按钮信息，防止一直按下一个按键时会重复输出音符
extern MIDI_Parameters* MIDI_Param;
extern MIDI_Parameters Channel0_MIDI_param;
extern const char Major_scale[15];

extern uint8_t active_page;                    //当前显示哪个旋钮的参数页(旋钮回调写,UI 只读)

void onKnob1Pressed();
void onKnob2Pressed();
void APP_Init();
void MIDI_Set_all(MIDI_Parameters* midi_param);
void MIDI_Play();

#endif /* INC_MIDI_H_ */
