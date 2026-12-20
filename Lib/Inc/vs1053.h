/**
 * @file    vs1053.h
 * @brief   VS1053 音频编解码器 SPI 驱动接口
 */

#ifndef INC_VS1053_H_
#define INC_VS1053_H_


#include "delay.h"
#include "stm32f1xx_hal.h"

// VS1053寄存器
#define VS1053_SCI_MODE          0x00
#define VS1053_SCI_STATUS        0x01
#define VS1053_SCI_BASS          0x02
#define VS1053_SCI_CLOCKF        0x03
#define VS1053_REG_DECODETIME    0x04
#define VS1053_REG_AUDATA        0x05
#define VS1053_REG_WRAM          0x06
#define VS1053_REG_WRAMADDR      0x07
#define VS1053_REG_HDAT0         0x08
#define VS1053_REG_HDAT1         0x09
#define VS1053_SCI_VOL           0x0B

// VS1053命令
#define VS1053_SCI_READ          0x03
#define VS1053_SCI_WRITE         0x02


typedef struct {
    SPI_HandleTypeDef *hspi;
    GPIO_TypeDef *cs_port;
    uint16_t cs_pin;
    GPIO_TypeDef *dcs_port;
    uint16_t dcs_pin;
    GPIO_TypeDef *dreq_port;
    uint16_t dreq_pin;
    GPIO_TypeDef *rst_port;
    uint16_t rst_pin;
} VS1053_HandleTypeDef;

extern VS1053_HandleTypeDef hvs1053;

// 函数声明
uint8_t spi2_readwrite(uint8_t Txdata);
void SPI2_setspeed(uint8_t speed);

void VS1053_Init(VS1053_HandleTypeDef *hvs);
void VS1053_Config(void);
void VS1053_Reset(VS1053_HandleTypeDef *hvs);
void VS1053_soft_reset(VS1053_HandleTypeDef *hvs);
void VS1053_WriteRegister(VS1053_HandleTypeDef *hvs, uint8_t reg, uint16_t data);
uint16_t VS1053_ReadRegister(VS1053_HandleTypeDef *hvs, uint8_t reg);
uint8_t VS1053_WaitForDREQ(VS1053_HandleTypeDef *hvs);

/* 芯片级总音量（SCI_VOL）。vol: 0~127，127 = 满输出。
   这是唯一能可靠改变"整机响度"的旋钮——MIDI 的 CC7 在实时 MIDI 补丁下基本听不出效果。 */
void VS1053_SetOutputVolume(VS1053_HandleTypeDef *hvs, uint8_t vol);




#endif /* INC_VS1053_H_ */
