/*
 * MENU.h
 *
 *  Created on: Mar 26, 2026
 *      Author: Administrator
 */

#ifndef INC_MENU_H_
#define INC_MENU_H_

#include "oled.h"
#include "stdio.h"
#include "MIDI.h"


void Menu_Mode_Chosen();
void Menu_Record_Chosen();
void Menu_Record_Reconfirm(uint8_t Channel);
void Menu_RecordSetting_Show();
void Menu_Replay_Chosen(uint8_t CH1_Chosen, uint8_t CH2_Chosen, uint8_t CH3_Chosen, uint8_t CH4_Chosen);

//在显存上绘制当前 MIDI 参数页(只写显存,由调用方负责 OLED_NewFrame/ShowFrame)
void OLED_Param_Update(void);

//在显存上绘制录制状态页:已录/剩余字节、计时与操作提示(只写显存,由调用方负责 NewFrame/ShowFrame)
void OLED_Record_Show(void);

#endif /* INC_MENU_H_ */
