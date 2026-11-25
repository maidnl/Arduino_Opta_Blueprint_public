
#include <stdint.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "MezzaInProtocol.h"
#include "OptaBluePrintCfg.h"
#include "OptaBlueProtocol.h"
#include "OptaModuleProtocol.h"
#include "adc-mng.h"
#include "detect-mng.h"
#include "i2c-mng.h"
#include "led.h"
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
 * i2c_change_address() (thread context), see the comment in i2c-mng.h. */
static volatile bool address_change_pending;
static uint8_t pending_address;

/* Threshold (volt) above which a voltage ADC channel is reported as an
 * active digital input, see ARG_SET_DIGITAL_INPUT_THRESHOLD. */
static float digital_input_threshold_volt =
    MEZZAIN_DEFAULT_DIGITAL_INPUT_THRESHOLD_VOLT;

/* -------------------------------------------------------------------------- */
/* Blueprint protocol message handlers                                        */
/* -------------------------------------------------------------------------- */

/* SET I2C ADDRESS: no answer is sent back, the address change itself is
 * deferred to i2c_change_address(), see i2c-mng.h. */
static int handle_set_address(const uint8_t *rx, uint8_t *ans_payload) {
  ARG_UNUSED(ans_payload);
  pending_address = rx[BP_PAYLOAD_START_POS];
  address_change_pending = true;
  return 0;
}

/* RESET I2C ADDRESS: mirrors the legacy Module::parse_reset_controller(),
 * which only sets the reset_required flag (the actual reset() work happens
 * elsewhere in the main loop). Here it just sets the i2c_reset_requested
 * flag in main.c (request_i2c_reset()), which main.c's loop already checks
 * to go back to the "waiting for address" state. No answer is sent back.
 * Ignored unless the payload carries the CONTROLLER_RESET_CODE safety
 * byte. */
extern void request_i2c_reset(void);

static int handle_reset_i2c_address(const uint8_t *rx, uint8_t *ans_payload) {
  ARG_UNUSED(ans_payload);
  if (rx[BP_PAYLOAD_START_POS] == CONTROLLER_RESET_CODE) {
    request_i2c_reset();
  }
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

/* GET VOLTAGE ADC: return the 16 bit raw ADC/voltage reading of a single
 * channel, selected by its index in the rx payload (clamped to
 * [0, ADC_MNG_NUM_CHANNELS), mirroring the legacy OptaDigital GET ANALOG
 * INPUT handling of an out-of-range channel). */
static int handle_get_voltage_adc(const uint8_t *rx, uint8_t *ans_payload) {
  uint8_t channel = rx[BP_PAYLOAD_START_POS];
  if (channel >= ADC_MNG_NUM_CHANNELS) {
    channel = 0;
  }

  uint32_t snapshot[ADC_MNG_NUM_CHANNELS];
  adc_mng_get_snapshot(snapshot);

  uint16_t value = (uint16_t)snapshot[channel];
  ans_payload[0] = (uint8_t)(value & 0xFF);
  ans_payload[1] = (uint8_t)((value >> 8) & 0xFF);
  return ANS_LEN_GET_VOLTAGE_ADC;
}

/* GET ALL VOLTAGE ADC: return the 16 bit raw ADC/voltage reading of every
 * channel, in the same PA0..PA7, PB0, PB1 order returned by
 * adc_mng_get_snapshot(). */
static int handle_get_all_voltage_adc(const uint8_t *rx, uint8_t *ans_payload) {
  ARG_UNUSED(rx);

  uint32_t snapshot[ADC_MNG_NUM_CHANNELS];
  adc_mng_get_snapshot(snapshot);

  for (int i = 0; i < ADC_MNG_NUM_CHANNELS; i++) {
    uint16_t value = (uint16_t)snapshot[i];
    ans_payload[2 * i] = (uint8_t)(value & 0xFF);
    ans_payload[2 * i + 1] = (uint8_t)((value >> 8) & 0xFF);
  }
  return ANS_LEN_GET_ALL_VOLTAGE_ADC;
}

/* GET CURRENT ADC: return the 16 bit raw ADC/current reading of a single
 * channel (as received from MezzaInSub over SPI, see spi-mng.h), selected
 * by its index in the rx payload (clamped to [0, SPI_MNG_NUM_MEASUREMENTS),
 * mirroring the legacy OptaDigital GET ANALOG INPUT handling of an
 * out-of-range channel). */
static int handle_get_current_adc(const uint8_t *rx, uint8_t *ans_payload) {
  uint8_t channel = rx[BP_PAYLOAD_START_POS];
  if (channel >= SPI_MNG_NUM_MEASUREMENTS) {
    channel = 0;
  }

  uint32_t snapshot[SPI_MNG_NUM_MEASUREMENTS];
  spi_mng_get_snapshot(snapshot);

  uint16_t value = (uint16_t)snapshot[channel];
  ans_payload[0] = (uint8_t)(value & 0xFF);
  ans_payload[1] = (uint8_t)((value >> 8) & 0xFF);
  return ANS_LEN_GET_CURRENT_ADC;
}

/* GET ALL CURRENT ADC: return the 16 bit raw ADC/current reading of every
 * channel, in the same order returned by spi_mng_get_snapshot(). */
static int handle_get_all_current_adc(const uint8_t *rx, uint8_t *ans_payload) {
  ARG_UNUSED(rx);

  uint32_t snapshot[SPI_MNG_NUM_MEASUREMENTS];
  spi_mng_get_snapshot(snapshot);

  for (int i = 0; i < SPI_MNG_NUM_MEASUREMENTS; i++) {
    uint16_t value = (uint16_t)snapshot[i];
    ans_payload[2 * i] = (uint8_t)(value & 0xFF);
    ans_payload[2 * i + 1] = (uint8_t)((value >> 8) & 0xFF);
  }
  return ANS_LEN_GET_ALL_CURRENT_ADC;
}

/* GET VOLTAGE: return the physical voltage (volt, IEEE-754 float) of a
 * single channel, selected by its index in the rx payload (clamped to
 * [0, ADC_MNG_NUM_CHANNELS)). Mirrors OptaAnalog's GET RTD answer layout:
 * the requested channel is echoed back followed by the float value. */
static int handle_get_voltage(const uint8_t *rx, uint8_t *ans_payload) {
  uint8_t channel = rx[BP_PAYLOAD_START_POS];
  if (channel >= ADC_MNG_NUM_CHANNELS) {
    channel = 0;
  }

  uint32_t snapshot[ADC_MNG_NUM_CHANNELS];
  adc_mng_get_snapshot(snapshot);

  Float_u voltage;
  voltage.value = (float)snapshot[channel] * MEZZAIN_VOLTAGE_ADC_TO_VOLT;

  ans_payload[ANS_GET_VOLTAGE_CHANNEL_POS] = channel;
  for (int i = 0; i < 4; i++) {
    ans_payload[ANS_GET_VOLTAGE_VALUE_POS + i] = voltage.bytes[i];
  }
  return ANS_LEN_GET_VOLTAGE;
}

/* GET ALL VOLTAGE: return the physical voltage (volt, IEEE-754 float) of
 * every channel, in the same PA0..PA7, PB0, PB1 order returned by
 * adc_mng_get_snapshot(). */
static int handle_get_all_voltage(const uint8_t *rx, uint8_t *ans_payload) {
  ARG_UNUSED(rx);

  uint32_t snapshot[ADC_MNG_NUM_CHANNELS];
  adc_mng_get_snapshot(snapshot);

  for (int i = 0; i < ADC_MNG_NUM_CHANNELS; i++) {
    Float_u voltage;
    voltage.value = (float)snapshot[i] * MEZZAIN_VOLTAGE_ADC_TO_VOLT;
    for (int b = 0; b < 4; b++) {
      ans_payload[4 * i + b] = voltage.bytes[b];
    }
  }
  return ANS_LEN_GET_ALL_VOLTAGE;
}

/* GET CURRENT: return the physical current (milliampere, IEEE-754 float) of
 * a single channel (as received from MezzaInSub over SPI, see spi-mng.h),
 * selected by its index in the rx payload (clamped to
 * [0, SPI_MNG_NUM_MEASUREMENTS)). Mirrors OptaAnalog's GET RTD answer
 * layout: the requested channel is echoed back followed by the float
 * value. */
static int handle_get_current(const uint8_t *rx, uint8_t *ans_payload) {
  uint8_t channel = rx[BP_PAYLOAD_START_POS];
  if (channel >= SPI_MNG_NUM_MEASUREMENTS) {
    channel = 0;
  }

  uint32_t snapshot[SPI_MNG_NUM_MEASUREMENTS];
  spi_mng_get_snapshot(snapshot);

  Float_u current;
  current.value = (float)snapshot[channel] / MEZZAIN_CURRENT_ADC_TO_MA_DIVISOR;

  ans_payload[ANS_GET_CURRENT_CHANNEL_POS] = channel;
  for (int i = 0; i < 4; i++) {
    ans_payload[ANS_GET_CURRENT_VALUE_POS + i] = current.bytes[i];
  }
  return ANS_LEN_GET_CURRENT;
}

/* GET ALL CURRENT: return the physical current (milliampere, IEEE-754
 * float) of every channel, in the same order returned by
 * spi_mng_get_snapshot(). */
static int handle_get_all_current(const uint8_t *rx, uint8_t *ans_payload) {
  ARG_UNUSED(rx);

  uint32_t snapshot[SPI_MNG_NUM_MEASUREMENTS];
  spi_mng_get_snapshot(snapshot);

  for (int i = 0; i < SPI_MNG_NUM_MEASUREMENTS; i++) {
    Float_u current;
    current.value = (float)snapshot[i] / MEZZAIN_CURRENT_ADC_TO_MA_DIVISOR;
    for (int b = 0; b < 4; b++) {
      ans_payload[4 * i + b] = current.bytes[b];
    }
  }
  return ANS_LEN_GET_ALL_CURRENT;
}

/* GET ALL DIGITAL INPUTS: return a 16 bit mask (bit i = channel i, 1 =
 * active) built by comparing each voltage ADC channel's physical voltage
 * (see MEZZAIN_VOLTAGE_ADC_TO_VOLT) against digital_input_threshold_volt,
 * mirroring the legacy OptaDigital::update() threshold logic. */
static int handle_get_all_digital_inputs(const uint8_t *rx,
                                         uint8_t *ans_payload) {
  ARG_UNUSED(rx);

  uint32_t snapshot[ADC_MNG_NUM_CHANNELS];
  adc_mng_get_snapshot(snapshot);

  uint16_t mask = 0;
  for (int i = 0; i < ADC_MNG_NUM_CHANNELS; i++) {
    float voltage = (float)snapshot[i] * MEZZAIN_VOLTAGE_ADC_TO_VOLT;
    if (voltage > digital_input_threshold_volt) {
      mask |= (1 << i);
    }
  }

  ans_payload[0] = (uint8_t)(mask & 0xFF);
  ans_payload[1] = (uint8_t)((mask >> 8) & 0xFF);
  return ANS_LEN_GET_ALL_DIGITAL_INPUTS;
}

/* GET DIGITAL INPUT: return the active/inactive status of a single voltage
 * ADC channel, selected by its index in the rx payload (clamped to
 * [0, ADC_MNG_NUM_CHANNELS)), against digital_input_threshold_volt. */
static int handle_get_digital_input(const uint8_t *rx, uint8_t *ans_payload) {
  uint8_t channel = rx[BP_PAYLOAD_START_POS];
  if (channel >= ADC_MNG_NUM_CHANNELS) {
    channel = 0;
  }

  uint32_t snapshot[ADC_MNG_NUM_CHANNELS];
  adc_mng_get_snapshot(snapshot);

  float voltage = (float)snapshot[channel] * MEZZAIN_VOLTAGE_ADC_TO_VOLT;

  ans_payload[ANS_GET_DIGITAL_INPUT_CHANNEL_POS] = channel;
  ans_payload[ANS_GET_DIGITAL_INPUT_STATUS_POS] =
      (voltage > digital_input_threshold_volt) ? 1 : 0;
  return ANS_LEN_GET_DIGITAL_INPUT;
}

/* SET DIGITAL INPUT THRESHOLD: no answer is sent back (mirrors SET
 * ADDRESS), the new threshold (volt, IEEE-754 float) takes effect
 * immediately for subsequent GET (ALL) DIGITAL INPUT(S) messages. */
static int handle_set_digital_input_threshold(const uint8_t *rx,
                                              uint8_t *ans_payload) {
  ARG_UNUSED(ans_payload);

  Float_u threshold;
  for (int i = 0; i < 4; i++) {
    threshold.bytes[i] = rx[BP_PAYLOAD_START_POS + i];
  }
  digital_input_threshold_volt = threshold.value;
  return 0;
}

/* SET LED: bit i (little-endian, 16 bit mask) of the payload sets user LED
 * i's (see led.h, NUM_OF_LEDS of them) on/off state, 1 = on, 0 = off.
 * Mirrors OptaAnalog's SET LED handling (OptaAnalog::parse_set_led() /
 * led_status bitmask), adapted to MezzaIn's wider LED count. Sends back the
 * same 0 byte ACK OptaAnalog's SET LED answers with. */
static int handle_set_led(const uint8_t *rx, uint8_t *ans_payload) {
  ARG_UNUSED(ans_payload);

  uint16_t mask = (uint16_t)rx[BP_PAYLOAD_START_POS] |
                 ((uint16_t)rx[BP_PAYLOAD_START_POS + 1] << 8);

  for (int i = 0; i < NUM_OF_LEDS; i++) {
    if (mask & (1 << i)) {
      led_on(i);
    } else {
      led_off(i);
    }
  }
  return ANS_LEN_SET_LED;
}

/* -------------------------------------------------------------------------- */
/* Blueprint protocol flash tables                                            */
/* -------------------------------------------------------------------------- */

/* One entry per distinct callback (see bp_msg_fn in protocol-mng.h). */
enum {
  FN_SET_ADDRESS,
  FN_GET_ADDRESS_AND_TYPE,
  FN_GET_VOLTAGE_ADC,
  FN_GET_ALL_VOLTAGE_ADC,
  FN_GET_CURRENT_ADC,
  FN_GET_ALL_CURRENT_ADC,
  FN_GET_VOLTAGE,
  FN_GET_ALL_VOLTAGE,
  FN_GET_CURRENT,
  FN_GET_ALL_CURRENT,
  FN_GET_ALL_DIGITAL_INPUTS,
  FN_GET_DIGITAL_INPUT,
  FN_SET_DIGITAL_INPUT_THRESHOLD,
  FN_SET_LED,
  FN_RESET_I2C_ADDRESS,
};

const bp_msg_fn bp_fn_table[] = {
    [FN_SET_ADDRESS] = handle_set_address,
    [FN_GET_ADDRESS_AND_TYPE] = handle_get_address_and_type,
    [FN_GET_VOLTAGE_ADC] = handle_get_voltage_adc,
    [FN_GET_ALL_VOLTAGE_ADC] = handle_get_all_voltage_adc,
    [FN_GET_CURRENT_ADC] = handle_get_current_adc,
    [FN_GET_ALL_CURRENT_ADC] = handle_get_all_current_adc,
    [FN_GET_VOLTAGE] = handle_get_voltage,
    [FN_GET_ALL_VOLTAGE] = handle_get_all_voltage,
    [FN_GET_CURRENT] = handle_get_current,
    [FN_GET_ALL_CURRENT] = handle_get_all_current,
    [FN_GET_ALL_DIGITAL_INPUTS] = handle_get_all_digital_inputs,
    [FN_GET_DIGITAL_INPUT] = handle_get_digital_input,
    [FN_SET_DIGITAL_INPUT_THRESHOLD] = handle_set_digital_input_threshold,
    [FN_SET_LED] = handle_set_led,
    [FN_RESET_I2C_ADDRESS] = handle_reset_i2c_address,
};
const uint8_t bp_fn_table_size = sizeof(bp_fn_table) / sizeof(bp_fn_table[0]);

/* One entry per distinct answer. */
enum {
  ANS_GET_ADDRESS_AND_TYPE,
  ANS_GET_VOLTAGE_ADC,
  ANS_GET_ALL_VOLTAGE_ADC,
  ANS_GET_CURRENT_ADC,
  ANS_GET_ALL_CURRENT_ADC,
  ANS_GET_VOLTAGE,
  ANS_GET_ALL_VOLTAGE,
  ANS_GET_CURRENT,
  ANS_GET_ALL_CURRENT,
  ANS_GET_ALL_DIGITAL_INPUTS,
  ANS_GET_DIGITAL_INPUT,
  ANS_SET_LED,
};

const struct bp_ans_entry bp_ans_table[] = {
    [ANS_GET_ADDRESS_AND_TYPE] = {BP_ANS_GET, ANS_ARG_ADDRESS_AND_TYPE,
                                  ANS_LEN_ADDRESS_AND_TYPE},
    [ANS_GET_VOLTAGE_ADC] = {BP_ANS_GET, ANS_ARG_GET_VOLTAGE_ADC,
                             ANS_LEN_GET_VOLTAGE_ADC},
    [ANS_GET_ALL_VOLTAGE_ADC] = {BP_ANS_GET, ANS_ARG_GET_ALL_VOLTAGE_ADC,
                                 ANS_LEN_GET_ALL_VOLTAGE_ADC},
    [ANS_GET_CURRENT_ADC] = {BP_ANS_GET, ANS_ARG_GET_CURRENT_ADC,
                             ANS_LEN_GET_CURRENT_ADC},
    [ANS_GET_ALL_CURRENT_ADC] = {BP_ANS_GET, ANS_ARG_GET_ALL_CURRENT_ADC,
                                 ANS_LEN_GET_ALL_CURRENT_ADC},
    [ANS_GET_VOLTAGE] = {BP_ANS_GET, ANS_ARG_GET_VOLTAGE, ANS_LEN_GET_VOLTAGE},
    [ANS_GET_ALL_VOLTAGE] = {BP_ANS_GET, ANS_ARG_GET_ALL_VOLTAGE,
                             ANS_LEN_GET_ALL_VOLTAGE},
    [ANS_GET_CURRENT] = {BP_ANS_GET, ANS_ARG_GET_CURRENT, ANS_LEN_GET_CURRENT},
    [ANS_GET_ALL_CURRENT] = {BP_ANS_GET, ANS_ARG_GET_ALL_CURRENT,
                             ANS_LEN_GET_ALL_CURRENT},
    [ANS_GET_ALL_DIGITAL_INPUTS] = {BP_ANS_GET, ANS_ARG_GET_ALL_DIGITAL_INPUTS,
                                    ANS_LEN_GET_ALL_DIGITAL_INPUTS},
    [ANS_GET_DIGITAL_INPUT] = {BP_ANS_GET, ANS_ARG_GET_DIGITAL_INPUT,
                               ANS_LEN_GET_DIGITAL_INPUT},
    [ANS_SET_LED] = {BP_ANS_SET, ANS_ARG_SET_LED, ANS_LEN_SET_LED},
};
const uint8_t bp_ans_table_size =
    sizeof(bp_ans_table) / sizeof(bp_ans_table[0]);

/* One entry per message this firmware understands. */
const struct bp_rx_entry bp_rx_table[] = {
    {BP_CMD_SET, ARG_ADDRESS, LEN_ADDRESS, BP_NO_ANSWER, FN_SET_ADDRESS},
    {BP_CMD_GET, ARG_ADDRESS_AND_TYPE, LEN_ADDRESS_AND_TYPE,
     ANS_GET_ADDRESS_AND_TYPE, FN_GET_ADDRESS_AND_TYPE},
    {BP_CMD_GET, ARG_GET_VOLTAGE_ADC, LEN_GET_VOLTAGE_ADC, ANS_GET_VOLTAGE_ADC,
     FN_GET_VOLTAGE_ADC},
    {BP_CMD_GET, ARG_GET_ALL_VOLTAGE_ADC, LEN_GET_ALL_VOLTAGE_ADC,
     ANS_GET_ALL_VOLTAGE_ADC, FN_GET_ALL_VOLTAGE_ADC},
    {BP_CMD_GET, ARG_GET_CURRENT_ADC, LEN_GET_CURRENT_ADC, ANS_GET_CURRENT_ADC,
     FN_GET_CURRENT_ADC},
    {BP_CMD_GET, ARG_GET_ALL_CURRENT_ADC, LEN_GET_ALL_CURRENT_ADC,
     ANS_GET_ALL_CURRENT_ADC, FN_GET_ALL_CURRENT_ADC},
    {BP_CMD_GET, ARG_GET_VOLTAGE, LEN_GET_VOLTAGE, ANS_GET_VOLTAGE,
     FN_GET_VOLTAGE},
    {BP_CMD_GET, ARG_GET_ALL_VOLTAGE, LEN_GET_ALL_VOLTAGE, ANS_GET_ALL_VOLTAGE,
     FN_GET_ALL_VOLTAGE},
    {BP_CMD_GET, ARG_GET_CURRENT, LEN_GET_CURRENT, ANS_GET_CURRENT,
     FN_GET_CURRENT},
    {BP_CMD_GET, ARG_GET_ALL_CURRENT, LEN_GET_ALL_CURRENT, ANS_GET_ALL_CURRENT,
     FN_GET_ALL_CURRENT},
    {BP_CMD_GET, ARG_GET_ALL_DIGITAL_INPUTS, LEN_GET_ALL_DIGITAL_INPUTS,
     ANS_GET_ALL_DIGITAL_INPUTS, FN_GET_ALL_DIGITAL_INPUTS},
    {BP_CMD_GET, ARG_GET_DIGITAL_INPUT, LEN_GET_DIGITAL_INPUT,
     ANS_GET_DIGITAL_INPUT, FN_GET_DIGITAL_INPUT},
    {BP_CMD_SET, ARG_SET_DIGITAL_INPUT_THRESHOLD,
     LEN_SET_DIGITAL_INPUT_THRESHOLD, BP_NO_ANSWER,
     FN_SET_DIGITAL_INPUT_THRESHOLD},
    {BP_CMD_SET, ARG_SET_LED, LEN_SET_LED, ANS_SET_LED, FN_SET_LED},
    {BP_CMD_SET, ARG_RESET_I2C_ADDRESS, LEN_RESET_I2C_ADDRESS, BP_NO_ANSWER,
     FN_RESET_I2C_ADDRESS},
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
  return true;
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

extern bool is_detect_out_low();

void i2c_change_address() {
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
