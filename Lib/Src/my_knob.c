#include "my_knob.h"

#define KNOB_COUNT 2
#define COUNTER_INIT_VALUE 65535/2      // 编码器计数从中间值起步，> 中值正转、< 中值反转，每帧回中，所以只识别相对一步
#define BTN_DEBOUNCE_TICKS 10           // 单位ms


//编码器按钮状态
typedef enum{
	Unpressed,
    Pressed
}BtnState;

Knob knob1 = { .htim = hKnob1, .btn_port = KnobBtn1_GPIO_Port, .btn_pin = KnobBtn1_Pin };    //编码器1
Knob knob2 = { .htim = hKnob2, .btn_port = KnobBtn2_GPIO_Port, .btn_pin = KnobBtn2_Pin };    //编码器2

static Knob *const knobs[KNOB_COUNT] = { &knob1, &knob2 };

//设置定时器计数
static void setCounter(TIM_HandleTypeDef* hKnob, int value){
	__HAL_TIM_SET_COUNTER(hKnob,value);
}

//获取定时器计数
static uint32_t getCounter(TIM_HandleTypeDef* hKnob){
	return __HAL_TIM_GET_COUNTER(hKnob);
}

//获取当前程序运行时间
static uint32_t getTick(){
	return HAL_GetTick();
}


//获取编码器按钮状态
static BtnState getBtnState(const Knob *hknob){
    return (HAL_GPIO_ReadPin(hknob->btn_port, hknob->btn_pin) == GPIO_PIN_RESET) ? Pressed : Unpressed;
}

//
void Knob_BindRotate(Knob *hKnob, KnobCallback fwd, KnobCallback back){
	hKnob->on_forward = fwd;
	hKnob->on_backward = back;
}
void Knob_BindPressed(Knob *hKnob, KnobCallback press){
	hKnob->on_pressed = press;
}

//编码器初始化
void Knob_Init(){
	HAL_TIM_Encoder_Start(hKnob1, TIM_CHANNEL_ALL);
	setCounter(hKnob1, COUNTER_INIT_VALUE);
	HAL_TIM_Encoder_Start(hKnob2, TIM_CHANNEL_ALL);
	setCounter(hKnob2, COUNTER_INIT_VALUE);
}

//编码器按钮状态检测与处理函数,按住一个按钮时按另外一个按钮无效(knob1优先)
void Knob_Btn(void){
    Knob *active_knob = NULL;
    for (uint8_t i = 0; i < KNOB_COUNT; i++){
        if (getBtnState(knobs[i]) == Pressed)
        {
        	active_knob = knobs[i]; break;
        }
    }
    if (active_knob != NULL)
    {
        if (active_knob->pressed_tick == 0)
        {
        	active_knob->pressed_tick = getTick();
        }
        else if (!(active_knob->pressed_latched) &&
        		getTick() - (active_knob->pressed_tick) > BTN_DEBOUNCE_TICKS)
        {
        	active_knob->pressed_latched = 1;
            if (active_knob->on_pressed != NULL)
            {
            	active_knob->on_pressed();
            }
        }
    }
    else
    {
        for (uint8_t i = 0; i < KNOB_COUNT; i++){
            knobs[i]->pressed_tick = 0;
            knobs[i]->pressed_latched = 0;
        }
    }
}

//编码器旋钮状态检测和处理函数
void Knob_Loop(Knob *hKnob){
    uint32_t counter = getCounter(hKnob->htim);
    if (counter > COUNTER_INIT_VALUE){
        if (hKnob->on_forward)
        {
        	hKnob->on_forward();
        }
    }
    else if (counter < COUNTER_INIT_VALUE)
    {
        if (hKnob->on_backward) hKnob->on_backward();
    }
    setCounter(hKnob->htim, COUNTER_INIT_VALUE);
}
