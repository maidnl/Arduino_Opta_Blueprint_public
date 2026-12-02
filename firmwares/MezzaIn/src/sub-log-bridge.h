#ifndef MEZZA_IN_SUB_LOG_BRIDGE
#define MEZZA_IN_SUB_LOG_BRIDGE
#include <stdbool.h>

/* DEBUG ONLY: forwards the raw bytes MezzaInSub's zephyr log emits on its
 * uart1 (wired to this board's usart3) to this board's own log/console
 * uart (uart5), so that both boards' logs can be observed on a single
 * serial terminal. Set to 0 to compile the bridge out once debugging of
 * the SPI link between MezzaIn and MezzaInSub is done. */
#define SUB_LOG_BRIDGE_ENABLED 1

#if SUB_LOG_BRIDGE_ENABLED
bool sub_log_bridge_setup(void);
#else
static inline bool sub_log_bridge_setup(void) { return true; }
#endif

#endif
