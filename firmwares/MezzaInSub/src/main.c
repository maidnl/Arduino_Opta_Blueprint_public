/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "adc-mng.h"
#include "spi-target-mng.h"
#include <stdio.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
/* 1000 msec = 1 sec */
#define SLEEP_TIME_MS 1000

/* The devicetree node identifier for the "led0" alias. */
#define LED0_NODE DT_ALIAS(led0)

/*
 * A build error on this line means your board is unsupported.
 * See the sample documentation for information on how to fix this.
 */
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED0_NODE, gpios);

int main(void) {
  int ret;
  bool led_state = true;

  if (!gpio_is_ready_dt(&led)) {
    return 0;
  }

  ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_ACTIVE);
  if (ret < 0) {
    return 0;
  }

  if (!adc_mng_setup()) {
    return 0;
  }

  spi_target_setup();

  int64_t last_toggle = k_uptime_get();

  while (1) {
    /* Continuously refresh the good/not-good state of every channel; the
     * ADC values themselves are acquired independently, in hardware, by
     * the acquisition thread started in adc_mng_setup(). */
    adc_mng_poll_good_signals();

    int64_t now = k_uptime_get();
    if ((now - last_toggle) >= SLEEP_TIME_MS) {
      ret = gpio_pin_toggle_dt(&led);
      if (ret < 0) {
        return 0;
      }

      led_state = !led_state;
      printf("LED state: %s\n", led_state ? "ON" : "OFF");
      last_toggle = now;
    }

    /* Run as fast as possible: main() is the lowest-priority thread
     * (CONFIG_MAIN_THREAD_PRIORITY in prj.conf), so the ADC acquisition
     * thread always preempts it automatically whenever a conversion
     * completes; no sleep is needed here for it to get CPU time. The
     * k_yield() is just a no-cost courtesy to any other same-priority
     * thread that might run here in the future. */
    k_yield();
  }
  return 0;
}
