# COM Library

A small UART library in C. It never waits (non-blocking). The main code is portable. All hardware code is in a separate *port* file.

- Ready port: **STM32 (HAL + DMA)**. Tested on STM32F411 (NUCLEO-F411RE, USART2).
- Receive uses a ring buffer. Send uses a copy buffer.
- Optional **RS485** support (one direction pin).
- Easy error reporting with status values. Receive and send have their own status.
- **Hot-plug safe.** You can unplug and plug the cable at any time. The system will not crash or hang. Bad bytes may arrive, so use a CRC in your protocol.
- Wrong usage is caught by asserts. Lost data and dead hardware are always reported.

## Files

| File                  | What it does                                              |
| --------------------- | --------------------------------------------------------- |
| `COM_Lib.c / .h`      | Main code. This is the API you use.                       |
| `COM_Config.h`        | Settings (buffer sizes, assert)                           |
| `COM_Assert.c`        | Assert handler. Prints file, line and reason, then stops. |
| `COM_Port.h`          | List of functions a port must have                        |
| `COM_Port_STM32.c`    | STM32 HAL + DMA port                                      |
| `COM_PortCfg_STM32.h` | STM32 settings (which USART, debug port, RS485 pins)      |
| `COM_Port_PIC.c`      | Empty file for a future PIC port                          |

## Quick setup (STM32)

**1. In CubeMX, for each USART you use:**

- RX DMA: mode **Circular**, Memory Increment **on**, FIFO **off**
- TX DMA: mode **Normal**, Memory Increment **on**, FIFO **off**
- Turn on the USART and DMA interrupts
- Set `USE_HAL_UART_REGISTER_CALLBACKS` to `1` in `stm32f4xx_hal_conf.h`
- **RS485 only:** set the RX pin to **Pull-up**. When the chip is sending, the receiver is off.

**2. In `COM_PortCfg_STM32.h`:** choose your ports, for example `#define COM_USE_USART2 (1U)`.

**3. In `COM_Config.h`:** change the sizes if you need to.

| Setting             | Default | Note                                                                   |
| ------------------- | ------- | ---------------------------------------------------------------------- |
| `COM_RX_BUF_SIZE`   | 512     | Must be a power of 2. It holds up to `size - 1` bytes.                 |
| `COM_TX_BUF_SIZE`   | 256     | Biggest message for one `COM_WriteRequest`                             |
| `COM_TX_TIMEOUT_MS` | 50      | A stuck send is cancelled after this time                              |
| `COM_ASSERT_ENABLE` | 1       | Check for wrong usage                                                  |
| `COM_ASSERT_PRINT`  | 0       | Print the assert text on the debug port that cannot also be a COM port |

> Every port in the `COM_Port_t` list gets its own buffers, even if you do not use it. If RAM is small, remove the ports you do not need.

## API

```
bool     COM_Start(COM_Port_t port);
bool     COM_Reset(COM_Port_t port);

bool     COM_WriteRequest(COM_Port_t port, const void *data, uint16_t size, COM_TxStatus_t *status);
bool     COM_IsWriteDone(COM_Port_t port);

bool     COM_ReadByte(COM_Port_t port, uint8_t *byte, COM_RxStatus_t *status);
bool     COM_Read(COM_Port_t port, uint8_t *buf, uint16_t len, COM_RxStatus_t *status);
uint16_t COM_GetRXCount(COM_Port_t port, COM_RxStatus_t *status);
```

- `status` can be `NULL` if you do not need it.
- `COM_Read` gives all or nothing. It returns `true` only when `len` bytes are ready. `len` must be smaller than `COM_RX_BUF_SIZE`.
- `COM_WriteRequest` copies your data and starts the send. You can reuse your buffer at once.
- `COM_Start` can be called again after an error. After a receive fault it does the same as `COM_Reset`.

### Status

Every receive and send call can give a status (`COM_RxStatus_t` for receive, `COM_TxStatus_t` for send). It tells you what happened **in this call**. Check it when a call returns `false` or `0`.

| Status                     | Used by | Meaning                                                                 | What to do                      |
| -------------------------- | ------- | ----------------------------------------------------------------------- | ------------------------------- |
| `COM_RXSTATUS_OK`          | receive | All good. `false` or `0` just means "no data yet".                      | Nothing                         |
| `COM_RXSTATUS_DATA_LOST`   | receive | The buffer was full. Old data was dropped. Reported **once**.           | Reset your parser               |
| `COM_RXSTATUS_HW_FAULT`    | receive | The receive DMA stopped.                                                | Log it, call `COM_Reset()`      |
| `COM_RXSTATUS_NOT_STARTED` | receive | `COM_Start()` was not called or failed.                                 | Call `COM_Start()`              |
| `COM_TXSTATUS_REQUEST_OK`  | send    | Accepted. The send has started.                                         | Nothing                         |
| `COM_TXSTATUS_BUSY`        | send    | The last message is still being sent.                                   | Try again later                 |
| `COM_TXSTATUS_TIMEOUT`     | send    | The last message was stuck too long (`COM_TX_TIMEOUT_MS`) and was cancelled. **This message was not sent.** | Send again |
| `COM_TXSTATUS_HW_FAULT`    | send    | The port could not start the send.                                      | Log it, try again               |
| `COM_TXSTATUS_NOT_STARTED` | send    | The port was never set up (`COM_Start()` was not called or failed).     | Call `COM_Start()`              |

- With `HW_FAULT` or `NOT_STARTED`, all receive functions return `false` or `0`.
- Send works on its own. A receive fault does not stop sending.
- `COM_IsWriteDone()` returns `true` **once** when the last accepted message has left the chip. You do not have to call it: a new request is accepted anyway.
- `COM_TXSTATUS_IDLE` and `COM_TXSTATUS_DONE` are used only inside the library.

## Example

```c
#include "COM_Lib.h"

#define MY_PORT  COM_PORT_USART2

void App_Init(void)
{
    if(!COM_Start(MY_PORT))
        Log("COM start failed");
}

/* Call this often, for example in the main loop */
void App_Process(void)
{
    COM_RxStatus_t st;
    uint16_t count = COM_GetRXCount(MY_PORT, &st);

    if(st != COM_RXSTATUS_OK)
    {
        if(st == COM_RXSTATUS_DATA_LOST)
        {
            Parser_Reset();                 /* some bytes were dropped */
        }
        else if(st == COM_RXSTATUS_HW_FAULT)
        {
            Log("COM RX hardware fault");
            (void)COM_Reset(MY_PORT);       /* try to recover */
        }
        return;
    }

    if(count == 0U)
        return;                             /* no data and no error */

    uint8_t buf[32];
    uint16_t n = (count < sizeof(buf)) ? count : (uint16_t)sizeof(buf);

    if(COM_Read(MY_PORT, buf, n, NULL))     /* one call for many bytes */
        Parser_Feed(buf, n);                /* your protocol parser */
}

void App_SendAck(void)
{
    static const uint8_t ack[] = { 0xAA, 0x01, 0x55 };
    COM_TxStatus_t ts;

    if(!COM_WriteRequest(MY_PORT, ack, sizeof(ack), &ts))
    {
        if(ts == COM_TXSTATUS_BUSY)
        {
            /* last message is still going out, try again later */
        }
        else if(ts == COM_TXSTATUS_TIMEOUT)
        {
            /* the stuck message was cancelled, send this one again */
        }
        else
        {
            Log("COM TX problem");
        }
    }
}
```

## RS485

In `COM_PortCfg_STM32.h`:

```
#define COM_USART2_RS485_ENABLE  (1U)
#define COM_USART2_DE_PORT       GPIOA
#define COM_USART2_DE_PIN        GPIO_PIN_1
```

One pin controls DE/RE. It goes high before sending and goes low after the last bit is sent.

## Porting to another MCU

1. Copy `COM_Port_STM32.c` and write the functions listed in `COM_Port.h`. You can use DMA or interrupts.
2. Call `COM_OnRxWrap(port)` when the receive position goes back to the start of the buffer.
3. Call `COM_OnTxDone(port)` when the last byte has been sent.
