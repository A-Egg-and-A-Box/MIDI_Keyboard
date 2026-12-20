/**
 * @file    vs1053_midi.h
 * @brief   VS1053 实时 MIDI 补丁、GI 合成器参数与 MP3 码流缓冲接口
 */

#ifndef INC_VS1053_MIDI_H_
#define INC_VS1053_MIDI_H_

#include "vs1053.h"

void VS1053_MIDI_Init(VS1053_HandleTypeDef *hvs);
void VS1053_MIDI_Raw(VS1053_HandleTypeDef *hvs, uint8_t cmd, uint8_t high, uint8_t low);
void VS1053_MIDI_NoteOn(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t note, uint8_t velocity);
void VS1053_MIDI_NoteOff(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t note, uint8_t velocity);
void VS1053_MIDI_Tick(VS1053_HandleTypeDef *hvs);   /* 补发"最短时长"挡下的 NoteOff，主循环每圈调 */
void VS1053_MIDI_ControlChange (VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t Controller_number, uint8_t Controller_value);

void VS1053_MIDI_SetVolume(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t volume);
void VS1053_MIDI_SetInstrument(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t instrument);
void VS1053_MIDI_SetDamperPedal(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t state);
void VS1053_MIDI_SetModulation(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t modulation_wheel);
void VS1053_MIDI_SetReverb(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t reverberation);
void VS1053_MIDI_SetChorus(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t chorus);
void VS1053_MIDI_SetExpression(VS1053_HandleTypeDef *hvs, uint8_t channel, uint8_t expression);

/* --- 合成器音效全局设置（不走 MIDI CC，直接写芯片寄存器） --- */
/* 混响房间大小：0=关；1~15 写进 WRAM config1(0x1E03) 低 4 位，数字越大空间越大。
   手册：CC91 在实时 MIDI 补丁下不生效，混响只能这样开。切回 MIDI 模式时重铺。 */
void VS1053_SetReverb(VS1053_HandleTypeDef *hvs, uint8_t room);
/* EarSpeaker 空间效果：0=关 1=最少 2=正常 3=强悍（SCI_MODE bit7/bit4） */
void VS1053_SetEarSpeaker(VS1053_HandleTypeDef *hvs, uint8_t mode);

/* --- MP3 解码模式（和实时 MIDI 互斥，切一次要几百毫秒） --- */
void VS1053_Audio_Enter(VS1053_HandleTypeDef *hvs);   /* 复位、不加载 MIDI 补丁 */
void VS1053_Audio_Exit(VS1053_HandleTypeDef *hvs);    /* 重新加载 MIDI 补丁 */
void VS1053_SendData(VS1053_HandleTypeDef *hvs, const uint8_t *buf, uint16_t len);

/* MP3 码流环形缓冲：收和喂解耦。
   原来是在帧处理里直接往 SDI 灌，灌的时候要等 DREQ，一块 240 字节
   最坏卡 7.5×100ms；主循环一停，DMA 接收环（22ms）就溢出丢字节，
   帧被 CRC 扔掉，码流缺一大块，VS1053 失去同步后干脆不解码，
   DREQ 一直低，越等越卡——整条链就是这么崩的。
   现在收帧只往 ring 里拷（微秒级），主循环再按 DREQ 的节奏一点点喂。 */
uint16_t VS1053_Audio_Free(void);                              /* ring 还能塞多少字节 */
uint32_t VS1053_Audio_Consumed(void);                          /* 累计喂进解码器的字节数 */
void     VS1053_Audio_Push(const uint8_t *buf, uint16_t len);  /* 收帧时拷进 ring */
void     VS1053_Audio_Clear(void);                             /* 进出解码模式时清空 */
void     VS1053_Audio_Pump(VS1053_HandleTypeDef *hvs);         /* 主循环每圈喂一点 */

/*
 * 参考音名表，当前未启用
 * 音高和MIDI编号的对应如下,其中(C_1)表示(C-1),(D_1)表示(D-1),以此类推。
#define C_1  0
#define Cis_1 1
#define D_1  2
#define Dis_1 3
#define E_1  4
#define F_1  5
#define Fis_1 6
#define G_1  7
#define Gis_1 8
#define A_1  9
#define Ais_1 10
#define B_1  11

#define C0  12
#define Cis0 13
#define D0  14
#define Dis0 15
#define E0  16
#define F0  17
#define Fis0 18
#define G0  19
#define Gis0 20
#define A0  21    //钢琴的最低音
#define Ais0 22
#define B0  23

#define C1  24
#define Cis1 25
#define D1  26
#define Dis1 27
#define E1  28
#define F1  29
#define Fis1 30
#define G1  31
#define Gis1 32
#define A1  33
#define Ais1 34
#define B1  35

#define C2  36
#define Cis2 37
#define D2  38
#define Dis2 39
#define E2  40
#define F2  41
#define Fis2 42
#define G2  43
#define Gis2 44
#define A2  45
#define Ais2 46
#define B2  47

#define C3  48
#define Cis3 49
#define D3  50
#define Dis3 51
#define E3  52
#define F3  53
#define Fis3 54
#define G3  55
#define Gis3 56
#define A3  57
#define Ais3 58
#define B3  59

#define C4  60            //中央C
#define Cis4 61
#define D4  62
#define Dis4 63
#define E4  64
#define F4  65
#define Fis4 66
#define G4  67
#define Gis4 68
#define A4  69
#define Ais4 70
#define B4  71

#define C5  72
#define Cis5 73
#define D5  74
#define Dis5 75
#define E5  76
#define F5  77
#define Fis5 78
#define G5  79
#define Gis5 80
#define A5  81
#define Ais5 82
#define B5  83

#define C6  84
#define Cis6 85
#define D6  86
#define Dis6 87
#define E6  88
#define F6  89
#define Fis6 90
#define G6  91
#define Gis6 92
#define A6  93
#define Ais6 94
#define B6  95

#define C7  96
#define Cis7 97
#define D7  98
#define Dis7 99
#define E7  100
#define F7  101
#define Fis7 102
#define G7  103
#define Gis7 104
#define A7  105
#define Ais7 106
#define B7  107

#define C8  108      //钢琴的最高音
#define Cis8 109
#define D8  110
#define Dis8 111
#define E8  112
#define F8  113
#define Fis8 114
#define G8  115
#define Gis8 116
#define A8  117
#define Ais8 118
#define B8  119

#define C9  120
#define Cis9 121
#define D9  122
#define Dis9 123
#define E9  124
#define F9  125
#define Fis9 126
#define G9  127
 */

#endif /* INC_VS1053_MIDI_H_ */
