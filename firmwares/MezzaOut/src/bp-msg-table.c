/* -------------------------------------------------------------------------- */
/* FILE NAME:   bp-msg-table.c
   DESCRIPTION: MezzaOut-specific Blueprint I2C message handlers and the
                bp_rx_table/bp_ans_table/bp_fn_table flash tables consumed by
                the generic dispatcher in firmwares/Common/protocol-mng.c
                (see protocol-mng.h). For now only the messages common to
                every Blueprint expansion are implemented here: SET I2C
                ADDRESS, GET I2C ADDRESS AND TYPE and RESET I2C ADDRESS (see
                firmwares/MezzaIn/src/bp-msg-table.c for the same messages
                plus several MezzaIn-specific ones). Any other device
                reusing firmwares/Common/i2c-mng.c only needs to provide its
                own version of this file, with its own handlers/tables.
   LICENSE:     Copyright (c) 2026 Arduino SA
                This Source Code Form is subject to the terms of the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.                              */
/* -------------------------------------------------------------------------- */

#include <zephyr/kernel.h>

#include "OptaBluePrintCfg.h"
#include "OptaBlueProtocol.h"
#include "OptaModuleProtocol.h"
#include "i2c-mng.h"
#include "protocol-mng.h"

/* -------------------------------------------------------------------------- */
/* Blueprint protocol message handlers                                        */
/* -------------------------------------------------------------------------- */

/* SET I2C ADDRESS: no answer is sent back, the address change itself is
 * deferred to i2c_change_address(), see i2c-mng.h. */
static int handle_set_address(const uint8_t *rx, uint8_t *ans_payload) {
  ARG_UNUSED(ans_payload);
  i2c_request_address_change(rx[BP_PAYLOAD_START_POS]);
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
  ans_payload[0] = i2c_get_current_address();
  ans_payload[1] = EXPANSION_MEZZA_OUT;
  return ANS_LEN_ADDRESS_AND_TYPE;
}

/* -------------------------------------------------------------------------- */
/* Blueprint protocol flash tables                                            */
/* -------------------------------------------------------------------------- */

/* One entry per distinct callback (see bp_msg_fn in protocol-mng.h). */
enum {
  FN_SET_ADDRESS,
  FN_GET_ADDRESS_AND_TYPE,
  FN_RESET_I2C_ADDRESS,
};

const bp_msg_fn bp_fn_table[] = {
    [FN_SET_ADDRESS] = handle_set_address,
    [FN_GET_ADDRESS_AND_TYPE] = handle_get_address_and_type,
    [FN_RESET_I2C_ADDRESS] = handle_reset_i2c_address,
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
    {BP_CMD_SET, ARG_CONTROLLER_RESET, LEN_CONTROLLER_RESET, BP_NO_ANSWER,
     FN_RESET_I2C_ADDRESS},
};
const uint8_t bp_rx_table_size = sizeof(bp_rx_table) / sizeof(bp_rx_table[0]);
