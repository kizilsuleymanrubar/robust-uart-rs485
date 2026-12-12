#ifndef CONFIG_COM_PORTCFG_STM32_H_
#define CONFIG_COM_PORTCFG_STM32_H_



/* ------------------------------------------------------------------------- */
/* STM32 (HAL + DMA) port configuration.                        			 */
/* ------------------------------------------------------------------------- */

#include "usart.h"          /* HAL */
#include "gpio.h"           /* HAL */
#include "COM_Config.h"


#define COM_PORT_USART1             COM_PORT_0
#define COM_PORT_USART2             COM_PORT_1
#define COM_PORT_USART6             COM_PORT_2

#define COM_USE_USART1              (0U)
#define COM_USE_USART2              (1U)
#define COM_USE_USART6              (0U)
#define COM_USART1_HANDLE           (&huart1)
#define COM_USART2_HANDLE           (&huart2)
#define COM_USART6_HANDLE           (&huart6)

#define COM_DBG_NONE                (0U)
#define COM_DBG_USART1              (1U)
#define COM_DBG_USART2              (2U)
#define COM_DBG_USART6              (3U)
#define COM_DBG_PORT                COM_DBG_NONE

#define COM_USART1_RS485_ENABLE     (0U)
#define COM_USART2_RS485_ENABLE     (0U)
#define COM_USART6_RS485_ENABLE     (0U)

#define COM_USART1_DE_PORT          GPIOA
#define COM_USART1_DE_PIN           GPIO_PIN_8
#define COM_USART2_DE_PORT          GPIOA
#define COM_USART2_DE_PIN           GPIO_PIN_1
#define COM_USART6_DE_PORT          GPIOC
#define COM_USART6_DE_PIN           GPIO_PIN_8


#if   (COM_DBG_PORT == COM_DBG_USART1)
  #define COM_DBG_HANDLE            COM_USART1_HANDLE
#elif (COM_DBG_PORT == COM_DBG_USART2)
  #define COM_DBG_HANDLE            COM_USART2_HANDLE
#elif (COM_DBG_PORT == COM_DBG_USART6)
  #define COM_DBG_HANDLE            COM_USART6_HANDLE
#elif (COM_DBG_PORT != COM_DBG_NONE)
  #error "COM_DBG_PORT Invalid"
#endif

#if ((COM_DBG_PORT == COM_DBG_USART1) && (COM_USE_USART1 == 1U)) || \
    ((COM_DBG_PORT == COM_DBG_USART2) && (COM_USE_USART2 == 1U)) || \
    ((COM_DBG_PORT == COM_DBG_USART6) && (COM_USE_USART6 == 1U))
  #error "DBG port cannot be COM port"
#endif

#if (USE_HAL_UART_REGISTER_CALLBACKS != 1U)
  #error "Set USE_HAL_UART_REGISTER_CALLBACKS to 1 in stm32f4xx_hal_conf.h"
#endif


static_assert((COM_USE_USART1 + COM_USE_USART2 + COM_USE_USART6) > 0U, "No active COM port selected");



#endif /* CONFIG_COM_PORTCFG_STM32_H_ */
