/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "adc-mng.h"
#include "i2c-mng.h"
#include "led.h"
#include "spi-mng.h"
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(mezza_in);

#define ERR_LED_INITIALIZATION (1 << 0)
#define ERR_I2C_INITIALIZATION (1 << 1)
#define ERR_SPI_INITIALIZATION (1 << 2)
#define ERR_ADC_INITIALIZATION (1 << 3)

int err_setup = 0;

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

  return rv;
}

void reset_address_st() {
  /* stop i2c communication de-initializing perypheral */
  i2c_stop();
  /* visually signal that the device is waiting to get the chance
   * to get an address */
  led_status_wait_for_address();
  /* ---- TODO: Verify and remove */
  toggle_detect_out();
  /* wait here untill detect out is high (till other expansion have acquired
   * their own address) */
  LOG_INF("waiting for other devices to get address");
  while (is_detect_out_low()) {
  }
  /* start i2c with default address */
  i2c_setup();
  LOG_INF("i2c address default value");
}

void handle_i2c_address_change() {}

/* ___________________________________________________________________main()
 */
int main(void) {
  err_setup = setup();

  leds_start_thread();

  int led = 0;
  int prev = -1;
  while (1) {

    led_on(led);
    led_off(prev);

    prev = led;

    led++;
    if (led >= 10)
      led = 0;

    spi_tx();
    i2c_mng_process();

    k_msleep(1000);
  }
  return 0;
}
