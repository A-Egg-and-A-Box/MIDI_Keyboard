
#ifndef INC_MODE_H_
#define INC_MODE_H_

#include "MIDI.h"
#include "oled.h"
#include "keyboard.h"

/* 现在只有一个工作模式：弹奏。
 *
 * 原来的 0x11/0x12/0x22 和"选通道 → 调参数 → 录制 → 存 Flash → 回放"那一整套
 * 已经删掉了，原因有二：
 *   1. 每个通道要在 0x08009000 之后独占 6KB Flash 和 6KB RAM（MyMIDIFile_Record
 *      里的 Data[6000]），而 F103C8T6 只有 64KB Flash / 20KB RAM，为了腾地方
 *      一直被迫用 -Os 并且不敢加功能；
 *   2. 录下来的东西只能在板子上放，换个曲子要重录一遍 —— 不如让 ESP32 直接
 *      放网上的 MIDI 文件，它有钱（16MB Flash + 8MB PSRAM）。
 *
 * 删完之后 STM32 只做三件事：扫键发声、旋钮调参数、听 ESP32 的话发声。
 * MIDI 的解析、曲库、定时调度全归 ESP32。
 */
#define MODE_PLAY_ONLY   0x21

extern uint8_t CurrMode;           /* 恒为 MODE_PLAY_ONLY，留着是因为 STATE 帧还要报它 */

/* 播放器状态：ESP32 每次开始/暂停/停止都会发一条 PLAYER 帧过来，link.c 收到后
   写这两个变量，MODE 这边只读，用来在 OLED 上画当前在放什么。 */
extern volatile uint8_t player_state;       /* 0=停止  1=播放中  2=暂停 */
extern volatile uint8_t player_progress;    /* 0~100，整首的百分比 */

void Mode_Play_Init(void);
void Mode_Play_Loop(void);

/* 参数页绘制：只写显存，由调用方负责 OLED_NewFrame / OLED_ShowPage */
void OLED_Param_Update(void);

#endif /* INC_MODE_H_ */
