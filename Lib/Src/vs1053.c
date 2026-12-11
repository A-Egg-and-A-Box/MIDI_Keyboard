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
    	delay_us(500);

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
