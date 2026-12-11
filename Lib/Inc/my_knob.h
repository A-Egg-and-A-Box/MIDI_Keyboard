#ifndef INC_MY_KNOB_H_
#define INC_MY_KNOB_H_

#include "tim.h"

#define hKnob1 &htim2         //编码器1句柄
#define hKnob2 &htim4         //编码器2句柄

typedef void (*KnobCallback)(void);

//一个编码器实例:硬件 + 三个事件回调 + 私有消抖状态
typedef struct Knob {
    TIM_HandleTypeDef *htim;
    GPIO_TypeDef      *btn_port;
    uint16_t           btn_pin;
    KnobCallback on_forward;
    KnobCallback on_backward;
    KnobCallback on_pressed;
    uint8_t  pressed_latched;   //私有,外部不要碰
    uint32_t pressed_tick;
} Knob;

extern Knob knob1, knob2;

void Knob_Init();

void Knob_BindRotate(Knob *self, KnobCallback fwd, KnobCallback back);

void Knob_BindPressed(Knob *self, KnobCallback press);

void Knob_Btn(void);

void Knob_Loop(Knob *hKnob);


#endif /* INC_MY_KNOB_H_ */
