/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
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
#define LED1_Pin GPIO_PIN_13
#define LED1_GPIO_Port GPIOC
#define CH0_EN_Pin GPIO_PIN_5
#define CH0_EN_GPIO_Port GPIOA
#define CH1_EN_Pin GPIO_PIN_6
#define CH1_EN_GPIO_Port GPIOA
#define CH2_EN_Pin GPIO_PIN_7
#define CH2_EN_GPIO_Port GPIOA
#define I2C_SCL_Pin GPIO_PIN_10
#define I2C_SCL_GPIO_Port GPIOB
#define I2C_SDA_Pin GPIO_PIN_11
#define I2C_SDA_GPIO_Port GPIOB
#define INA226_ALERT_N_Pin GPIO_PIN_12
#define INA226_ALERT_N_GPIO_Port GPIOB
#define UART_TX_Pin GPIO_PIN_9
#define UART_TX_GPIO_Port GPIOA
#define UART_RX_Pin GPIO_PIN_10
#define UART_RX_GPIO_Port GPIOA
#define X3_IN_Pin GPIO_PIN_4
#define X3_IN_GPIO_Port GPIOB
#define X2_IN_Pin GPIO_PIN_5
#define X2_IN_GPIO_Port GPIOB
#define X1_IN_Pin GPIO_PIN_6
#define X1_IN_GPIO_Port GPIOB
#define X0_IN_Pin GPIO_PIN_7
#define X0_IN_GPIO_Port GPIOB
#define WS2812_DIN_Pin GPIO_PIN_8
#define WS2812_DIN_GPIO_Port GPIOB
#define CH3_EN_Pin GPIO_PIN_0
#define CH3_EN_GPIO_Port GPIOB
#define BUZZER_Pin GPIO_PIN_1
#define BUZZER_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
