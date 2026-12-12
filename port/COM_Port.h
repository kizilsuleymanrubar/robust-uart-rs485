#ifndef COM_PORT_H_
#define COM_PORT_H_


/* ------------------------------------------------------------------------- */
/*  Contract between the portable core (COM_Lib.c) and a port.    			 */
/*                                                                           */
/*  A port (STM32 HAL+DMA, PIC with RX interrupt, ...) implements every      */
/*  COM_Port_* function below and calls the two COM_On* notifications.       */
/*  How the port receives/transmits (DMA or interrupt) is its own business.  */
/* ------------------------------------------------------------------------- */

#include "COM_Config.h"


/* ===================== Core -> Port (port implements) ===================== */
bool COM_Port_Init(COM_Port_t p, uint8_t *rxBuf, uint16_t rxSize);
bool COM_Port_RxStart(COM_Port_t p);
void COM_Port_RxStop(COM_Port_t p);
bool COM_Port_RxIsRunning(COM_Port_t p);
uint16_t COM_Port_RxGetWriteIdx(COM_Port_t p);
bool COM_Port_RxWrapPending(COM_Port_t p);
bool COM_Port_TxStart(COM_Port_t p, const uint8_t *data, uint16_t len);
void COM_Port_TxAbort(COM_Port_t p);
uint32_t COM_Port_GetTickMs(void);
uint32_t COM_Port_CriticalEnter(void);
void COM_Port_CriticalExit(uint32_t state);
void COM_Port_DbgWrite(const char *s, uint16_t len);

/* ===================== Port -> Core (core implements) ===================== */
void COM_OnRxWrap(COM_Port_t p);
void COM_OnTxDone(COM_Port_t p);


#endif /* COM_PORT_H_ */
