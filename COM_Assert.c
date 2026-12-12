#include <stdio.h>
#include "COM_Port.h"


#if (COM_ASSERT_ENABLE == 1U)


void COM_AssertFailed(const char *file, uint32_t line,
                      const char *expr, const char *reason)
{
	(void)COM_Port_CriticalEnter();

#if (COM_ASSERT_PRINT == 1U)
	static char msg[256];

	int len = snprintf(msg, sizeof(msg),
	                   "\r\n[COM ASSERT] %s:%lu\r\n  expr  : %s\r\n  reason: %s\r\n",
	                   file, (unsigned long)line, expr, reason);

	if(len > 0)
	{
		if(len >= (int)sizeof(msg))
			len = (int)sizeof(msg) - 1;

		COM_Port_DbgWrite(msg, (uint16_t)len);
	}
#else
	(void)file;
	(void)line;
	(void)expr;
	(void)reason;
#endif

	for(;;)
		;
}


#endif /* COM_ASSERT_ENABLE */
