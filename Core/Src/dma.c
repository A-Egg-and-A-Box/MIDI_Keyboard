/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    dma.c
  * @brief   This file provides code for the configuration
  *          of all the requested memory to memory DMA transfers.
  ******************************************************************************
  * @attention
  *
  * 说明：与 STM32CubeMX 6.15 启用 USART3_RX DMA 后生成的内容一致。
  * 这里只负责打开 DMA1 的时钟，通道参数在 usart.c 的 HAL_UART_MspInit 里配置。
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "dma.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/*----------------------------------------------------------------------------*/
/* Configure DMA                                                              */
/*----------------------------------------------------------------------------*/

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

/**
  * Enable DMA controller clock
  */
void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Channel3_IRQn interrupt configuration 不启用：
     接收用循环模式 + 主循环轮询 CNDTR，不需要 DMA 中断。 */

}

/* USER CODE BEGIN 2 */

/* USER CODE END 2 */
