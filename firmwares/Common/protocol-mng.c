/* -------------------------------------------------------------------------- */
/* FILE NAME:   protocol-mng.c
   DESCRIPTION: See protocol-mng.h
   LICENSE:     Copyright (c) 2026 Arduino SA
                This Source Code Form is subject to the terms of the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.                              */
/* -------------------------------------------------------------------------- */

#include "protocol-mng.h"

#include <stddef.h>
#include <string.h>

#include "OptaBluePrintCfg.h"
#include "OptaBlueProtocol.h"
#include "OptaCrc.h"

#define BP_MAX_REGISTERED_MSG 16

struct bp_msg_entry {
  uint8_t cmd;
  uint8_t arg;
  uint8_t len;
  uint8_t ans_cmd;
  bp_msg_handler_t handler;
  bool used;
};

static struct bp_msg_entry registry[BP_MAX_REGISTERED_MSG];

/* ___________________________________________________________bp_protocol_register() */
bool bp_protocol_register(uint8_t cmd, uint8_t arg, uint8_t len, uint8_t ans_cmd,
                           bp_msg_handler_t handler) {
  if (handler == NULL) {
    return false;
  }

  for (int i = 0; i < BP_MAX_REGISTERED_MSG; i++) {
    if (registry[i].used && registry[i].cmd == cmd && registry[i].arg == arg) {
      /* already registered */
      return false;
    }
  }

  for (int i = 0; i < BP_MAX_REGISTERED_MSG; i++) {
    if (!registry[i].used) {
      registry[i].cmd = cmd;
      registry[i].arg = arg;
      registry[i].len = len;
      registry[i].ans_cmd = ans_cmd;
      registry[i].handler = handler;
      registry[i].used = true;
      return true;
    }
  }

  return false; /* table full */
}

/* ___________________________________________________________bp_protocol_dispatch() */
int bp_protocol_dispatch(const uint8_t *rx_buffer, uint8_t rx_len, uint8_t *tx_buffer) {
  if (rx_buffer == NULL || tx_buffer == NULL || rx_len < BP_HEADER_DIM) {
    return -1;
  }

  uint8_t cmd = rx_buffer[BP_CMD_POS];
  uint8_t arg = rx_buffer[BP_ARG_POS];
  uint8_t len = rx_buffer[BP_LEN_POS];
  uint8_t msg_len = len + BP_HEADER_DIM; /* header + payload, no CRC */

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

  for (int i = 0; i < BP_MAX_REGISTERED_MSG; i++) {
    if (!registry[i].used || registry[i].cmd != cmd || registry[i].arg != arg ||
        registry[i].len != len) {
      continue;
    }

    uint8_t ans_payload[OPTA_I2C_BUFFER_DIM];
    int ans_len = registry[i].handler(rx_buffer, ans_payload);

    if (ans_len < 0) {
      return -1;
    }

    if (registry[i].ans_cmd == 0) {
      return 0; /* handled, no answer expected (e.g. SET I2C ADDRESS) */
    }

    uint8_t total = (uint8_t)(BP_PAYLOAD_START_POS + ans_len);

    tx_buffer[BP_CMD_POS] = registry[i].ans_cmd;
    tx_buffer[BP_ARG_POS] = arg;
    tx_buffer[BP_LEN_POS] = (uint8_t)ans_len;
    if (ans_len > 0) {
      memcpy(&tx_buffer[BP_PAYLOAD_START_POS], ans_payload, (size_t)ans_len);
    }

#ifdef BP_USE_CRC
    tx_buffer[total] = crc8_calc(tx_buffer, total, 0);
    total += 1;
#endif

    return total;
  }

  return -1; /* no matching handler registered */
}
