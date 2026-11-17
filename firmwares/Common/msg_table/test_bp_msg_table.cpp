/* -------------------------------------------------------------------------- */
/* FILE NAME:   test_bp_msg_table.cpp
   DESCRIPTION: Host-only (no Arduino/Zephyr dependency) smoke test for the
                flash-table dispatcher prototype in bp_msg_table.h/.c.
                It exercises two realistic cases, combined into the single
                set of global tables a real firmware image would define:
                  1. a MezzaIn-like message with no answer (SET I2C ADDRESS)
                     and one with a fixed-size answer built on the fly (GET
                     I2C ADDRESS AND TYPE), state kept in file-scope statics
                     exactly as firmwares/Common/i2c-mng.c does today (ctx
                     unused, passed as nullptr);
                  2. an OptaDigital-like message with a dynamic-length
                     answer payload (GET DIGITAL INPUTS), state reached
                     through the opaque ctx pointer, as an Arduino/C++
                     expansion would do (single instance reached via a
                     pointer instead of file-scope statics).
                It also exercises the two rejection paths (bad CRC and
                unknown message) exactly as bp_protocol_dispatch() does in
                protocol-mng.c.

                Build & run (from this directory):
                  g++ -std=c++17 -I . -I ../../../src \
                      -o /tmp/bp_msg_table_test \
                      test_bp_msg_table.cpp bp_msg_table.c ../../../src/OptaCrc.cpp
                  /tmp/bp_msg_table_test
   LICENSE:     Copyright (c) 2026 Arduino SA
                This Source Code Form is subject to the terms of the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.                              */
/* -------------------------------------------------------------------------- */

#include "bp_msg_table.h"

#include "OptaBluePrintCfg.h"
#include "OptaBlueProtocol.h"
#include "OptaCrc.h"
#include "OptaModuleProtocol.h"

#include <cassert>
#include <cstdio>
#include <cstring>

/* ========================================================================
 * Case 1: MezzaIn-like usage (state in file-scope statics, ctx unused)
 * ===================================================================== */

static uint8_t current_address = OPTA_DEFAULT_SLAVE_I2C_ADDRESS;
static bool address_change_pending = false;
static uint8_t pending_address = 0;

static int fn_set_address(void *ctx, const uint8_t *rx, uint8_t *ans) {
  (void)ctx;
  (void)ans;
  pending_address = rx[BP_PAYLOAD_START_POS];
  address_change_pending = true;
  return 0;
}

static int fn_get_address_and_type(void *ctx, const uint8_t *rx,
                                    uint8_t *ans) {
  (void)ctx;
  (void)rx;
  ans[0] = current_address;
  ans[1] = OPTA_CONTROLLER_CUSTOM_MIN_TYPE;
  return ANS_LEN_ADDRESS_AND_TYPE;
}

/* ========================================================================
 * Case 2: OptaDigital-like usage (state reached through ctx, dynamic answer)
 * ===================================================================== */

struct FakeDigitalExpansion {
  bool digital_out[8] = {false};
  uint8_t digital_in_snapshot = 0xAB; /* pretend ADC/GPIO snapshot */
};

#define ARG_FAKE_SET_DOUT 0x40
#define LEN_FAKE_SET_DOUT 1
#define ANS_ARG_FAKE_SET_DOUT ARG_FAKE_SET_DOUT
#define ANS_LEN_FAKE_SET_DOUT 0

#define ARG_FAKE_GET_DIN 0x41
#define LEN_FAKE_GET_DIN 0
#define ANS_ARG_FAKE_GET_DIN ARG_FAKE_GET_DIN
#define ANS_LEN_FAKE_GET_DIN 1

static int fn_set_digital(void *ctx, const uint8_t *rx, uint8_t *ans) {
  (void)ans;
  auto *self = static_cast<FakeDigitalExpansion *>(ctx);
  uint8_t value = rx[BP_PAYLOAD_START_POS];
  for (int i = 0; i < 8; i++) {
    self->digital_out[i] = (value & (1 << i)) != 0;
  }
  return 0;
}

static int fn_get_digital(void *ctx, const uint8_t *rx, uint8_t *ans) {
  (void)rx;
  auto *self = static_cast<FakeDigitalExpansion *>(ctx);
  ans[0] = self->digital_in_snapshot;
  return ANS_LEN_FAKE_GET_DIN;
}

/* ========================================================================
 * Global tables: bp_table_dispatch() references these directly, there is
 * only ever one active set per firmware image (or, here, per test binary).
 * ===================================================================== */

enum {
  FN_SET_ADDRESS,
  FN_GET_ADDRESS_AND_TYPE,
  FN_SET_DIGITAL,
  FN_GET_DIGITAL,
};

const bp_msg_fn bp_fn_table[] = {
    /* [FN_SET_ADDRESS]          */ fn_set_address,
    /* [FN_GET_ADDRESS_AND_TYPE] */ fn_get_address_and_type,
    /* [FN_SET_DIGITAL]          */ fn_set_digital,
    /* [FN_GET_DIGITAL]          */ fn_get_digital,
};
const uint8_t bp_fn_table_size = sizeof(bp_fn_table) / sizeof(bp_fn_table[0]);

enum {
  ANS_GET_ADDRESS_AND_TYPE,
  ANS_SET_DIGITAL,
  ANS_GET_DIGITAL,
};

const bp_ans_entry_t bp_ans_table[] = {
    /* [ANS_GET_ADDRESS_AND_TYPE] */
    {BP_ANS_GET, ANS_ARG_ADDRESS_AND_TYPE, ANS_LEN_ADDRESS_AND_TYPE},
    /* [ANS_SET_DIGITAL] */
    {BP_ANS_SET, ANS_ARG_FAKE_SET_DOUT, ANS_LEN_FAKE_SET_DOUT},
    /* [ANS_GET_DIGITAL] */
    {BP_ANS_GET, ANS_ARG_FAKE_GET_DIN, ANS_LEN_FAKE_GET_DIN},
};
const uint8_t bp_ans_table_size =
    sizeof(bp_ans_table) / sizeof(bp_ans_table[0]);

const bp_rx_entry_t bp_rx_table[] = {
    {BP_CMD_SET, ARG_ADDRESS, LEN_ADDRESS, BP_NO_ANSWER, FN_SET_ADDRESS},
    {BP_CMD_GET, ARG_ADDRESS_AND_TYPE, LEN_ADDRESS_AND_TYPE,
     ANS_GET_ADDRESS_AND_TYPE, FN_GET_ADDRESS_AND_TYPE},
    {BP_CMD_SET, ARG_FAKE_SET_DOUT, LEN_FAKE_SET_DOUT, ANS_SET_DIGITAL,
     FN_SET_DIGITAL},
    {BP_CMD_GET, ARG_FAKE_GET_DIN, LEN_FAKE_GET_DIN, ANS_GET_DIGITAL,
     FN_GET_DIGITAL},
};
const uint8_t bp_rx_table_size = sizeof(bp_rx_table) / sizeof(bp_rx_table[0]);

/* ========================================================================
 * Helpers                                                                 */
/* ===================================================================== */

static uint8_t make_set_msg(uint8_t *buf, uint8_t arg, uint8_t payload) {
  buf[BP_CMD_POS] = BP_CMD_SET;
  buf[BP_ARG_POS] = arg;
  buf[BP_LEN_POS] = 1;
  buf[BP_PAYLOAD_START_POS] = payload;
  uint8_t len = BP_HEADER_DIM + 1;
  buf[len] = crc8_calc(buf, len, 0);
  return len + 1;
}

static uint8_t make_get_msg(uint8_t *buf, uint8_t arg) {
  buf[BP_CMD_POS] = BP_CMD_GET;
  buf[BP_ARG_POS] = arg;
  buf[BP_LEN_POS] = 0;
  uint8_t len = BP_HEADER_DIM;
  buf[len] = crc8_calc(buf, len, 0);
  return len + 1;
}

int main() {
  uint8_t rx[32];
  uint8_t tx[32];

  /* --- SET I2C ADDRESS: no answer expected --- */
  uint8_t rx_len = make_set_msg(rx, ARG_ADDRESS, 0x2A);
  int ans_len = bp_table_dispatch(nullptr, rx, rx_len, tx);
  assert(ans_len == 0);
  assert(address_change_pending);
  assert(pending_address == 0x2A);
  printf("[OK] SET I2C ADDRESS: no answer, state applied\n");

  /* --- GET I2C ADDRESS AND TYPE: fixed-size answer built on the fly --- */
  rx_len = make_get_msg(rx, ARG_ADDRESS_AND_TYPE);
  ans_len = bp_table_dispatch(nullptr, rx, rx_len, tx);
  assert(ans_len == BP_PAYLOAD_START_POS + ANS_LEN_ADDRESS_AND_TYPE + 1);
  assert(tx[BP_CMD_POS] == BP_ANS_GET);
  assert(tx[BP_ARG_POS] == ANS_ARG_ADDRESS_AND_TYPE);
  assert(tx[BP_PAYLOAD_START_POS] == current_address);
  assert(tx[BP_PAYLOAD_START_POS + 1] == OPTA_CONTROLLER_CUSTOM_MIN_TYPE);
  assert(crc8_verify(tx[ans_len - 1], tx, ans_len - 1));
  printf("[OK] GET I2C ADDRESS AND TYPE: answer built, CRC valid\n");

  /* --- unknown message: must be rejected (same as a NACK today) --- */
  rx_len = make_get_msg(rx, 0xEE);
  ans_len = bp_table_dispatch(nullptr, rx, rx_len, tx);
  assert(ans_len < 0);
  printf("[OK] unknown message rejected\n");

  /* --- corrupted CRC: must be rejected --- */
  rx_len = make_get_msg(rx, ARG_ADDRESS_AND_TYPE);
  rx[rx_len - 1] ^= 0xFF;
  ans_len = bp_table_dispatch(nullptr, rx, rx_len, tx);
  assert(ans_len < 0);
  printf("[OK] bad CRC rejected\n");

  /* --- OptaDigital-like: state reached through ctx, dynamic answer --- */
  FakeDigitalExpansion exp;
  rx_len = make_set_msg(rx, ARG_FAKE_SET_DOUT, 0b00000101);
  ans_len = bp_table_dispatch(&exp, rx, rx_len, tx);
  assert(ans_len == BP_PAYLOAD_START_POS + 1 /* crc */);
  assert(exp.digital_out[0] && !exp.digital_out[1] && exp.digital_out[2]);
  printf("[OK] SET DIGITAL OUTPUTS: state applied via ctx, ack answer\n");

  exp.digital_in_snapshot = 0x77;
  rx_len = make_get_msg(rx, ARG_FAKE_GET_DIN);
  ans_len = bp_table_dispatch(&exp, rx, rx_len, tx);
  assert(ans_len == BP_PAYLOAD_START_POS + 1 + 1 /* crc */);
  assert(tx[BP_PAYLOAD_START_POS] == 0x77);
  printf("[OK] GET DIGITAL INPUTS: dynamic answer read via ctx\n");

  printf("All tests passed.\n");
  return 0;
}
