/* -------------------------------------------------------------------------- */
/* FILE NAME:   protocol-mng.h
   DESCRIPTION: Generic, flash-resident table-driven dispatcher for the
                Blueprint I2C protocol described in Protocol.md. It validates
                the header and CRC8 of an incoming message, finds the
                matching row of bp_rx_table (by COMMAND/ARGUMENT/LENGTH),
                runs its callback and, if needed, builds the answer back
                into a buffer.
                Adding support for a new message only requires writing its
                callback and adding one row to each of bp_fn_table,
                bp_rx_table and (if the message expects an answer)
                bp_ans_table, all defined in i2c-mng.c: this file never needs
                to be touched.
                Byte-level protocol constants (command codes, header
                layout, per-message ARG/LEN values, ...) are NOT redefined
                here: they are reused from the legacy Arduino Opta
                Controller/Expansion implementation, see
                src/OptaBlueProtocol.h and src/OptaModuleProtocol.h.
   LICENSE:     Copyright (c) 2026 Arduino SA
                This Source Code Form is subject to the terms of the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.                              */
/* -------------------------------------------------------------------------- */

#ifndef BP_PROTOCOL_MNG_H
#define BP_PROTOCOL_MNG_H

#include <stdint.h>

/* Index value meaning "this request message has no answer" (e.g. SET I2C
 * ADDRESS, RESET CONTROLLER, ...). */
#define BP_NO_ANSWER (-1)

/* Index value meaning "nothing needs to run for this message" (matching
 * cmd/arg/len is enough, e.g. a pure GET whose answer is a fixed/constant
 * payload already described by the matching bp_ans_table row). */
#define BP_NO_FN (-1)

/* Handles one received message: applies its side-effects (e.g. store a
 * value, start a flash write, ...) and, if the message expects an answer,
 * builds its payload too. Which of the two applies is already known from
 * the matching bp_rx_table row (its ans_idx), so a single callback type
 * covers both cases.
 * - rx_buffer:   the full received message (header + payload [+ CRC]),
 *                already matched against cmd/arg/len by the dispatcher.
 * - ans_payload: where the answer payload bytes must be written (NOT
 *                including the 3-byte header or the CRC, those are added by
 *                the dispatcher). Buffer is at least OPTA_I2C_BUFFER_DIM
 *                bytes. Unused (may be ignored) if the message has no
 *                answer (ans_idx == BP_NO_ANSWER).
 * Returns the number of answer payload bytes written (ignored if the
 * message has no answer), or a negative value if the message, despite
 * matching cmd/arg/len, turned out to be invalid (the dispatcher will then
 * make the caller send the NACK sequence).                                 */
typedef int (*bp_msg_fn)(const uint8_t *rx_buffer, uint8_t *ans_payload);

/* One row per message the firmware can receive. */
struct bp_rx_entry {
  uint8_t cmd;    /* BP_CMD_SET or BP_CMD_GET */
  uint8_t arg;    /* message argument/id, see OptaModuleProtocol.h ARG_xxx */
  uint8_t len;    /* expected payload length (no header, no CRC) */
  int8_t ans_idx; /* index into bp_ans_table, or BP_NO_ANSWER */
  int8_t fn_idx;  /* index into bp_fn_table, or BP_NO_FN */
};

/* One row per possible answer. */
struct bp_ans_entry {
  uint8_t ans_cmd; /* BP_ANS_SET or BP_ANS_GET */
  uint8_t ans_arg; /* answer argument/id, see OptaModuleProtocol.h ANS_ARG_xxx */
  uint8_t ans_len; /* payload length of the answer */
};

/* Defined (as plain "static const" flash-resident arrays, there is only
 * ever one active set per firmware image) in i2c-mng.c. */
extern const struct bp_rx_entry bp_rx_table[];
extern const uint8_t bp_rx_table_size;
extern const struct bp_ans_entry bp_ans_table[];
extern const uint8_t bp_ans_table_size;
extern const bp_msg_fn bp_fn_table[];
extern const uint8_t bp_fn_table_size;

/* Validate rx_buffer (rx_len bytes: header + payload [+ CRC]), dispatch it to
 * the matching row of bp_rx_table and, if an answer is expected, build it
 * (header + payload + CRC) into tx_buffer (which must be at least
 * OPTA_I2C_BUFFER_DIM bytes).
 * Returns:
 *   > 0  number of bytes written into tx_buffer, to be sent back as the
 *        reply.
 *   0    message handled, no reply expected.
 *   < 0  message not recognized, too short, CRC mismatch, or the callback
 *        rejected it: caller should send the NACK sequence instead
 *        (BP_NACK_BYTE_0/BP_NACK_BYTE_1 in src/OptaBlueProtocol.h, or an
 *        equivalent constant on older boards). */
int bp_protocol_dispatch(const uint8_t *rx_buffer, uint8_t rx_len, uint8_t *tx_buffer);

#endif /* BP_PROTOCOL_MNG_H */
