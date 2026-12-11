/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define row3_Pin GPIO_PIN_0
#define row3_GPIO_Port GPIOA
#define row2_Pin GPIO_PIN_1
#define row2_GPIO_Port GPIOA
#define row1_Pin GPIO_PIN_2
#define row1_GPIO_Port GPIOA
#define col5_Pin GPIO_PIN_3
#define col5_GPIO_Port GPIOA
#define col4_Pin GPIO_PIN_4
#define col4_GPIO_Port GPIOA
#define col3_Pin GPIO_PIN_5
#define col3_GPIO_Port GPIOA
#define col2_Pin GPIO_PIN_6
#define col2_GPIO_Port GPIOA
#define col1_Pin GPIO_PIN_7
#define col1_GPIO_Port GPIOA
#define XDCS_Pin GPIO_PIN_12
#define XDCS_GPIO_Port GPIOB
#define XCS_Pin GPIO_PIN_8
#define XCS_GPIO_Port GPIOA
#define RST_Pin GPIO_PIN_9
#define RST_GPIO_Port GPIOA
#define DREQ_Pin GPIO_PIN_10
#define DREQ_GPIO_Port GPIOA
#define KnobBtn1_Pin GPIO_PIN_4
#define KnobBtn1_GPIO_Port GPIOB
#define KnobBtn2_Pin GPIO_PIN_5
#define KnobBtn2_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
