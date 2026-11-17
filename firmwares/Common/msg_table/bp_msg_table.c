/* -------------------------------------------------------------------------- */
/* FILE NAME:   bp_msg_table.c
   DESCRIPTION: See bp_msg_table.h
   LICENSE:     Copyright (c) 2026 Arduino SA
                This Source Code Form is subject to the terms of the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.                              */
/* -------------------------------------------------------------------------- */

#include "bp_msg_table.h"

#include <stddef.h>

#include "OptaBlueProtocol.h"
#include "OptaCrc.h"

/* ___________________________________________________________bp_table_dispatch() */
int bp_table_dispatch(void *ctx, const uint8_t *rx_buffer, uint8_t rx_len,
                       uint8_t *tx_buffer) {
  if (rx_buffer == NULL || tx_buffer == NULL || rx_len < BP_HEADER_DIM) {
    return -1;
  }

  uint8_t cmd = rx_buffer[BP_CMD_POS];
  uint8_t arg = rx_buffer[BP_ARG_POS];
  uint8_t len = rx_buffer[BP_LEN_POS];
  uint8_t msg_len = (uint8_t)(len + BP_HEADER_DIM); /* header + payload */

#ifdef BP_USE_CRC
  if (rx_len < (uint8_t)(msg_len + 1)) {
    return -1;
  }
  if (!crc8_verify(rx_buffer[msg_len], rx_buffer, msg_len)) {
    return -1;
  }
#else
  if (rx_len < msg_len) {
    return -1;
  }
#endif

  for (uint8_t i = 0; i < bp_rx_table_size; i++) {
    const bp_rx_entry_t *rx = &bp_rx_table[i];
    if (rx->cmd != cmd || rx->arg != arg || rx->len != len) {
      continue;
    }

    uint8_t payload_len = 0;

    if (rx->fn_idx != BP_NO_FN) {
      if (rx->fn_idx < 0 || (uint8_t)rx->fn_idx >= bp_fn_table_size ||
          bp_fn_table[rx->fn_idx] == NULL) {
        return -1; /* misconfigured table */
      }

      int rv = bp_fn_table[rx->fn_idx](ctx, rx_buffer,
                                        &tx_buffer[BP_PAYLOAD_START_POS]);
      if (rv < 0) {
        return -1; /* matched but payload rejected */
      }
      payload_len = (uint8_t)rv;
    }

    if (rx->ans_idx == BP_NO_ANSWER) {
      return 0; /* handled, no answer expected */
    }

    if (rx->ans_idx < 0 || (uint8_t)rx->ans_idx >= bp_ans_table_size) {
      return -1; /* misconfigured table */
    }

    const bp_ans_entry_t *ans = &bp_ans_table[rx->ans_idx];

    if (rx->fn_idx == BP_NO_FN) {
      payload_len = ans->ans_len; /* fixed/constant answer, nothing to run */
    }

    tx_buffer[BP_CMD_POS] = ans->ans_cmd;
    tx_buffer[BP_ARG_POS] = ans->ans_arg;
    tx_buffer[BP_LEN_POS] = payload_len;

    uint8_t total = (uint8_t)(BP_PAYLOAD_START_POS + payload_len);

#ifdef BP_USE_CRC
    tx_buffer[total] = crc8_calc(tx_buffer, total, 0);
    total = (uint8_t)(total + 1);
#endif

    return total;
  }

  return -1; /* no matching row: unrecognized message */
}
