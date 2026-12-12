#ifndef COM_CONFIG_H_
#define COM_CONFIG_H_


/* ------------------------------------------------------------------------- */
/*  Generic (portable) settings. Hardware specific settings (which USART,    */
/*  HAL handles, DBG port, RS485 DE pins) live in the port's own     		 */
/*  CFG file, e.g. COM_PortCfg_STM32.h.                                      */
/* ------------------------------------------------------------------------- */

#include <stdbool.h>
#include <stdint.h>
#include <assert.h>


#define COM_RX_BUF_SIZE             (512U)
#define COM_TX_BUF_SIZE             (256U)
#define COM_TX_TIMEOUT_MS           (50U)

#define COM_ASSERT_ENABLE           (1U)
#define COM_ASSERT_PRINT            (0U)


typedef enum {
	COM_PORT_0,
	COM_PORT_1,
	COM_PORT_2,
	COM_PORT_COUNT
} COM_Port_t;


#if (COM_ASSERT_ENABLE == 1U)
  void COM_AssertFailed(const char *file, uint32_t line,
                        const char *expr, const char *reason)
                        __attribute__((noreturn));

  #define COM_ASSERT(expr, reason) \
      ((expr) ? (void)0U : COM_AssertFailed(__FILE__, (uint32_t)__LINE__, #expr, (reason)))
#else
  #define COM_ASSERT(expr, reason)  ((void)0U)
#endif


static_assert((COM_RX_BUF_SIZE & (COM_RX_BUF_SIZE - 1U)) == 0U, "COM_RX_BUF_SIZE must be power of 2");
static_assert(COM_RX_BUF_SIZE >= 2U && COM_RX_BUF_SIZE <= 32768U, "COM_RX_BUF_SIZE invalid");
static_assert(COM_TX_BUF_SIZE > 0U && COM_TX_BUF_SIZE <= 65535U,  "COM_TX_BUF_SIZE invalid");


#endif /* COM_CONFIG_H_ */
