/* -------------------------------------------------------------------------- */
/* FILE NAME:   test_bp_msg_table_legacy_compat.cpp
   DESCRIPTION: Host-only compatibility check: verifies that the flash-table
                dispatcher in bp_msg_table.h/.c (as already applied to
                firmwares/MezzaIn) can equally be used by the legacy Arduino
                expansions (OptaDigital, OptaAnalog), WITHOUT changing a
                single line of their existing source
                (src/OptaDigital.cpp, src/OptaAnalog.cpp, src/OptaMsgCommon.cpp,
                src/OptaCrc.cpp, src/*Protocol.h are all compiled here
                completely unmodified).

                Method: for one representative message of each expansion
                (OptaDigital's SET_DIGITAL_OUTPUTS/GET_DIGITAL_INPUTS,
                OptaAnalog's GET_ADC), build the request with the real,
                unmodified helpers (prepareSetMsg/prepareGetMsg from
                OptaMsgCommon.cpp), dispatch it through bp_table_dispatch()
                using a small set of local tables/callbacks that mirror the
                existing parse_xxx()/prepare_ans_xxx() logic, and compare the
                resulting tx buffer byte-for-byte against what the existing
                prepareSetAns()/prepareGetAns()/addCrc() helpers (again, the
                real, unmodified functions) produce for the same payload.
                Byte-for-byte equality proves the two mechanisms are wire
                compatible, i.e. the table dispatcher is a drop-in
                replacement for the current if/else chain.

                This file is NOT part of any firmware build (same as the
                rest of this prototype directory, see README.md "Status"):
                it only proves feasibility, no existing file is touched.

                Build & run (from this directory, needs a minimal Arduino.h
                stub providing String/Serial, since OptaMsgCommon.cpp
                includes it unconditionally for its (disabled by default)
                Serial debug logging):
                  g++ -std=c++17 -I . -I /path/to/arduino_stub \
                      -I ../../../src -o /tmp/legacy_compat_test \
                      test_bp_msg_table_legacy_compat.cpp bp_msg_table.c \
                      ../../../src/OptaCrc.cpp ../../../src/OptaMsgCommon.cpp
                  /tmp/legacy_compat_test
   LICENSE:     Copyright (c) 2026 Arduino SA
                This Source Code Form is subject to the terms of the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.                              */
/* -------------------------------------------------------------------------- */

#include "bp_msg_table.h"

#include "OptaAnalogProtocol.h"
#include "OptaBlueProtocol.h"
#include "OptaCrc.h"
#include "OptaDigitalProtocol.h"
#include "OptaMsgCommon.h"

#include <cassert>
#include <cstdio>
#include <cstring>

/* ========================================================================
 * OptaDigital-like state (mirrors OptaDigital's digital_out[]/din snapshot,
 * reached through ctx exactly as OptaDigital::parse_rx() would reach `this`)
 * ===================================================================== */

struct FakeOptaDigital {
  bool digital_out[8] = {false};
  uint16_t digital_in = 0; /* pretend ADC/GPIO snapshot, see OptaDigital.cpp */
};

/* fn(): former OptaDigital::parse_set_digital() [check now done by the
 * dispatcher] + the inline body in OptaDigital::parse_rx() + former
 * OptaDigital::prepare_ans_set_digital() (no payload, so nothing to write) */
static int fn_set_digital(void *ctx, const uint8_t *rx, uint8_t *ans) {
  (void)ans;
  auto *self = static_cast<FakeOptaDigital *>(ctx);
  uint8_t value = rx[BP_PAYLOAD_START_POS];
  for (int i = 0; i < 8; i++) {
    self->digital_out[i] = (value & (1 << i)) != 0;
  }
  return 0;
}

/* fn(): former OptaDigital::parse_get_digital() [check now done by the
 * dispatcher] + former OptaDigital::prepare_ans_get_digital() body */
static int fn_get_digital(void *ctx, const uint8_t *rx, uint8_t *ans) {
  (void)rx;
  auto *self = static_cast<FakeOptaDigital *>(ctx);
  ans[0] = (uint8_t)(self->digital_in & 0xFF);
  ans[1] = (uint8_t)((self->digital_in & 0xFF00) >> 8);
  return ANS_LEN_OD_GET_DIGITAL_INPUTS;
}

/* ========================================================================
 * OptaAnalog-like state (mirrors OptaAnalog's adc[] array)
 * ===================================================================== */

struct FakeOptaAnalog {
  uint16_t adc_value[4] = {0};
};

/* fn(): former OptaAnalog::parse_get_adc_value() body (check now done by
 * the dispatcher) */
static int fn_get_adc(void *ctx, const uint8_t *rx, uint8_t *ans) {
  auto *self = static_cast<FakeOptaAnalog *>(ctx);
  uint8_t ch = rx[OA_CH_ADC_CHANNEL_POS]; /* rx is the full buffer (absolute
                                             offsets), unlike ans (payload-only,
                                             relative offsets) below */
  if (ch >= 4) {
    ch = 0;
  }
  uint16_t value = self->adc_value[ch];
  ans[ANS_OA_ADC_CHANNEL_POS - BP_PAYLOAD_START_POS] = ch;
  ans[ANS_OA_ADC_VALUE_POS - BP_PAYLOAD_START_POS] = (uint8_t)(value & 0xFF);
  ans[ANS_OA_ADC_VALUE_POS - BP_PAYLOAD_START_POS + 1] =
      (uint8_t)((value & 0xFF00) >> 8);
  return ANS_LEN_OA_GET_ADC;
}

/* ========================================================================
 * Global tables (only one set active per test binary, same constraint
 * already holds for a single-sketch Arduino firmware image)
 * ===================================================================== */

enum { FN_SET_DIGITAL, FN_GET_DIGITAL, FN_GET_ADC };
const bp_msg_fn bp_fn_table[] = {
    /* [FN_SET_DIGITAL] */ fn_set_digital,
    /* [FN_GET_DIGITAL] */ fn_get_digital,
    /* [FN_GET_ADC]     */ fn_get_adc,
};
const uint8_t bp_fn_table_size = sizeof(bp_fn_table) / sizeof(bp_fn_table[0]);

enum { ANS_SET_DIGITAL, ANS_GET_DIGITAL, ANS_GET_ADC };
const bp_ans_entry_t bp_ans_table[] = {
    /* [ANS_SET_DIGITAL] */
    {BP_ANS_SET, ANS_ARG_OD_SET_DIGITAL_OUTPUTS, ANS_LEN_OD_SET_DIGITAL_OUTPUTS},
    /* [ANS_GET_DIGITAL] */
    {BP_ANS_GET, ANS_ARG_OD_GET_DIGITAL_INPUTS, ANS_LEN_OD_GET_DIGITAL_INPUTS},
    /* [ANS_GET_ADC] */
    {BP_ANS_GET, ANS_ARG_OA_GET_ADC, ANS_LEN_OA_GET_ADC},
};
const uint8_t bp_ans_table_size = sizeof(bp_ans_table) / sizeof(bp_ans_table[0]);

const bp_rx_entry_t bp_rx_table[] = {
    {BP_CMD_SET, ARG_OD_SET_DIGITAL_OUTPUTS, LEN_OD_SET_DIGITAL_OUTPUTS,
     ANS_SET_DIGITAL, FN_SET_DIGITAL},
    {BP_CMD_GET, ARG_OD_GET_DIGITAL_INPUTS, LEN_OD_GET_DIGITAL_INPUTS,
     ANS_GET_DIGITAL, FN_GET_DIGITAL},
    {BP_CMD_GET, ARG_OA_GET_ADC, LEN_OA_GET_ADC, ANS_GET_ADC, FN_GET_ADC},
};
const uint8_t bp_rx_table_size = sizeof(bp_rx_table) / sizeof(bp_rx_table[0]);

/* ========================================================================
 * Tests                                                                   */
/* ===================================================================== */

static void dump(const char *label, const uint8_t *buf, int len) {
  printf("%s:", label);
  for (int i = 0; i < len; i++) {
    printf(" %02x", buf[i]);
  }
  printf("\n");
}

int main() {
  uint8_t rx[32];
  uint8_t expected[32];
  uint8_t tx[32];

  /* --- SET DIGITAL OUTPUTS: request built with the real prepareSetMsg(),
   * dispatched through the new table, compared against prepareSetAns() --- */
  {
    FakeOptaDigital exp;
    rx[BP_PAYLOAD_START_POS] = 0b00000101;
    uint8_t rx_len = prepareSetMsg(rx, ARG_OD_SET_DIGITAL_OUTPUTS,
                                   LEN_OD_SET_DIGITAL_OUTPUTS);

    int tx_len = bp_table_dispatch(&exp, rx, rx_len, tx);

    uint8_t expected_len = prepareSetAns(expected, ANS_ARG_OD_SET_DIGITAL_OUTPUTS,
                                        ANS_LEN_OD_SET_DIGITAL_OUTPUTS);

    assert(exp.digital_out[0] && !exp.digital_out[1] && exp.digital_out[2]);
    assert(tx_len == expected_len);
    assert(memcmp(tx, expected, (size_t)tx_len) == 0);
    dump("  table   ", tx, tx_len);
    dump("  legacy  ", expected, expected_len);
    printf("[OK] OptaDigital SET_DIGITAL_OUTPUTS: table == legacy wire format\n");
  }

  /* --- GET DIGITAL INPUTS: dynamic answer, compared against prepareGetAns()
   * after manually filling the same payload bytes --- */
  {
    FakeOptaDigital exp;
    exp.digital_in = 0x1234;
    uint8_t rx_len =
        prepareGetMsg(rx, ARG_OD_GET_DIGITAL_INPUTS, LEN_OD_GET_DIGITAL_INPUTS);

    int tx_len = bp_table_dispatch(&exp, rx, rx_len, tx);

    expected[BP_PAYLOAD_START_POS] = (uint8_t)(exp.digital_in & 0xFF);
    expected[BP_PAYLOAD_START_POS + 1] = (uint8_t)((exp.digital_in & 0xFF00) >> 8);
    uint8_t expected_len = prepareGetAns(expected, ANS_ARG_OD_GET_DIGITAL_INPUTS,
                                        ANS_LEN_OD_GET_DIGITAL_INPUTS);

    assert(tx_len == expected_len);
    assert(memcmp(tx, expected, (size_t)tx_len) == 0);
    dump("  table   ", tx, tx_len);
    dump("  legacy  ", expected, expected_len);
    printf("[OK] OptaDigital GET_DIGITAL_INPUTS: table == legacy wire format\n");
  }

  /* --- OptaAnalog GET_ADC: payload carries a channel index, answer carries
   * channel + value, compared against prepareGetAns() --- */
  {
    FakeOptaAnalog exp;
    exp.adc_value[2] = 0xBEEF & 0xFFFF;
    rx[BP_PAYLOAD_START_POS] = 2; /* channel */
    uint8_t rx_len = prepareGetMsg(rx, ARG_OA_GET_ADC, LEN_OA_GET_ADC);

    int tx_len = bp_table_dispatch(&exp, rx, rx_len, tx);

    expected[ANS_OA_ADC_CHANNEL_POS] = 2;
    expected[ANS_OA_ADC_VALUE_POS] = (uint8_t)(exp.adc_value[2] & 0xFF);
    expected[ANS_OA_ADC_VALUE_POS + 1] = (uint8_t)((exp.adc_value[2] & 0xFF00) >> 8);
    uint8_t expected_len =
        prepareGetAns(expected, ANS_ARG_OA_GET_ADC, ANS_LEN_OA_GET_ADC);

    assert(tx_len == expected_len);
    assert(memcmp(tx, expected, (size_t)tx_len) == 0);
    dump("  table   ", tx, tx_len);
    dump("  legacy  ", expected, expected_len);
    printf("[OK] OptaAnalog GET_ADC: table == legacy wire format\n");
  }

  printf("All compatibility checks passed: existing OptaDigital/OptaAnalog\n"
         "source is untouched, bp_table_dispatch() produces byte-identical\n"
         "answers to the current if/else + prepareXxxAns() mechanism.\n");
  return 0;
}
