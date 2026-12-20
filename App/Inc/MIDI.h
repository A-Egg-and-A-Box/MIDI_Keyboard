/**
 * @file    MIDI.h
 * @brief   MIDI 弹奏模块对外接口：参数结构、旋钮状态与核心函数
 */

#ifndef INC_MIDI_H_
#define INC_MIDI_H_

#include "oled.h"
#include "stdio.h"
#include "string.h"
#include "vs1053_midi.h"
#include "keyboard.h"
#include "my_knob.h"

/* 延音踏板状态：MIDI 协议中 >= 64 为开启，< 64 为关闭 */
typedef enum {
    Closed = 0,
    Open = 100
} DamperPedal_State;

/* 当前弹奏通道参数（总音量等全局参数也统一存这里） */
typedef struct {
    signed short Channel;               /* MIDI 通道，弹奏固定使用通道 0 */
    signed short Instrument_Index;      /* 音色 0~127 */
    signed short Octave_Index;          /* 八度 1~7，5 对应中央 C 八度 */
    signed short Major_Index;           /* 大调 0~11 */
    DamperPedal_State DamperPedal_state;/* 延音踏板开关 */
    signed short Modulation;            /* 调制轮（保留字段） */
    signed short Reverb;                /* 混响房间大小 0=关，1~15 */
    signed short Chorus;                /* 合唱（VS1053 不支持，保留兼容） */
    signed short Expression;            /* 力度（原 CC11），0~127 */
    signed short Volume;                /* 总音量 0~127（SCI_VOL） */
    signed short EarSpeaker;            /* 空间效果 0~3 */
} MIDI_Parameters;

/* 旋钮 1 档位：乐器 / 八度 / 大调 / 音量 */
typedef enum {
    Instrument_setting = 0,
    Octave_setting,
    Major_setting,
    Volume_setting
} Knob1_SettingState;

/* 旋钮 2 档位：延音 / 力度 / 混响 / EarSpeaker */
typedef enum {
    DamperPedal_setting = 0,
    Expression_setting,
    Reverb_setting,
    EarSpeaker_setting
} Knob2_SettingState;

extern Knob1_SettingState Knob1_settingstate;
extern Knob2_SettingState Knob2_settingstate;

extern BtnState keyboard[3][5];
extern BtnState lastkeyboard[3][5];
extern MIDI_Parameters *MIDI_Param;
extern MIDI_Parameters Channel0_MIDI_param;
extern const char Major_scale[15];
extern volatile uint8_t MIDI_LastNote;
extern uint8_t active_page;

/* 音名转换：note → "C4"/"C#4"；越界返回空串 */
const char *MIDI_NoteName(uint8_t note);

/* 参数写入统一入口：更新参数结构、写芯片并上报 PARAM_RPT */
void MIDI_SetVolume(uint8_t vol);
void MIDI_SetReverb(uint8_t room);
void MIDI_SetEarSpeaker(uint8_t mode);

/* 编码器事件回调 */
void onKnob1Forward(void);
void onKnob1Backward(void);
void onKnob2Forward(void);
void onKnob2Backward(void);
void onKnob1Pressed(void);
void onKnob2Pressed(void);

/* 应用层与参数初始化 */
void APP_Init(void);
void MIDI_Set_all(MIDI_Parameters *midi_param);

/* 弹奏任务与音高换算 */
void MIDI_Play(void);
int16_t MIDI_NoteByIndex(uint8_t idx, const MIDI_Parameters *p);
void Play_ScanKeys(VS1053_HandleTypeDef *hvs,
                   MIDI_Parameters *param,
                   BtnState keys[3][5]);

#endif /* INC_MIDI_H_ */