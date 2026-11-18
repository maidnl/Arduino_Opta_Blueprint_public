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

/* __________________________________________________________________setup() */
uint32_t setup() {
  uint32_t rv = 0;

  if (!leds_ready()) {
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

/* ___________________________________________________________________main() */
int main(void) {
  if (setup()) {
    return 0;
  }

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
