#include "delay.h"

void DWT_Init(void) {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk; // 开启 TRC
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;          // 开启 CYCCNT 计数器
}

//基于 DWT->CYCCNT 忙等，不依赖中断；用前必须先 DWT_Init
void delay_us(uint32_t us) {
    uint32_t startTick = DWT->CYCCNT;
    uint32_t delayTicks = us * (SystemCoreClock / 1000000);
    while ((DWT->CYCCNT - startTick) < delayTicks);
}

//基于 DWT->CYCCNT 忙等，不依赖中断；用前必须先 DWT_Init
void delay_ms(uint32_t ms) {
    uint32_t startTick = DWT->CYCCNT;
    uint32_t delayTicks = ms * (SystemCoreClock / 1000);
    while ((DWT->CYCCNT - startTick) < delayTicks);
}
