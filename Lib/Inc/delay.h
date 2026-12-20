/**
 * @file    delay.h
 * @brief   DWT 周期计数器微秒/毫秒忙等延时接口
 */

#ifndef INC_DELAY_H_
#define INC_DELAY_H_

#include "stm32f1xx_hal.h"

/* 初始化 DWT 周期计数器（上电后调用一次） */
void DWT_Init(void);

/* 忙等延时，不依赖中断；调用前必须完成 DWT_Init() */
void delay_us(uint32_t us);
void delay_ms(uint32_t ms);

#endif /* INC_DELAY_H_ */
