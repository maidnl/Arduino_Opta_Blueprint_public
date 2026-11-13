
#include <stdint.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>

#include "OptaBluePrintCfg.h"

#define BUFFER_SIZE 256

static const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c1));

static uint8_t rx_buffer[OPTA_I2C_BUFFER_DIM];
static uint8_t tx_buffer[OPTA_I2C_BUFFER_DIM];
static uint32_t buffer_idx = 0;

/*
 * Master writing
 */
static int target_write_requested(struct i2c_target_config *config) {
  buffer_idx = 0;
  return 0;
}

/*
 * 2. Write Received: The controller sent a byte of data.
 * Store it in the buffer and increment the index.
 */
static int target_write_received(struct i2c_target_config *config,
                                 uint8_t val) {
  if (buffer_idx < BUFFER_SIZE) {
  }
  return 0; /* Return 0 to ACK the byte, or negative error to NACK */
}

/*
 * 3. Read Requested: The controller wants to read data.
 * Provide the first byte to be sent back.
 */
static int target_read_requested(struct i2c_target_config *config,
                                 uint8_t *val) {
  buffer_idx = 0;
  return 0;
}

/*
 * 4. Read Processed: The controller read a byte and wants another.
 * Provide the next byte in the sequence.
 */
static int target_read_processed(struct i2c_target_config *config,
                                 uint8_t *val) {
  if (buffer_idx < BUFFER_SIZE) {
  } else {
    *val = 0xFF; /* Send dummy data if out of bounds */
  }
  return 0;
}

/*
 * 5. Stop: The controller sent a STOP or RESTART condition.
 * Used to finalize the transaction or signal a worker thread.
 */
static int target_stop(struct i2c_target_config *config) {
  /* Example: k_work_submit(&process_i2c_data_work); */
  return 0;
}

/* Map the callbacks to the target configuration structure */
static const struct i2c_target_callbacks target_callbacks = {
    .write_requested = target_write_requested,
    .read_requested = target_read_requested,
    .write_received = target_write_received,
    .read_processed = target_read_processed,
    .stop = target_stop,
};

static struct i2c_target_config target_config = {
    .address = OPTA_DEFAULT_SLAVE_I2C_ADDRESS,
    .callbacks = &target_callbacks,
};

bool i2c_setup() {
  if (!device_is_ready(i2c_dev)) {
    return false;
  }
  return true;
}

bool i2c_start(uint8_t address) {
  target_config.address = address;

  int ret = i2c_target_register(i2c_dev, &target_config);

  if (ret != 0) {
    return false;
  }
  return true;
}

bool i2c_stop() {
  int ret = i2c_target_unregister(i2c_dev, &target_config);
  if (ret != 0) {
    return false;
  }
  return true;
}
