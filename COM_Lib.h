#ifndef COM_LIB_H_
#define COM_LIB_H_



#include "COM_Port.h"


typedef enum {
	COM_RXSTATUS_NOT_STARTED = 0,
	COM_RXSTATUS_OK,
	COM_RXSTATUS_DATA_LOST,
	COM_RXSTATUS_HW_FAULT
} COM_RxStatus_t;


typedef enum {
	COM_TXSTATUS_IDLE = 0,
	COM_TXSTATUS_REQUEST_OK,
	COM_TXSTATUS_BUSY,
	COM_TXSTATUS_DONE,
	COM_TXSTATUS_NOT_STARTED,
	COM_TXSTATUS_TIMEOUT,
	COM_TXSTATUS_HW_FAULT
} COM_TxStatus_t;


bool COM_Start(COM_Port_t portX);
bool COM_Reset(COM_Port_t portX);
bool COM_WriteRequest(COM_Port_t portX, const void *pData, uint16_t size, COM_TxStatus_t* status);
bool COM_IsWriteDone(COM_Port_t portX);

bool     COM_ReadByte(COM_Port_t portX, uint8_t* byte, COM_RxStatus_t* status);
bool     COM_Read(COM_Port_t portX, uint8_t* buffer, uint16_t needLen, COM_RxStatus_t* status);
uint16_t COM_GetRXCount(COM_Port_t portX, COM_RxStatus_t* status);



#endif /* COM_LIB_H_ */
