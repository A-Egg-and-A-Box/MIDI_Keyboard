/**
 * @file    vs1053.c
 * @brief   VS1053 SPI 寄存器读写、复位与音量控制
 */

#include "vs1053.h"

#include "main.h"
#include "spi.h"

VS1053_HandleTypeDef hvs1053;

// VS1053配置
void VS1053_Config(void){
    hvs1053.hspi = &hspi2;        // 使用SPI2
    hvs1053.cs_port = XCS_GPIO_Port;
    hvs1053.cs_pin = XCS_Pin;
    hvs1053.dcs_port = XDCS_GPIO_Port;
    hvs1053.dcs_pin = XDCS_Pin;
    hvs1053.dreq_port = DREQ_GPIO_Port;
    hvs1053.dreq_pin = DREQ_Pin;
    hvs1053.rst_port = RST_GPIO_Port;
    hvs1053.rst_pin = RST_Pin;
}

//发送和接收一位数据
uint8_t spi2_readwrite(uint8_t Txdata){
	uint8_t Rxdata;
	HAL_SPI_TransmitReceive(hvs1053.hspi,&Txdata,&Rxdata,1,10);
	return Rxdata;
}

//SPI2波特率设置
void SPI2_setspeed(uint8_t speed){
    hspi2.Init.BaudRatePrescaler = speed;
	HAL_SPI_Init(hvs1053.hspi);
}

// 等待DREQ变高,0 = 就绪 / 1 = 超时 (100ms)
uint8_t VS1053_WaitForDREQ(VS1053_HandleTypeDef *hvs) {
	uint32_t TimeOut = 100000U * (SystemCoreClock / 1000000);
	uint32_t startTick = DWT->CYCCNT;
    while (HAL_GPIO_ReadPin(hvs->dreq_port, hvs->dreq_pin) == GPIO_PIN_RESET) {
    	/* 原来是 500us 一轮。VS1053 的 DREQ 通常几十微秒就翻上来，
    	   500us 的轮询间隔等于每块 32 字节白等最多半毫秒，
    	   一块 240 字节就是 7.5 次，光等待就 3.7ms —— MP3 卡顿的主因之一。
    	   探测粒度收到 10us，超时判据仍然按 100ms 走。 */
    	delay_us(10);

    	if ((DWT->CYCCNT - startTick) > TimeOut){
    		return 1;
    	}
    }
    return 0;
}

//软件复位
void VS1053_soft_reset(VS1053_HandleTypeDef *hvs){
    uint8_t retry = 0;
    VS1053_WaitForDREQ(hvs);
    spi2_readwrite(0XFF);

    while (VS1053_ReadRegister(hvs, VS1053_SCI_MODE) != 0x0800){
        VS1053_WriteRegister(hvs, VS1053_SCI_MODE, 0x0804);
        delay_ms(4);
        if (retry++ > 50){
            break;
        }
    }

    //配置Earspeaker为强悍模式(适合MIDI的声音)
    VS1053_WaitForDREQ(hvs);
    VS1053_WriteRegister(hvs, VS1053_SCI_MODE, 0x0890);

    VS1053_WaitForDREQ(hvs);
    retry = 0;

    //时钟配置
    while (VS1053_ReadRegister(hvs, VS1053_SCI_CLOCKF) != 0x9800){
        VS1053_WriteRegister(hvs, VS1053_SCI_CLOCKF, 0x9800);
        if (retry++ > 50){
            return;
        }
    }
    delay_us(10000);
}

// 硬件复位
void VS1053_Reset(VS1053_HandleTypeDef *hvs){
    HAL_GPIO_WritePin(hvs->rst_port, hvs->rst_pin, GPIO_PIN_RESET);
    delay_ms(5);
    HAL_GPIO_WritePin(hvs->dcs_port, hvs->dcs_pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(hvs->cs_port, hvs->cs_pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(hvs->rst_port, hvs->rst_pin, GPIO_PIN_SET);
    VS1053_WaitForDREQ(hvs);
}

// 初始化VS1053
void VS1053_Init(VS1053_HandleTypeDef *hvs){
    // 硬件复位
    VS1053_Reset(hvs);
    //软件复位
    VS1053_soft_reset(hvs);
}

// 写寄存器
void VS1053_WriteRegister(VS1053_HandleTypeDef *hvs, uint8_t reg, uint16_t data){
    VS1053_WaitForDREQ(hvs);

    //实测发现在加载MIDI补丁的时候,更改SPI速率会导致VS1053的DREQ引脚一直为低电平,所以将更改SPI速率过程全部取消掉.
//    SPI2_setspeed(SPI_BAUDRATEPRESCALER_128);                             //频率为36MHZ/128

    HAL_GPIO_WritePin(hvs->dcs_port, hvs->dcs_pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(hvs->cs_port, hvs->cs_pin, GPIO_PIN_RESET);

    uint8_t tx_data[4] = {
        VS1053_SCI_WRITE,
        reg,
        (data >> 8) & 0xFF,
        data & 0xFF
    };

    HAL_SPI_Transmit(hvs->hspi, tx_data, 4, 100);

    HAL_GPIO_WritePin(hvs->cs_port, hvs->cs_pin, GPIO_PIN_SET);
//    SPI2_setspeed(SPI_BAUDRATEPRESCALER_16);
}

// 读寄存器
uint16_t VS1053_ReadRegister(VS1053_HandleTypeDef *hvs, uint8_t reg){
    VS1053_WaitForDREQ(hvs);

//    SPI2_setspeed(SPI_BAUDRATEPRESCALER_64);

    HAL_GPIO_WritePin(hvs->dcs_port, hvs->dcs_pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(hvs->cs_port, hvs->cs_pin, GPIO_PIN_RESET);
    delay_us(500);

    uint8_t tx_data[4] = {VS1053_SCI_READ, reg, 0xFF, 0xFF};
    uint8_t rx_data[4];

    HAL_SPI_TransmitReceive(hvs->hspi, tx_data, rx_data, 4, 1000);

    HAL_GPIO_WritePin(hvs->cs_port, hvs->cs_pin, GPIO_PIN_SET);

//    SPI2_setspeed(SPI_BAUDRATEPRESCALER_16);
    return (rx_data[2] << 8) | rx_data[3];
}

/* 芯片级总音量：写 SCI_VOL(0x0B)。
   寄存器是"衰减值"而非"增益"：0x0000 = 0 dB 最响，0xFEFE = 静音，
   每个刻度 0.5 dB，高字节左声道、低字节右声道。
   为什么要单独做这个：实时 MIDI 补丁下 CC7（通道音量）只影响之后触发的音，
   而且会被 patch 自己的音量包络盖掉，实测几乎听不出变化；CC11（表情）能听见、
   但只能管一个通道。SCI_VOL 在 DAC 之后，全局、立刻、一定有效。 */
void VS1053_SetOutputVolume(VS1053_HandleTypeDef *hvs, uint8_t vol){
    uint8_t atten;
    extern uint8_t Link_AudioMode(void);
    if (vol > 127) vol = 127;
    /* SCI_VOL 是"衰减值"，0.5 dB 一步（手册 8.7.1：0x0000=0 dB 最响，
       0xFEFE≈-127 dB 静音，高字节左声道、低字节右声道）。
       原来按 (127-vol)*2 整个 0~-127 dB 铺满：vol=90 就已经 -37 dB，
       3W 小功放上基本等于没声，所以体感是"90 以下全哑"。
       改成满量程只到 -30 dB（atten 上限 60），滑块整段都能听出变化。
       MP3 解码器模式下再加 10 格（-5 dB）固定余量：最大只到 -5 dB，
       不写 0x0000，避免峰值顶满 DAC 削波；MIDI 模式不加，保持原样。 */
    atten = (uint8_t)(((uint32_t)(127 - vol) * 60U) / 127U);
    if (Link_AudioMode()) atten += 10;
    VS1053_WriteRegister(hvs, VS1053_SCI_VOL, ((uint16_t)atten << 8) | atten);
}
