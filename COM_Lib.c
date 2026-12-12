#include <string.h>
#include "COM_Lib.h"


#define COM_RX_MASK		(COM_RX_BUF_SIZE - 1U)


typedef struct {
	uint8_t rxBuf[COM_RX_BUF_SIZE];
	uint8_t txBuf[COM_TX_BUF_SIZE];
	volatile uint32_t wrapCount;
	uint32_t readWrap;
	uint32_t sampWrap;
	uint16_t readIdx;
	uint16_t writeIdx;
	COM_RxStatus_t rxStatus;
	volatile COM_TxStatus_t txStatus;	/* IDLE / BUSY / DONE, the ISR moves BUSY -> DONE */
	bool isConfig;
	volatile bool isStart;
	bool lostPending;
	bool dummy;							/* tail padding, keeps the STRUCT aligned */
}COM_t;


static COM_t COM_Ports[COM_PORT_COUNT];


static COM_t* COM_GetPort(COM_Port_t portX)
{
	COM_ASSERT(portX < COM_PORT_COUNT, "invalid port");

	return &COM_Ports[portX];
}


static void COM_SetRxStatus(COM_t* c, COM_RxStatus_t status)
{
	c->rxStatus = status;		/* only NOT_START / OK / HW_FAULT are stored, DATA_LOST is one-shot (lostPending) */
}


static void COM_SetTxStatus(COM_t* c, COM_TxStatus_t status)
{
	c->txStatus = status;		/* only IDLE / BUSY / DONE are stored, the other values are only reported by COM_WriteRequest */
}


static COM_TxStatus_t COM_GetTxStatus(const COM_t* c)
{
	return c->txStatus;
}


static void COM_ReportRx(COM_RxStatus_t* out, COM_RxStatus_t status)
{
	if(out != NULL)
		*out = status;
}


static void COM_ReportTx(COM_TxStatus_t* out, COM_TxStatus_t status)
{
	if(out != NULL)
		*out = status;
}


static int32_t COM_Sample(COM_Port_t portX, COM_t* c)
{
	uint32_t currentWrap;
	uint16_t currentIdx;
	bool pendBefore, pendAfter;

	uint32_t irq = COM_Port_CriticalEnter();

	do {
		pendBefore = COM_Port_RxWrapPending(portX);
		currentIdx = COM_Port_RxGetWriteIdx(portX);
		pendAfter  = COM_Port_RxWrapPending(portX);
	} while (!pendBefore && pendAfter);

	currentWrap = c->wrapCount + (pendBefore ? 1U : 0U);
	COM_Port_CriticalExit(irq);
	COM_ASSERT(currentIdx < COM_RX_BUF_SIZE, "port returned invalid write index");

	c->sampWrap = currentWrap;
	c->writeIdx = currentIdx;

	return (int32_t)(currentWrap - c->readWrap);
}


static bool COM_IsOverflow(COM_t* c, int32_t lag)
{
	return (lag >= 2) || (lag == 1 && c->writeIdx >= c->readIdx);
}


static void COM_HandleOverflow(COM_t* c)
{
	c->readIdx = c->writeIdx;
	c->readWrap = c->sampWrap;
	c->lostPending = true;
}


static uint16_t COM_RxCount(const COM_t* c)
{
	return (uint16_t)((c->writeIdx - c->readIdx) & COM_RX_MASK);
}


static bool COM_RxBegin(COM_Port_t portX, COM_t* c)
{
	if(!COM_Port_RxStart(portX))
		return false;

	c->isStart = true;

	return true;
}


static bool COM_RxRestart(COM_Port_t portX, COM_t* c)
{
	c->isStart = false;

	COM_Port_RxStop(portX);

	c->wrapCount = 0U;
	c->readWrap  = 0U;
	c->sampWrap  = 0U;
	c->readIdx   = 0U;
	c->writeIdx  = 0U;

	return COM_RxBegin(portX, c);
}


static void COM_RxSync(COM_Port_t portX, COM_t* c)
{
	if(!c->isStart)
		return;

	if(!COM_Port_RxIsRunning(portX))
	{
		c->isStart = false;
		COM_SetRxStatus(c, COM_RXSTATUS_HW_FAULT);
		return;
	}

	int32_t lag = COM_Sample(portX, c);

	if(COM_IsOverflow(c, lag))
		COM_HandleOverflow(c);
}


static COM_RxStatus_t COM_GetRxStatus(COM_Port_t portX, COM_t* c)
{
	COM_RxSync(portX, c);

	if(!c->isStart)
		return c->rxStatus;			/* NOT_START or HW_FAULT */

	if(c->lostPending)
	{
		c->lostPending = false;
		return COM_RXSTATUS_DATA_LOST;
	}

	return COM_RXSTATUS_OK;
}


bool COM_Start(COM_Port_t portX)
{
	COM_t* c = COM_GetPort(portX);

	if(!c->isConfig)
	{
		if(!COM_Port_Init(portX, c->rxBuf, (uint16_t)COM_RX_BUF_SIZE))
			return false;

		COM_SetTxStatus(c, COM_TXSTATUS_IDLE);	/* TX state is set once with the port, TX does not depend on RX */
		c->isConfig = true;
	}

	if(c->isStart)
		return true;

	if(c->rxStatus == COM_RXSTATUS_HW_FAULT)	/* second try after a fault */
		return COM_Reset(portX);

	if(!COM_RxBegin(portX, c))
	{
		COM_SetRxStatus(c, COM_RXSTATUS_HW_FAULT);
		return false;
	}

	COM_SetRxStatus(c, COM_RXSTATUS_OK);
	return true;
}


bool COM_Reset(COM_Port_t portX)
{
	COM_t* c = COM_GetPort(portX);

	if(!c->isConfig)
		return false;

	c->lostPending = false;

	if(!COM_RxRestart(portX, c))
	{
		COM_SetRxStatus(c, COM_RXSTATUS_HW_FAULT);
		return false;
	}

	COM_SetRxStatus(c, COM_RXSTATUS_OK);
	return true;
}


bool COM_WriteRequest(COM_Port_t portX, const void *pData, uint16_t size, COM_TxStatus_t* status)
{
	static uint32_t txStartTick[COM_PORT_COUNT];

	COM_ASSERT(pData != NULL, "pData is NULL");
	COM_ASSERT(size > 0U && size <= COM_TX_BUF_SIZE, "invalid TX size");

	COM_t* c = COM_GetPort(portX);

	if(!c->isConfig)			/* only the port initialization is needed, RX state does not matter */
	{
		COM_ReportTx(status, COM_TXSTATUS_NOT_STARTED);
		return false;
	}

	if(COM_GetTxStatus(c) == COM_TXSTATUS_BUSY)
	{
		if((COM_Port_GetTickMs() - txStartTick[portX]) < COM_TX_TIMEOUT_MS)
		{
			COM_ReportTx(status, COM_TXSTATUS_BUSY);
			return false;
		}

		/* Timeout */
		COM_Port_TxAbort(portX);
		COM_SetTxStatus(c, COM_TXSTATUS_IDLE);
		COM_ReportTx(status, COM_TXSTATUS_TIMEOUT);
		return false;
	}

	/* IDLE or DONE here */
	memcpy(c->txBuf, pData, size);
	txStartTick[portX] = COM_Port_GetTickMs();
	COM_SetTxStatus(c, COM_TXSTATUS_BUSY);		/* must be set before the transfer starts, the ISR moves it to DONE */

	if(!COM_Port_TxStart(portX, c->txBuf, size))
	{
		COM_SetTxStatus(c, COM_TXSTATUS_IDLE);
		COM_ReportTx(status, COM_TXSTATUS_HW_FAULT);
		return false;
	}

	COM_ReportTx(status, COM_TXSTATUS_REQUEST_OK);
	return true;
}


bool COM_IsWriteDone(COM_Port_t portX)
{
	COM_t* c = COM_GetPort(portX);

	if(COM_GetTxStatus(c) != COM_TXSTATUS_DONE)
		return false;

	COM_SetTxStatus(c, COM_TXSTATUS_IDLE);		/* one-shot: true only once per finished request */
	return true;
}


bool COM_ReadByte(COM_Port_t portX, uint8_t* byte, COM_RxStatus_t* status)
{
	COM_ASSERT(byte != NULL, "byte is NULL");

	COM_t* c = COM_GetPort(portX);
	COM_RxStatus_t st = COM_GetRxStatus(portX, c);

	COM_ReportRx(status, st);

	if(st != COM_RXSTATUS_OK)
		return false;

	if(c->writeIdx == c->readIdx)
		return false;				/* status: OK -> RX buffer is empty */

	*byte = c->rxBuf[c->readIdx];
	c->readIdx = (c->readIdx + 1U) & COM_RX_MASK;

	if(c->readIdx == 0U)
		c->readWrap++;

	return true;
}


bool COM_Read(COM_Port_t portX, uint8_t* buffer, uint16_t needLen, COM_RxStatus_t* status)
{
	COM_ASSERT(buffer != NULL, "buffer is NULL");
	COM_ASSERT(needLen > 0U && needLen < COM_RX_BUF_SIZE, "invalid length");

	COM_t* c = COM_GetPort(portX);
	COM_RxStatus_t st = COM_GetRxStatus(portX, c);

	COM_ReportRx(status, st);

	if(st != COM_RXSTATUS_OK)
		return false;

	if(COM_RxCount(c) < needLen)
		return false;				/* status: OK -> not enough data yet, nothing consumed */

	if(c->readIdx + needLen <= COM_RX_BUF_SIZE)
	{
		memcpy(buffer, &(c->rxBuf[c->readIdx]), needLen);
	}
	else
	{
		uint16_t tailLen = COM_RX_BUF_SIZE - c->readIdx;
		uint16_t headLen = needLen - tailLen;
		memcpy(buffer, &(c->rxBuf[c->readIdx]), tailLen);
		memcpy(&buffer[tailLen], c->rxBuf, headLen);
	}

	if((uint32_t)c->readIdx + needLen >= COM_RX_BUF_SIZE)
		c->readWrap++;

	c->readIdx = (c->readIdx + needLen) & COM_RX_MASK;
	return true;
}


uint16_t COM_GetRXCount(COM_Port_t portX, COM_RxStatus_t* status)
{
	COM_t* c = COM_GetPort(portX);
	COM_RxStatus_t st = COM_GetRxStatus(portX, c);

	COM_ReportRx(status, st);

	if(st != COM_RXSTATUS_OK)
		return 0U;

	return COM_RxCount(c);
}


void COM_OnTxDone(COM_Port_t p)
{
	COM_t* c = &COM_Ports[p];

	if(COM_GetTxStatus(c) == COM_TXSTATUS_BUSY)		/* a late callback after an abort is ignored */
		COM_SetTxStatus(c, COM_TXSTATUS_DONE);
}


void COM_OnRxWrap(COM_Port_t p)
{
	COM_t* c = &COM_Ports[p];

	if(c->isStart)
		c->wrapCount++;
}
