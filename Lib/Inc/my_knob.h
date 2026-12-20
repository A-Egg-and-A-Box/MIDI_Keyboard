/**
 * @file    my_knob.h
 * @brief   旋转编码器驱动接口（方向与按键事件回调）
 */

#ifndef INC_MY_KNOB_H_
#define INC_MY_KNOB_H_

#include "tim.h"

#define hKnob1 &htim2         /* 编码器 1 定时器句柄 */
#define hKnob2 &htim4         /* 编码器 2 定时器句柄 */

typedef void (*KnobCallback)(void);

/* 一个编码器实例：硬件句柄 + 三类事件回调 + 私有按键消抖状态 */
typedef struct Knob {
    TIM_HandleTypeDef *htim;
    GPIO_TypeDef      *btn_port;
    uint16_t           btn_pin;
    KnobCallback on_forward;
    KnobCallback on_backward;
    KnobCallback on_pressed;
    uint8_t  pressed_latched;   /* 私有：本次按下是否已触发 */
    uint32_t pressed_tick;      /* 私有：按下起始时刻 */
} Knob;

extern Knob knob1, knob2;

void Knob_Init(void);
void Knob_BindRotate(Knob *self, KnobCallback fwd, KnobCallback back);
void Knob_BindPressed(Knob *self, KnobCallback press);
void Knob_Btn(void);
void Knob_Loop(Knob *hKnob);

#endif /* INC_MY_KNOB_H_ */
