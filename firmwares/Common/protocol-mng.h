/* -------------------------------------------------------------------------- */
/* FILE NAME:   protocol-mng.h
   DESCRIPTION: Generic, table-driven dispatcher for the Blueprint I2C
                protocol described in Protocol.md. It validates the header
                and CRC8 of an incoming message, finds a registered handler
                matching its COMMAND/ARGUMENT/LENGTH and invokes it, then (if
                needed) builds the answer back into a buffer.
                Adding support for a new message only requires writing its
                handler function and calling bp_protocol_register() once at
                setup time: this file never needs to be touched.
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

#include <stdbool.h>
#include <stdint.h>

/* Handler for one message.
 * - rx_buffer: the full received message (header + payload [+ CRC]), already
 *   validated (command/argument/length/CRC match the registered entry).
 * - ans_payload: where the handler must write the answer payload bytes (NOT
 *   including the 3-byte header or the CRC, those are added by the
 *   dispatcher). Buffer is at least OPTA_I2C_BUFFER_DIM bytes.
 * Returns the number of answer payload bytes written (0 is valid, e.g. for a
 * GET message with an empty answer payload), or a negative value if the
 * message, despite matching cmd/arg/len, turned out to be invalid (the
 * dispatcher will then make the caller send the NACK sequence).
 * For entries registered with ans_cmd == 0 (no answer expected, e.g. SET I2C
 * ADDRESS) the return value is ignored, except that negative still signals
 * an error. */
typedef int (*bp_msg_handler_t)(const uint8_t *rx_buffer, uint8_t *ans_payload);

/* Register a handler for a message identified by (cmd, arg, len), where cmd
 * is BP_CMD_SET or BP_CMD_GET and len is the expected payload length of the
 * incoming message (see src/OptaModuleProtocol.h for the LEN_xxx values).
 * ans_cmd is BP_ANS_SET / BP_ANS_GET if an answer must be sent back after
 * handling the message, or 0 if none is expected.
 * Returns true on success, false if the registration table is full or the
 * same (cmd, arg) is already registered. */
bool bp_protocol_register(uint8_t cmd, uint8_t arg, uint8_t len, uint8_t ans_cmd,
                           bp_msg_handler_t handler);

/* Validate rx_buffer (rx_len bytes: header + payload [+ CRC]), dispatch it to
 * the matching registered handler and, if an answer is expected, build it
 * (header + payload + CRC) into tx_buffer (which must be at least
 * OPTA_I2C_BUFFER_DIM bytes).
 * Returns:
 *   > 0  number of bytes written into tx_buffer, to be sent back as the
 *        reply.
 *   0    message handled, no reply expected.
 *   < 0  message not recognized, too short, CRC mismatch, or the handler
 *        rejected it: caller should send the NACK sequence instead
 *        (BP_NACK_BYTE_0/BP_NACK_BYTE_1 in src/OptaBlueProtocol.h, or an
 *        equivalent constant on older boards). */
int bp_protocol_dispatch(const uint8_t *rx_buffer, uint8_t rx_len, uint8_t *tx_buffer);

#endif /* BP_PROTOCOL_MNG_H */
