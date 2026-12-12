/* ------------------------------------------------------------------------- */
/*  STM32 HAL + DMA implementation of the COM port layer         			 */
/*  RX: DMA circular, TX: DMA normal, everything HAL related lives here.     */
/* ------------------------------------------------------------------------- */

#include "COM_Port.h"
#include "COM_PortCfg_STM32.h"

typedef struct {
	UART_HandleTypeDef* pHUART;
	volatile uint32_t*  pNDTR;
	uint8_t*            rxBuf;
	GPIO_TypeDef*       dePort;
	uint16_t            rxSize;
	uint16_t            dePin;
} COM_PortHw_t;

static COM_PortHw_t COM_Hw[COM_PORT_COUNT] = {
#if (COM_USE_USART1 == 1U)
		[COM_PORT_USART1] = {
				.pHUART = COM_USART1_HANDLE,
#if (COM_USART1_RS485_ENABLE == 1U)
				.dePort = COM_USART1_DE_PORT, .dePin = COM_USART1_DE_PIN,
#endif
		},
#endif
#if (COM_USE_USART2 == 1U)
		[COM_PORT_USART2] = {
				.pHUART = COM_USART2_HANDLE,
#if (COM_USART2_RS485_ENABLE == 1U)
				.dePort = COM_USART2_DE_PORT, .dePin = COM_USART2_DE_PIN,
#endif
		},
#endif
#if (COM_USE_USART6 == 1U)
		[COM_PORT_USART6] = {
				.pHUART = COM_USART6_HANDLE,
#if (COM_USART6_RS485_ENABLE == 1U)
				.dePort = COM_USART6_DE_PORT, .dePin = COM_USART6_DE_PIN,
#endif
		},
#endif
};


static inline void COM_DeSet(const COM_PortHw_t* hw)
{
	if(hw->dePort != NULL)
		HAL_GPIO_WritePin(hw->dePort, hw->dePin, GPIO_PIN_SET);
}


static inline void COM_DeClear(const COM_PortHw_t* hw)
{
	if(hw->dePort != NULL)
		HAL_GPIO_WritePin(hw->dePort, hw->dePin, GPIO_PIN_RESET);
}


static uint32_t COM_FindByHandle(const UART_HandleTypeDef* huart)
{
	for(uint32_t i = 0; i < COM_PORT_COUNT; i++)
	{
		if(COM_Hw[i].pHUART == huart)
			return i;
	}

	return COM_PORT_COUNT;
}


static void COM_TxCpltCb(UART_HandleTypeDef* huart)
{
	uint32_t i = COM_FindByHandle(huart);

	if(i < COM_PORT_COUNT)
	{
		COM_DeClear(&COM_Hw[i]);
		COM_OnTxDone((COM_Port_t)i);
	}
}


static void COM_RxCpltCb(UART_HandleTypeDef* huart)
{
	uint32_t i = COM_FindByHandle(huart);

	if(i < COM_PORT_COUNT)
		COM_OnRxWrap((COM_Port_t)i);
}


bool COM_Port_Init(COM_Port_t p, uint8_t *rxBuf, uint16_t rxSize)
{
	COM_PortHw_t* hw = &COM_Hw[p];
	UART_HandleTypeDef* h = hw->pHUART;

	COM_ASSERT(h != NULL, "port not enabled in COM_PortCfg_STM32.h");
	COM_ASSERT(h->hdmarx != NULL, "RX DMA not configured in CubeMX");
	COM_ASSERT(h->hdmarx->Init.Mode == DMA_CIRCULAR, "RX DMA must be circular");
	COM_ASSERT(h->hdmatx != NULL, "TX DMA not configured in CubeMX");
	COM_ASSERT(h->hdmatx->Init.Mode == DMA_NORMAL, "TX DMA must be normal");
	COM_ASSERT(h->hdmarx->Init.MemInc == DMA_MINC_ENABLE, "RX DMA MemInc must be enabled");
	COM_ASSERT(h->hdmatx->Init.MemInc == DMA_MINC_ENABLE, "TX DMA MemInc must be enabled");
	COM_ASSERT(h->hdmarx->Init.FIFOMode == DMA_FIFOMODE_DISABLE, "RX DMA FIFO must be disabled");
	COM_ASSERT(h->hdmatx->Init.FIFOMode == DMA_FIFOMODE_DISABLE, "TX DMA FIFO must be disabled");

	hw->rxBuf  = rxBuf;
	hw->rxSize = rxSize;
	hw->pNDTR  = &(h->hdmarx->Instance->NDTR);

	if(HAL_UART_RegisterCallback(h, HAL_UART_TX_COMPLETE_CB_ID, COM_TxCpltCb) != HAL_OK)
		return false;

	if(HAL_UART_RegisterCallback(h, HAL_UART_RX_COMPLETE_CB_ID, COM_RxCpltCb) != HAL_OK)
		return false;

	COM_DeClear(hw);

	return true;
}


bool COM_Port_RxStart(COM_Port_t p)
{
	COM_PortHw_t* hw = &COM_Hw[p];

	uint32_t state = COM_Port_CriticalEnter();

	HAL_StatusTypeDef st = HAL_UART_Receive_DMA(hw->pHUART, hw->rxBuf, hw->rxSize);

	if(st == HAL_OK)
	{
		__HAL_UART_DISABLE_IT(hw->pHUART, UART_IT_ERR);
		__HAL_UART_DISABLE_IT(hw->pHUART, UART_IT_PE);
	}

	COM_Port_CriticalExit(state);

	return (st == HAL_OK);
}


void COM_Port_RxStop(COM_Port_t p)
{
	(void)HAL_UART_AbortReceive(COM_Hw[p].pHUART);
}


bool COM_Port_RxIsRunning(COM_Port_t p)
{
	return (COM_Hw[p].pHUART->hdmarx->Instance->CR & DMA_SxCR_EN) != 0U;
}


uint16_t COM_Port_RxGetWriteIdx(COM_Port_t p)
{
	const COM_PortHw_t* hw = &COM_Hw[p];

	return (uint16_t)((hw->rxSize - *(hw->pNDTR)) & ((uint32_t)hw->rxSize - 1U));
}


bool COM_Port_RxWrapPending(COM_Port_t p)
{
	DMA_HandleTypeDef* d = COM_Hw[p].pHUART->hdmarx;

	return __HAL_DMA_GET_FLAG(d, __HAL_DMA_GET_TC_FLAG_INDEX(d)) != 0U;
}


bool COM_Port_TxStart(COM_Port_t p, const uint8_t *data, uint16_t len)
{
	COM_PortHw_t* hw = &COM_Hw[p];

	COM_DeSet(hw);

	if(HAL_UART_Transmit_DMA(hw->pHUART, data, len) != HAL_OK)
	{
		COM_DeClear(hw);
		return false;
	}

	return true;
}


void COM_Port_TxAbort(COM_Port_t p)
{
	COM_PortHw_t* hw = &COM_Hw[p];

	COM_DeClear(hw);
	(void)HAL_UART_AbortTransmit(hw->pHUART);
}


uint32_t COM_Port_GetTickMs(void)
{
	return HAL_GetTick();
}


uint32_t COM_Port_CriticalEnter(void)
{
	uint32_t primask = __get_PRIMASK();
	__disable_irq();
	return primask;
}


void COM_Port_CriticalExit(uint32_t state)
{
	__set_PRIMASK(state);
}


void COM_Port_DbgWrite(const char *s, uint16_t len)
{
#if (COM_DBG_PORT != COM_DBG_NONE)
	(void)HAL_UART_Transmit(COM_DBG_HANDLE, (uint8_t *)s, len, HAL_MAX_DELAY);
#else
	(void)s;
	(void)len;
#endif
}
