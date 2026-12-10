/*
 * Copyright (c) 2026 Arduino SA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "OptaBluePrintCfg.h"
#include "detect-mng.h"
#include "i2c-mng.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(mezza_out);

#define ERR_I2C_INITIALIZATION (1 << 0)
#define ERR_DETECT_INITIALIZATION (1 << 1)

static int err_setup = 0;
static bool i2c_reset_requested = false;

/* Called from bp-msg-table.c's RESET I2C ADDRESS handler to request going
 * back to the "waiting for address" state, exactly like detect_out/detect_in
 * going low do in handle_i2c_address_change() below. */
void request_i2c_reset(void) { i2c_reset_requested = true; }

/* __________________________________________________________________setup() */
uint32_t setup() {
  uint32_t rv = 0;

  if (!i2c_setup()) {
    rv |= ERR_I2C_INITIALIZATION;
  }

  if (!detect_setup()) {
    rv |= ERR_DETECT_INITIALIZATION;
  }

  return rv;
}

void reset_address_st() {
  /* stop i2c communication de-initializing peripheral */
  i2c_stop();
  /* signal (again) that this device wants an address, exactly like
   * Module::reset() does for the legacy Arduino expansions. */
  set_detect_in(true);
  /* ---- TODO: Verify and remove */
  toggle_detect_out();
  /* wait here until detect out is high (till other expansions have acquired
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
    set_detect_in(true);
  } else {
    set_detect_in(false);
  }
}

/* ___________________________________________________________________main()
 */
int main(void) {
  err_setup = setup();
  LOG_INF("Error setup = %i\n", err_setup);

  reset_address_st();

  while (1) {
    handle_i2c_address_change();
    if (i2c_reset_requested) {
      reset_address_st();
      i2c_reset_requested = false;
    }

    k_msleep(1);
  }
  return 0;
}
