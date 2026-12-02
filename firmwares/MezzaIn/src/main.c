/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "OptaBluePrintCfg.h"
#include "adc-mng.h"
#include "detect-mng.h"
#include "i2c-mng.h"
#include "led.h"
#include "spi-mng.h"
#include "sub-log-bridge.h"
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(mezza_in);

#define ERR_LED_INITIALIZATION (1 << 0)
#define ERR_I2C_INITIALIZATION (1 << 1)
#define ERR_SPI_INITIALIZATION (1 << 2)
#define ERR_ADC_INITIALIZATION (1 << 3)
#define ERR_DETECT_INITIALIZATION (1 << 4)
#define ERR_SUB_LOG_BRIDGE_INITIALIZATION (1 << 5)

static int err_setup = 0;
static bool i2c_reset_requested = false;

/* Called from i2c-mng.c's RESET I2C ADDRESS handler to request going back
 * to the "waiting for address" state, exactly like detect_out/detect_in
 * going low do in handle_i2c_address_change() below. */
void request_i2c_reset(void) { i2c_reset_requested = true; }

/* __________________________________________________________________setup() */
uint32_t setup() {
  uint32_t rv = 0;

  if (!leds_setup()) {
    rv |= ERR_LED_INITIALIZATION;
  }

  if (!i2c_setup()) {
    rv |= ERR_I2C_INITIALIZATION;
  }

  if (!spi_setup()) {
    rv |= ERR_I2C_INITIALIZATION;
  }

  if (!adc_mng_setup()) {
    rv |= ERR_ADC_INITIALIZATION;
  }

  if (!detect_setup()) {
    rv |= ERR_DETECT_INITIALIZATION;
  }

  if (!sub_log_bridge_setup()) {
    rv |= ERR_SUB_LOG_BRIDGE_INITIALIZATION;
  }

  return rv;
}

void reset_address_st() {
  /* stop i2c communication de-initializing perypheral */
  i2c_stop();
  /* visually signal that the device is waiting to get the chance
   * to get an address */
  led_status_wait_for_address();
  /* signal (again) that this device wants an address, exactly like
   * Module::reset() does for the legacy Arduino expansions. */
  set_detect_in(true);
  /* ---- TODO: Verify and remove */
  toggle_detect_out();
  /* wait here untill detect out is high (till other expansion have acquired
   * their own address) */
  while (is_detect_out_low()) {
    LOG_INF("waiting for other devices to get address");
    k_msleep(1);
  }
  /* start i2c with default address */
  i2c_start(OPTA_DEFAULT_SLAVE_I2C_ADDRESS);
  LOG_INF("i2c address default value");
}

void handle_i2c_address_change() {

  if (is_detect_in_low() || is_detect_out_low()) {
    i2c_reset_requested = true;
  }

  i2c_change_address();

  if (!i2c_address_assigned()) {
    led_status_ready_for_address();
    set_detect_in(true);
  } else {
    led_status_has_address();
    set_detect_in(false);
  }
}

/* ___________________________________________________________________main()
 */
int main(void) {
  err_setup = setup();
  LOG_INF("Error setup = %i\n", err_setup);

  reset_address_st();

  leds_start_thread();

  while (1) {
    spi_tx();
    handle_i2c_address_change();
    if (i2c_reset_requested) {
      reset_address_st();
      i2c_reset_requested = false;
    }

    /* Run as fast as possible: main() is the lowest-priority thread
     * (CONFIG_MAIN_THREAD_PRIORITY in prj.conf), so the ADC and LED
     * worker threads always preempt it automatically whenever they have
     * work to do; no sleep is needed here for them to get CPU time. The
     * k_yield() is just a no-cost courtesy to any other same-priority
     * thread that might run here in the future. */
    k_yield();
  }
  return 0;
}
