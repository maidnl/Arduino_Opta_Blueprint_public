# I2C Blueprint protocol message handling in MezzaIn

This document describes how the MezzaIn Zephyr application handles the
Blueprint I2C protocol (the same protocol used by the legacy Arduino Opta
Controller/Expansion code in `src/`), and lists every message currently
implemented.

## How it works

The I2C target (slave) side lives in `firmwares/Common/i2c-mng.c`, shared by
every expansion firmware and fully device-agnostic. It is a generic,
table-driven dispatcher:

- `target_write_received()` accumulates incoming bytes into `rx_buffer` as
  the controller writes a message.
- Once the controller either issues a repeated-START to read the answer
  (`target_read_requested()`) or a STOP (`target_stop()`), `do_dispatch()`
  calls `bp_protocol_dispatch()` (`firmwares/Common/protocol-mng.c`, also
  device-agnostic) exactly once per transaction.
- `bp_protocol_dispatch()` looks up the received `{cmd, arg, len}` header in
  `bp_rx_table[]`. If a match is found it calls the associated handler
  function, writing any answer payload to `&tx_buffer[BP_PAYLOAD_START_POS]`
  (the header and CRC are added automatically). If there is no match, a NACK
  is returned.

The handlers and the `bp_rx_table`/`bp_ans_table`/`bp_fn_table` tables
themselves are specific to MezzaIn and live in
`firmwares/MezzaIn/src/bp-msg-table.c`, not in the shared `Common/` code:
any other device reusing `i2c-mng.c`/`protocol-mng.c` only needs to supply
its own version of this file. See `i2c-message-handling.md` in this same
directory for a full call-by-call walk-through.

Adding a new message requires:

1. A handler function `int handler(const uint8_t *rx, uint8_t *ans_payload)`
   in `bp-msg-table.c`.
2. A row in `bp_fn_table[]` (indexed by a new `FN_*` enum value) pointing at
   the handler.
3. If the message has an answer, a row in `bp_ans_table[]` (indexed by a new
   `ANS_*` enum value) with `{BP_ANS_GET/SET, ans_arg, ans_len}`.
4. A row in `bp_rx_table[]` with `{cmd, arg, len, ans_idx, fn_idx}` (use
   `BP_NO_ANSWER` for `ans_idx` when there is no answer).

All MezzaIn-specific `ARG_`/`LEN_`/`ANS_` defines live in
`firmwares/MezzaIn/src/MezzaInProtocol.h`, kept separate from
`bp-msg-table.c` so the message catalogue is easy to review on its own.
Whenever a new message has the same meaning as an existing legacy Opta
message (see `src/OptaDigitalProtocol.h`, `src/OptaAnalogProtocol.h`,
`src/OptaModuleProtocol.h`), it reuses that message's `ARG`/`LEN` values
instead of inventing new ones, so existing controller-side code/tools stay
compatible. New `ARG` values are only introduced when no equivalent message
existed before (currently `0x41`-`0x46`).

## Messages

### SET I2C ADDRESS

- `ARG_ADDRESS` (`OptaModuleProtocol.h`), SET, 1 byte payload (new address).
- No answer. The address change is deferred to `i2c_change_address()` (called
  from the main loop), since re-registering the I2C target can't safely
  happen from the I2C driver's ISR.

### GET I2C ADDRESS AND TYPE

- `ARG_ADDRESS_AND_TYPE` (`OptaModuleProtocol.h`), GET, no payload.
- Answer: current I2C address (1 byte) + expansion type (1 byte, currently a
  placeholder, see `OPTA_CONTROLLER_CUSTOM_MIN_TYPE`).

### GET VOLTAGE ADC / GET ALL VOLTAGE ADC

- Reuse `ARG_OD_GET_ANALOG_INPUT` / `ARG_OD_GET_ALL_ANALOG_INPUTS` from
  OptaDigital (same meaning: read one, or all, analog/voltage input
  channels).
- Source: `adc_mng_get_snapshot()` (`adc-mng.h`), `ADC_MNG_NUM_CHANNELS` (10)
  channels, in PA0..PA7, PB0, PB1 order.
- Answer: raw 16 bit ADC value(s), little-endian (low byte first), either
  for the requested channel (1 byte channel index as payload) or for all
  channels concatenated.

### GET CURRENT ADC / GET ALL CURRENT ADC

- Reuse `ARG_OA_GET_ADC` / `ARG_OA_GET_ALL_ADC` from OptaAnalog (its generic
  "read ADC channel(s)" message, used here for current-loop readings).
- Source: `spi_mng_get_snapshot()` (`spi-mng.h`), `SPI_MNG_NUM_MEASUREMENTS`
  (8) channels, read from MezzaInSub over SPI.
- Answer: same layout as the voltage ADC messages (raw 16 bit value(s),
  little-endian).

### GET VOLTAGE / GET ALL VOLTAGE

- New `ARG_GET_VOLTAGE` (`0x41`) / `ARG_GET_ALL_VOLTAGE` (`0x42`): no
  existing OptaDigital/OptaAnalog message returns a physical voltage value,
  so new ARG values were used.
- Same source as GET VOLTAGE ADC, converted to volt:
  `voltage = raw_adc_value * 0.002803` (`MEZZAIN_VOLTAGE_ADC_TO_VOLT`,
  derived from `(3.3 / 4095) * 3.4783` for a 12 bit ADC behind a 3.4783x
  input divider).
- Answer layout mirrors OptaAnalog's GET RTD message: single-channel answer
  is channel (1 byte, echoed back) + value (4 byte IEEE-754 float, native
  byte order, via the shared `Float_u` union); the "get all" variant has no
  channel byte, just one float per channel.

### GET CURRENT / GET ALL CURRENT

- New `ARG_GET_CURRENT` (`0x43`) / `ARG_GET_ALL_CURRENT` (`0x44`), same
  rationale as GET VOLTAGE.
- Same source as GET CURRENT ADC, converted to milliampere:
  `current_mA = raw_adc_value * 0.0053724` (`MEZZAIN_CURRENT_ADC_TO_MA_FACTOR`).
- Same answer layout (float) as GET VOLTAGE / GET ALL VOLTAGE.

### GET ALL DIGITAL INPUTS

- Reuses `ARG_OD_GET_DIGITAL_INPUTS` from OptaDigital (same meaning: all
  digital input states compressed into a bit mask).
- Each of the `ADC_MNG_NUM_CHANNELS` voltage ADC channels is converted to
  volt (as in GET VOLTAGE) and compared against a runtime-configurable
  threshold: the channel reads "active" (bit = 1) when its voltage is
  strictly greater than the threshold, "inactive" (bit = 0) otherwise. This
  mirrors the legacy `OptaDigital::update()` threshold logic.
- Answer: 16 bit mask, 2 bytes little-endian (bit _i_ = channel _i_), same
  `ANS_LEN` as OptaDigital's message; only the low 10 bits are ever set.

### GET DIGITAL INPUT

- New `ARG_GET_DIGITAL_INPUT` (`0x45`): neither OptaDigital nor OptaAnalog
  expose a single-channel digital input read (only "get all"), so a new ARG
  value was used.
- Payload: requested channel index (1 byte).
- Answer: channel (1 byte, echoed back) + status (1 byte, 1 = active, 0 =
  inactive), using the same threshold comparison as GET ALL DIGITAL INPUTS.

### SET DIGITAL INPUT THRESHOLD

- New `ARG_SET_DIGITAL_INPUT_THRESHOLD` (`0x46`): a brand new message, not
  handled by any legacy Opta expansion.
- Payload: new threshold, in volt, as a 4 byte IEEE-754 float.
- No answer (mirrors SET I2C ADDRESS). Takes effect immediately for
  subsequent GET (ALL) DIGITAL INPUT(S) messages. Default threshold at boot
  is `5.0 V` (`MEZZAIN_DEFAULT_DIGITAL_INPUT_THRESHOLD_VOLT`).

### RESET I2C ADDRESS

- Reuses `ARG_CONTROLLER_RESET` (`0x01`) from `OptaModuleProtocol.h`, same
  meaning as the legacy `Module::parse_reset_controller()` message.
- Payload: 1 byte, must equal `CONTROLLER_RESET_CODE` (`0x56`) as a safety
  check; the message is silently ignored otherwise.
- No answer. Like `parse_reset_controller()` (which only sets a
  `reset_required` flag, leaving the actual reset work to the main loop),
  the handler only sets a flag: it calls `request_i2c_reset()`
  (`firmwares/MezzaIn/src/main.c`), which sets the same
  `i2c_reset_requested` flag that `handle_i2c_address_change()` already sets
  when `detect_in`/`detect_out` go low. The main loop then calls
  `reset_address_st()`, which stops the I2C target, shows the "waiting for
  address" LED status, and restarts I2C with the default address.

## Summary table

| Message                     | ARG    | Type | Payload                          | Answer                               |
| --------------------------- | ------ | ---- | -------------------------------- | ------------------------------------ |
| SET I2C ADDRESS             | `0x00` | SET  | 1 byte (address)                 | none                                 |
| GET I2C ADDRESS AND TYPE    | varies | GET  | none                             | address (1B) + type (1B)             |
| GET VOLTAGE ADC             | `0x05` | GET  | 1 byte (channel)                 | raw ADC (2B, little-endian)          |
| GET ALL VOLTAGE ADC         | `0x07` | GET  | none                             | raw ADC x10 (2B each, little-endian) |
| GET CURRENT ADC             | `0x0A` | GET  | 1 byte (channel)                 | raw ADC (2B, little-endian)          |
| GET ALL CURRENT ADC         | `0x0B` | GET  | none                             | raw ADC x8 (2B each, little-endian)  |
| GET VOLTAGE                 | `0x41` | GET  | 1 byte (channel)                 | channel (1B) + volt (float, 4B)      |
| GET ALL VOLTAGE             | `0x42` | GET  | none                             | volt x10 (float, 4B each)            |
| GET CURRENT                 | `0x43` | GET  | 1 byte (channel)                 | channel (1B) + mA (float, 4B)        |
| GET ALL CURRENT             | `0x44` | GET  | none                             | mA x8 (float, 4B each)               |
| GET ALL DIGITAL INPUTS      | `0x04` | GET  | none                             | mask (2B, little-endian)             |
| GET DIGITAL INPUT           | `0x45` | GET  | 1 byte (channel)                 | channel (1B) + status (1B)           |
| SET DIGITAL INPUT THRESHOLD | `0x46` | SET  | volt (float, 4B)                 | none                                 |
| RESET I2C ADDRESS           | `0x01` | SET  | 1 byte (`CONTROLLER_RESET_CODE`) | none                                 |

See `firmwares/MezzaIn/src/MezzaInProtocol.h` for the exact `ARG_`/`LEN_`
defines and `firmwares/MezzaIn/src/bp-msg-table.c` for the handler
implementations and dispatch tables.
