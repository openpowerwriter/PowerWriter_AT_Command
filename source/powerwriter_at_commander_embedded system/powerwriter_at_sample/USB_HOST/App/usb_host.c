/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file            : usb_host.c
  * @version         : v1.0_Cube
  * @brief           : This file implements the USB Host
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

#include "usb_host.h"
#include "usbh_core.h"
#include "usbh_cdc.h"

/* USER CODE BEGIN Includes */
#include "powerwriter_at_app.h"
#include "usbh_platform.h"
/* USER CODE END Includes */

/* USER CODE BEGIN PV */
/* Private variables ---------------------------------------------------------*/

/* USER CODE END PV */

/* USER CODE BEGIN PFP */
/* Private function prototypes -----------------------------------------------*/

/* USER CODE END PFP */

/* USB Host core handle declaration */
USBH_HandleTypeDef hUsbHostFS;
ApplicationTypeDef Appli_state = APPLICATION_IDLE;

/*
 * -- Insert your variables declaration here --
 */
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/*
 * user callback declaration
 */
static void USBH_UserProcess(USBH_HandleTypeDef *phost, uint8_t id);

/*
 * -- Insert your external function declaration here --
 */
/* USER CODE BEGIN 1 */
/*
 * Role-managed USB Host entry points. They live inside a USER CODE block so a
 * CubeMX regeneration keeps them; MX_USB_HOST_Init/Process stay generated.
 */
bool powerwriter_at_usb_host_start(void)
{
  if (USBH_Init(&hUsbHostFS, USBH_UserProcess, HOST_FS) != USBH_OK)
  {
    return false;
  }
  if (USBH_RegisterClass(&hUsbHostFS, USBH_CDC_CLASS) != USBH_OK)
  {
    return false;
  }
  if (USBH_Start(&hUsbHostFS) != USBH_OK)
  {
    return false;
  }
  return true;
}

void powerwriter_at_usb_host_stop(void)
{
  /* Free the active CDC class before the core state machine is reset. */
  if (hUsbHostFS.pActiveClass != NULL)
  {
    if (hUsbHostFS.pActiveClass->DeInit != NULL)
    {
      (void)hUsbHostFS.pActiveClass->DeInit(&hUsbHostFS);
    }
    hUsbHostFS.pActiveClass = NULL;
  }
  (void)USBH_Stop(&hUsbHostFS);
  (void)USBH_DeInit(&hUsbHostFS);
  /* Release the HCD so the next PCD/HCD role switch starts from a clean core. */
  if (hUsbHostFS.pData != NULL)
  {
    (void)USBH_LL_DeInit(&hUsbHostFS);
    hUsbHostFS.pData = NULL;
  }
  MX_DriverVbusFS(0U);
}

USBH_HandleTypeDef *powerwriter_at_usb_host_handle(void)
{
  return &hUsbHostFS;
}
/* USER CODE END 1 */

/**
  * Init USB host library. The role manager starts the host on demand from
  * powerwriter_at_app_init()/mode switch; keeping this a no-op prevents a
  * regenerated main.c from starting Host mode before the Device role.
  * @retval None
  */
void MX_USB_HOST_Init(void)
{
}

/*
 * Background task
 */
void MX_USB_HOST_Process(void)
{
  if (hUsbHostFS.pData != NULL)
  {
    /* USB Host Background task */
    USBH_Process(&hUsbHostFS);
  }
}
/*
 * user callback definition
 */
static void USBH_UserProcess  (USBH_HandleTypeDef *phost, uint8_t id)
{
  /* USER CODE BEGIN CALL_BACK_1 */
  powerwriter_at_app_usb_event(id);
  switch(id)
  {
  case HOST_USER_SELECT_CONFIGURATION:
  break;

  case HOST_USER_DISCONNECTION:
  Appli_state = APPLICATION_DISCONNECT;
  break;

  case HOST_USER_CLASS_ACTIVE:
  Appli_state = APPLICATION_READY;
  break;

  case HOST_USER_CONNECTION:
  Appli_state = APPLICATION_START;
  break;

  default:
  break;
  }
  /* USER CODE END CALL_BACK_1 */
}

/**
  * @}
  */

/**
  * @}
  */

