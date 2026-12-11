
#ifndef INC_RECORD_H_
#define INC_RECORD_H_

#include "main.h"
#include "flash.h"
#include "MIDI.h"
#include "tim.h"

#define Recordable_bytes 6000     //Data里总共可录制的字节数

// 通道分配：0 即时弹奏、1–4 录放、避开通道 9 鼓组
// 整个项目程序在STM32CUBEIDE环境并启动编译器优化o1的情况下大小为32KB左右.
// 因此下面预留的地址没有程序代码.在移植前应该留意程序大小是否超过36KB.
#define PAGE36  0x08009000        //给通道1预留的地址
#define PAGE42  0x0800A800        //给通道2预留的地址
#define PAGE48  0x0800C000        //给通道3预留的地址
#define PAGE54  0x0800D800        //给通道4预留的地址

/**
 * 定义规则
 * @param 存储着MIDI通道的各种参数
 * @Data  分为时间差数据和音符数据.
 *        时间差数据：单位为tick，一个tick为20ms，若该字节最高位为1,则代表着后一个字节仍是时间差数据,直到读取到最高位为0的字节,时间差部分结束.
 *        比如0x83,0x05,意味着时间差部分为 (0x83 & 0x7F) + (0x05 & 0x7F) = 3 * 128 + 5 = 389tick(7.78s).
 *        而后程序每隔20ms执行一次tick--,直到tick为0执行音符数据部分.
 *
 *        音符数据:最高位字节代表关闭或开启音符输出,剩下7位代表音符数据
 *        若该字节最高位为1,代表关闭该音符输出,若该字节最高位位0,代表开启该音符输出.
 *        比如0x40代表输出E4音符, 0xC0代表关闭E4音符.音符数据只占1字节.
 *
 *@state  只用于刚开始的第一次判断:当state为0，则下一个读取的字节一定为时间差数据.时间差数据读取完毕后,state应转为1
 *        当state为1时,则下一个读取的字节一定为音符数据.音符数据读取完毕后,直接读取下一个时间片数据,不必转为0了.
 *        当state为2时,意味着最后一个音符数据也解析完毕,音频回放结束.
 *
 *        结束标志:当读到{0xAA,0XBB}的时候,说明MIDI音频数据结束,结束回放.
 *
 *        因此该规则只能存储一开始设定好的参数和最简单的音符输出控制,不能记录录制过程中更改的参数.
 */

typedef struct{
	MIDI_Parameters param;
	uint8_t Data[Recordable_bytes];
}MyMIDIFile_Record;

typedef struct{
	MIDI_Parameters* param;
	uint8_t state;
	uint8_t* Data;
}MyMIDIFile_Replay;


uint8_t MIDI_Record();
void Replay_Init();
uint16_t Replay_Step(MyMIDIFile_Replay* MyMIDIFile);
void Record_SaveToFlash(MyMIDIFile_Record* MyMIDIFile);

extern MIDI_Parameters ChannelX_MIDI_param;
extern MyMIDIFile_Record ChannelX_MIDI_RecordFile;
extern MyMIDIFile_Replay Channel1_MIDI_ReplayFile;
extern MyMIDIFile_Replay Channel2_MIDI_ReplayFile;
extern MyMIDIFile_Replay Channel3_MIDI_ReplayFile;
extern MyMIDIFile_Replay Channel4_MIDI_ReplayFile;
extern volatile uint16_t ch1_tick;               //通道1的时间差
extern volatile uint16_t ch2_tick;               //通道2的时间差
extern volatile uint16_t ch3_tick;               //通道3的时间差
extern volatile uint16_t ch4_tick;               //通道4的时间差
extern uint16_t write_idx;
extern volatile int time;
extern volatile int record_tick;

#endif /* INC_RECORD_H_ */
