
#ifndef INC_MODE_H_
#define INC_MODE_H_

#include "MIDI.h"
#include "RECORD.h"
#include "oled.h"
#include "keyboard.h"
#include "MENU.h"

typedef enum {
    MODE_RECORD_ONLY   = 0x11,  //仅录制
    MODE_RECORD_REPLAY = 0x12,  //录制-回放
    MODE_PLAY_ONLY     = 0x21,  //仅弹奏
    MODE_PLAY_REPLAY   = 0x22,  //弹奏-回放
} WorkMode;

extern uint8_t CurrMode;
extern uint8_t NextMode;
extern volatile uint8_t CH1_Chosen, CH2_Chosen, CH3_Chosen, CH4_Chosen;

void Mode_Chosen();

//模式0x11:仅录制模式;
//返回值：0 = 走到"开始录制"；1 = 用户在选通道界面按 K5 主动退出，调用方应回选模式
uint8_t Mode11_Init();
void Mode11_Loop();
void Mode11_Exit();

//模式0x12:录制-回放模式;
void Mode12_Init();
void Mode12_Loop();
void Mode12_Exit();

//模式0x21:仅弹奏模式;
void Mode21_Init();
void Mode21_Loop();
//void Mode21_Exit();

//模式0x22:弹奏-回放模式;
void Mode22_Init();
void Mode22_Loop();
//void Mode22_Exit();



#endif /* INC_MODE_H_ */
