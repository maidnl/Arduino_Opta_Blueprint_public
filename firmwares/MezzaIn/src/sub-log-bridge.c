/*
 * Copyright (c) 2026 Arduino SA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "sub-log-bridge.h"

#if SUB_LOG_BRIDGE_ENABLED

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>

/* MezzaInSub's zephyr log/console uart (its uart1) is wired to this
 * board's usart3. */
static const struct device *const sub_log_uart = DEVICE_DT_GET(DT_NODELABEL(usart3));
/* This board's own log/console uart. */
static const struct device *const debug_uart = DEVICE_DT_GET(DT_NODELABEL(uart5));

static void sub_log_bridge_isr(const struct device *dev, void *user_data) {
  ARG_UNUSED(user_data);

  uart_irq_update(dev);

  if (!uart_irq_rx_ready(dev)) {
    return;
  }

  uint8_t buf[64];
  int len;

  while ((len = uart_fifo_read(dev, buf, sizeof(buf))) > 0) {
    for (int i = 0; i < len; i++) {
      uart_poll_out(debug_uart, buf[i]);
    }
  }
}

bool sub_log_bridge_setup(void) {
  if (!device_is_ready(sub_log_uart) || !device_is_ready(debug_uart)) {
    return false;
  }

  uart_irq_callback_user_data_set(sub_log_uart, sub_log_bridge_isr, NULL);
  uart_irq_rx_enable(sub_log_uart);

  return true;
}

#endif /* SUB_LOG_BRIDGE_ENABLED */
