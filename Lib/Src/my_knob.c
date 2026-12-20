/**
 * @file    my_knob.c
 * @brief   旋转编码器驱动：方向检测、按键消抖与事件回调分发
 */

#include "my_knob.h"
#include "keyboard.h"       /* 复用公共 BtnState 枚举 */

#define KNOB_COUNT 2
#define COUNTER_INIT_VALUE (65535 / 2)   /* 计数从中值起步：大于中值正转，小于中值反转 */
#define BTN_DEBOUNCE_TICKS 10            /* 按键消抖时间 10ms */

Knob knob1 = { .htim = hKnob1, .btn_port = KnobBtn1_GPIO_Port, .btn_pin = KnobBtn1_Pin };
Knob knob2 = { .htim = hKnob2, .btn_port = KnobBtn2_GPIO_Port, .btn_pin = KnobBtn2_Pin };

static Knob *const knobs[KNOB_COUNT] = { &knob1, &knob2 };

static void setCounter(TIM_HandleTypeDef *hKnob, int value)
{
    __HAL_TIM_SET_COUNTER(hKnob, value);
}

static uint32_t getCounter(TIM_HandleTypeDef *hKnob)
{
    return __HAL_TIM_GET_COUNTER(hKnob);
}

static uint32_t getTick(void)
{
    return HAL_GetTick();
}

/* 按钮低电平有效 */
static BtnState getBtnState(const Knob *hknob)
{
    return (HAL_GPIO_ReadPin(hknob->btn_port, hknob->btn_pin) == GPIO_PIN_RESET)
               ? Pressed
               : Unpressed;
}

void Knob_BindRotate(Knob *hKnob, KnobCallback fwd, KnobCallback back)
{
    hKnob->on_forward = fwd;
    hKnob->on_backward = back;
}

void Knob_BindPressed(Knob *hKnob, KnobCallback press)
{
    hKnob->on_pressed = press;
}

void Knob_Init(void)
{
    HAL_TIM_Encoder_Start(hKnob1, TIM_CHANNEL_ALL);
    setCounter(hKnob1, COUNTER_INIT_VALUE);
    HAL_TIM_Encoder_Start(hKnob2, TIM_CHANNEL_ALL);
    setCounter(hKnob2, COUNTER_INIT_VALUE);
}

/**
 * @brief 编码器按钮消抖与单击检测
 * @note  同一时刻只响应一个按钮（knob1 优先），松开后清除锁定状态。
 */
void Knob_Btn(void)
{
    Knob *active_knob = NULL;

    for (uint8_t i = 0; i < KNOB_COUNT; i++) {
        if (getBtnState(knobs[i]) == Pressed) {
            active_knob = knobs[i];
            break;
        }
    }

    if (active_knob != NULL) {
        if (active_knob->pressed_tick == 0) {
            active_knob->pressed_tick = getTick();
        } else if (!active_knob->pressed_latched &&
                   (getTick() - active_knob->pressed_tick) > BTN_DEBOUNCE_TICKS) {
            active_knob->pressed_latched = 1;
            if (active_knob->on_pressed != NULL) {
                active_knob->on_pressed();
            }
        }
    } else {
        for (uint8_t i = 0; i < KNOB_COUNT; i++) {
            knobs[i]->pressed_tick = 0;
            knobs[i]->pressed_latched = 0;
        }
    }
}

/**
 * @brief 读取编码器相对位移并触发正向/反向回调
 * @note  每次读取后将计数器复位到中值，因此一次旋转只触发一步。
 */
void Knob_Loop(Knob *hKnob)
{
    uint32_t counter = getCounter(hKnob->htim);

    if (counter > COUNTER_INIT_VALUE) {
        if (hKnob->on_forward != NULL) {
            hKnob->on_forward();
        }
    } else if (counter < COUNTER_INIT_VALUE) {
        if (hKnob->on_backward != NULL) {
            hKnob->on_backward();
        }
    }
    setCounter(hKnob->htim, COUNTER_INIT_VALUE);
}
