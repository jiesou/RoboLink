/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : usb_device.c
  * @version        : v2.0_Cube
  * @brief          : This file implements the USB Device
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

/* Includes ------------------------------------------------------------------*/

#include "usb_device.h"
#include "usbd_core.h"
#include "usbd_desc.h"
#include "usbd_cdc.h"
#include "usbd_cdc_if.h"

/* USER CODE BEGIN Includes */
#include "usbd_ioreq.h"

/* USER CODE END Includes */

/* USER CODE BEGIN PV */
/* Private variables ---------------------------------------------------------*/

/* USER CODE END PV */

/* USER CODE BEGIN PFP */
/* Private function prototypes -----------------------------------------------*/

/* USER CODE END PFP */

/* USB Device Core handle declaration. */
USBD_HandleTypeDef hUsbDeviceFS;

/*
 * -- Insert your variables declaration here --
 */
/* USER CODE BEGIN 0 */
static uint8_t (*cdc_setup)(USBD_HandleTypeDef *, USBD_SetupReqTypedef *);

static uint8_t *webusb_bos(USBD_SpeedTypeDef speed, uint16_t *length)
{
  (void)speed;
  static uint8_t bos[] = {
    5, USB_DESC_TYPE_BOS, 29, 0, 1,
    24, 0x10, 0x05, 0,
    0x38, 0xb6, 0x08, 0x34, 0xa9, 0x09, 0xa0, 0x47,
    0x8b, 0xfd, 0xa0, 0x76, 0x88, 0x15, 0xb6, 0x65,
    0, 1, 1, 1  /* WebUSB 1.0, vendor request 1, landing page 1 */
  };
  *length = sizeof(bos);
  return bos;
}

static uint8_t webusb_setup(USBD_HandleTypeDef *dev, USBD_SetupReqTypedef *req)
{
  if (req->bmRequest != 0xc0 || req->bRequest != 1 || req->wIndex != 2 || req->wValue != 1 || !req->wLength)
    return cdc_setup(dev, req);

  static uint8_t url[] = "\x00\x03\x01" ROBOLINK_SITE;
  url[0] = sizeof(url) - 1;
  return USBD_CtlSendData(dev, url, MIN(req->wLength, url[0]));
}

/* USER CODE END 0 */

/*
 * -- Insert your external function declaration here --
 */
/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

/**
  * Init USB device Library, add supported class and start the library
  * @retval None
  */
void MX_USB_DEVICE_Init(void)
{
  /* USER CODE BEGIN USB_DEVICE_Init_PreTreatment */
  uint16_t length;
  uint8_t *device = FS_Desc.GetDeviceDescriptor(USBD_SPEED_FULL, &length);
  device[2] = 0x10; /* bcdUSB 2.10 enables BOS discovery */
  uint8_t *config = USBD_CDC.GetFSConfigDescriptor(&length);
  config[6] = USBD_IDX_CONFIG_STR;
  config[config[0] + 8] = USBD_IDX_INTERFACE_STR;
  FS_Desc.GetBOSDescriptor = webusb_bos;
  if (!cdc_setup) cdc_setup = USBD_CDC.Setup;
  USBD_CDC.Setup = webusb_setup;

  /* D+ 的 1.5k 上拉是硬连的，复位后主机看不到断开，必须主动拉低 D+ 制造一次断开 */
  GPIO_InitTypeDef gpio = {0};
  __HAL_RCC_GPIOA_CLK_ENABLE();
  gpio.Pin = GPIO_PIN_12;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &gpio);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_12, GPIO_PIN_RESET);
  HAL_Delay(2);
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &gpio);
  /* USER CODE END USB_DEVICE_Init_PreTreatment */

  /* Init Device Library, add supported class and start the library. */
  if (USBD_Init(&hUsbDeviceFS, &FS_Desc, DEVICE_FS) != USBD_OK)
  {
    Error_Handler();
  }
  if (USBD_RegisterClass(&hUsbDeviceFS, &USBD_CDC) != USBD_OK)
  {
    Error_Handler();
  }
  if (USBD_CDC_RegisterInterface(&hUsbDeviceFS, &USBD_Interface_fops_FS) != USBD_OK)
  {
    Error_Handler();
  }
  if (USBD_Start(&hUsbDeviceFS) != USBD_OK)
  {
    Error_Handler();
  }

  /* USER CODE BEGIN USB_DEVICE_Init_PostTreatment */

  /* USER CODE END USB_DEVICE_Init_PostTreatment */
}

/**
  * @}
  */

/**
  * @}
  */
