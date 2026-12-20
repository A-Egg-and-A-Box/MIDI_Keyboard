/**
 * @file    delay.c
 * @brief   基于 DWT->CYCCNT 的微秒/毫秒忙等延时实现
 */

#include "delay.h"

void DWT_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk; /* 开启追踪单元 */
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;            /* 开启周期计数器 */
}

void delay_us(uint32_t us)
{
    uint32_t startTick = DWT->CYCCNT;
    uint32_t delayTicks = us * (SystemCoreClock / 1000000);
    while ((DWT->CYCCNT - startTick) < delayTicks) {
    }
}

void delay_ms(uint32_t ms)
{
    uint32_t startTick = DWT->CYCCNT;
    uint32_t delayTicks = ms * (SystemCoreClock / 1000);
    while ((DWT->CYCCNT - startTick) < delayTicks) {
    }
}
