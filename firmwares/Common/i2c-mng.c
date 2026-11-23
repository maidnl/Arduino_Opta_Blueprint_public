
#include <stdint.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "OptaBluePrintCfg.h"
#include "OptaBlueProtocol.h"
#include "OptaModuleProtocol.h"
#include "detect-mng.h"
#include "i2c-mng.h"
#include "protocol-mng.h"

LOG_MODULE_REGISTER(i2c_mng);

static const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c1));

static uint8_t rx_buffer[OPTA_I2C_BUFFER_DIM];
static uint8_t tx_buffer[OPTA_I2C_BUFFER_DIM];
static uint32_t rx_idx;
static uint32_t tx_idx;
static uint8_t tx_len;
/* Set once the write phase of a transaction has been handed off to
 * bp_protocol_dispatch(), to avoid dispatching it twice (both
 * target_read_requested() and target_stop() may run it, see do_dispatch()). */
static bool dispatched;

/* Current I2C address this device answers to. This is the value reported by
 * the GET I2C ADDRESS AND TYPE message. */
static uint8_t current_address = OPTA_DEFAULT_SLAVE_I2C_ADDRESS;

/* Address change requested via a SET I2C ADDRESS message, applied from
 * i2c_mng_process() (thread context), see the comment in i2c-mng.h. */
static volatile bool address_change_pending;
static uint8_t pending_address;

/* -------------------------------------------------------------------------- */
/* Blueprint protocol message handlers                                        */
/* -------------------------------------------------------------------------- */

/* SET I2C ADDRESS: no answer is sent back, the address change itself is
 * deferred to i2c_mng_process(), see i2c-mng.h. */
static int handle_set_address(const uint8_t *rx, uint8_t *ans_payload) {
  ARG_UNUSED(ans_payload);
  pending_address = rx[BP_PAYLOAD_START_POS];
  address_change_pending = true;
  return 0;
}

/* GET I2C ADDRESS AND TYPE */
static int handle_get_address_and_type(const uint8_t *rx,
                                       uint8_t *ans_payload) {
  ARG_UNUSED(rx);
  ans_payload[0] = current_address;
  /* MezzaIn has no officially pre-assigned expansion type (see
   * AboutCustomExpansionType.md): a custom type would normally be assigned
   * dynamically by the controller via a product-name registration handshake
   * (GET PRODUCT TYPE message), which is not implemented yet. Report the
   * same placeholder value used by the legacy Module class in the meantime. */
  ans_payload[1] = OPTA_CONTROLLER_CUSTOM_MIN_TYPE;
  return ANS_LEN_ADDRESS_AND_TYPE;
}

/* -------------------------------------------------------------------------- */
/* Blueprint protocol flash tables                                            */
/* -------------------------------------------------------------------------- */

/* One entry per distinct callback (see bp_msg_fn in protocol-mng.h). */
enum {
  FN_SET_ADDRESS,
  FN_GET_ADDRESS_AND_TYPE,
};

const bp_msg_fn bp_fn_table[] = {
    [FN_SET_ADDRESS] = handle_set_address,
    [FN_GET_ADDRESS_AND_TYPE] = handle_get_address_and_type,
};
const uint8_t bp_fn_table_size = sizeof(bp_fn_table) / sizeof(bp_fn_table[0]);

/* One entry per distinct answer. */
enum {
  ANS_GET_ADDRESS_AND_TYPE,
};

const struct bp_ans_entry bp_ans_table[] = {
    [ANS_GET_ADDRESS_AND_TYPE] = {BP_ANS_GET, ANS_ARG_ADDRESS_AND_TYPE,
                                  ANS_LEN_ADDRESS_AND_TYPE},
};
const uint8_t bp_ans_table_size =
    sizeof(bp_ans_table) / sizeof(bp_ans_table[0]);

/* One entry per message this firmware understands. */
const struct bp_rx_entry bp_rx_table[] = {
    {BP_CMD_SET, ARG_ADDRESS, LEN_ADDRESS, BP_NO_ANSWER, FN_SET_ADDRESS},
    {BP_CMD_GET, ARG_ADDRESS_AND_TYPE, LEN_ADDRESS_AND_TYPE,
     ANS_GET_ADDRESS_AND_TYPE, FN_GET_ADDRESS_AND_TYPE},
};
const uint8_t bp_rx_table_size = sizeof(bp_rx_table) / sizeof(bp_rx_table[0]);

/* -------------------------------------------------------------------------- */
/* I2C target callbacks                                                       */
/* -------------------------------------------------------------------------- */

/* Dispatch the message currently in rx_buffer (if not already done for this
 * transaction) and prepare tx_buffer/tx_len with the answer, or the NACK
 * sequence if the message could not be handled. Called from the I2C ISR. */
static void do_dispatch(void) {
  if (dispatched) {
    return;
  }
  dispatched = true;

  int ans_len = bp_protocol_dispatch(rx_buffer, (uint8_t)rx_idx, tx_buffer);

  if (ans_len < 0) {
    tx_buffer[0] = BP_NACK_BYTE_0;
    tx_buffer[1] = BP_NACK_BYTE_1;
    tx_len = BP_NACK_ANSWER_LEN;
  } else {
    tx_len = (uint8_t)ans_len;
  }
  tx_idx = 0;
}

/*
 * Master writing
 */
static int target_write_requested(struct i2c_target_config *config) {
  ARG_UNUSED(config);
  rx_idx = 0;
  dispatched = false;
  return 0;
}

/*
 * 2. Write Received: The controller sent a byte of data.
 * Store it in the buffer and increment the index.
 */
static int target_write_received(struct i2c_target_config *config,
                                 uint8_t val) {
  ARG_UNUSED(config);
  if (rx_idx < OPTA_I2C_BUFFER_DIM) {
    rx_buffer[rx_idx++] = val;
  }
  return 0; /* Return 0 to ACK the byte, or negative error to NACK */
}

/*
 * 3. Read Requested: The controller wants to read data.
 * Provide the first byte to be sent back.
 * For GET messages the controller issues a repeated-START (no STOP) between
 * the write and read phases, so the message must be dispatched here (it is
 * too late to wait for target_stop(), which only runs after the read).
 */
static int target_read_requested(struct i2c_target_config *config,
                                 uint8_t *val) {
  ARG_UNUSED(config);
  do_dispatch();
  *val = (tx_idx < tx_len) ? tx_buffer[tx_idx++] : 0xFF;
  return 0;
}

/*
 * 4. Read Processed: The controller read a byte and wants another.
 * Provide the next byte in the sequence.
 */
static int target_read_processed(struct i2c_target_config *config,
                                 uint8_t *val) {
  ARG_UNUSED(config);
  *val = (tx_idx < tx_len) ? tx_buffer[tx_idx++] : 0xFF;
  return 0;
}

/*
 * 5. Stop: The controller sent a STOP or RESTART condition.
 * For SET messages (no answer, no read phase) this is where the message
 * must be dispatched, since target_read_requested() never runs.
 */
static int target_stop(struct i2c_target_config *config) {
  ARG_UNUSED(config);
  do_dispatch();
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

static bool i2c_initialized = false;

bool i2c_setup() {
  if (!device_is_ready(i2c_dev)) {
    return false;
  }
}

bool i2c_start(uint8_t address) {
  target_config.address = address;

  int ret = i2c_target_register(i2c_dev, &target_config);

  if (ret != 0) {
    return false;
  }
  current_address = address;
  i2c_initialized = true;
  return true;
}

bool i2c_stop() {
  if (i2c_initialized) {
    int ret = i2c_target_unregister(i2c_dev, &target_config);
    if (ret != 0) {
      return false;
    }
    i2c_initialized = false;
  }
  return true;
}

extern void is_detect_out_low();

void i2c_mng_process() {
  if (!address_change_pending || is_detect_out_low()) {
    return;
  }
  address_change_pending = false;

  if (!i2c_stop() || !i2c_start(pending_address)) {
    LOG_ERR("failed to apply new I2C address 0x%02x", pending_address);
  }
}

bool i2c_address_assigned() {
  if (current_address != OPTA_DEFAULT_SLAVE_I2C_ADDRESS) {
    return true;
  }
  return false;
}
