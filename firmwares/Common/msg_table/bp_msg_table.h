/* -------------------------------------------------------------------------- */
/* FILE NAME:   bp_msg_table.h
   DESCRIPTION: PROTOTYPE - generic, flash-resident table-driven dispatcher
                for the Blueprint I2C protocol (see Protocol.md), meant to
                replace the per-expansion "naive" if/else chain still used by
                the Arduino/C++ expansions (src/OptaBlueModule.cpp,
                src/OptaDigital.cpp, src/OptaAnalog.cpp). The equivalent RAM
                registry formerly used by firmwares/Common/protocol-mng.c
                (Zephyr/C, MezzaIn) has already been migrated to this same
                flash-table design, see that file and firmwares/Common/
                msg_table/README.md ("Status").

                The two tables (received messages / answers) plus the
                callback table are plain "static const" C arrays: the
                compiler places them in flash (.rodata) and no registration
                call nor RAM copy is ever needed.

                Adding a new message only requires:
                  1. writing the (small, single purpose) callback that
                     applies the request and/or builds its answer,
                  2. adding it to the FN table,
                  3. adding one row to the RX table (cmd, arg, len, the
                     index of the matching row in the ANS table or
                     BP_NO_ANSWER if no answer is expected, and the index of
                     the callback in the FN table or BP_NO_FN if nothing
                     needs to run),
                  4. adding one row to the ANS table (answer cmd/arg/len),
                     if an answer is expected.
                No dispatcher code ever needs to change.

                The three tables (bp_rx_table, bp_ans_table, bp_fn_table)
                are defined, as plain "static const" flash-resident arrays,
                by the expansion itself (there is only ever one "active"
                set of tables per firmware image) and referenced here only
                as "extern const": this lets bp_table_dispatch() take just
                the message buffers, with no table pointers/sizes to pass
                or get wrong at every call site.

                This header is plain C (also compiles as C++ unchanged) so
                the exact same dispatcher can be reused, unmodified, by
                Arduino/C++ expansions (OptaDigital, OptaAnalog, ...) and by
                Zephyr/C expansions (MezzaIn).
   LICENSE:     Copyright (c) 2026 Arduino SA
                This Source Code Form is subject to the terms of the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.                              */
/* -------------------------------------------------------------------------- */

#ifndef BP_MSG_TABLE_H
#define BP_MSG_TABLE_H

#ifdef __cplusplus
#include <cstdint>
extern "C" {
#else
#include <stdbool.h>
#include <stdint.h>
#endif

/* Index value meaning "this request message has no answer" (e.g. SET I2C
 * ADDRESS, RESET CONTROLLER, ...). */
#define BP_NO_ANSWER (-1)

/* Index value meaning "nothing needs to run for this message" (matching
 * cmd/arg/len is enough, e.g. a pure GET whose answer is a fixed/constant
 * payload already described by the ANS table). */
#define BP_NO_FN (-1)

/* ---------------------------------------------------------------------- */
/* Callback type                                                          */
/* ---------------------------------------------------------------------- */

/* Handles one received message: applies its side-effects (e.g. set the
 * digital outputs, store a value, start a flash write, ...) and, if the
 * message expects an answer, builds its payload too. A single function
 * covers both cases because which of them applies is already known from the
 * matching bp_rx_entry_t row (its ans_idx), so there is no ambiguity for the
 * callback to resolve.
 * - ctx:         opaque pointer forwarded unchanged from bp_table_dispatch(),
 *                typically the expansion instance (Arduino) or NULL (Zephyr,
 *                state kept in static file-scope variables, as today).
 * - rx_buffer:   the full received message (header + payload [+ CRC]),
 *                already matched against cmd/arg/len by the dispatcher.
 * - ans_payload: where the answer payload bytes must be written (NOT
 *                including the 3-byte header or the CRC: the dispatcher adds
 *                those). Capacity is at least the "ans_len" declared in the
 *                matching bp_ans_entry_t row. Unused (may be ignored) if the
 *                message has no answer (ans_idx == BP_NO_ANSWER).
 * Returns the number of answer payload bytes actually written (ignored if
 * the message has no answer), or a negative value if the message, despite
 * matching cmd/arg/len, is invalid (e.g. a bad magic value in the payload):
 * the dispatcher then reports the message as unhandled (NACK).            */
typedef int (*bp_msg_fn)(void *ctx, const uint8_t *rx_buffer,
                          uint8_t *ans_payload);

/* ---------------------------------------------------------------------- */
/* Tables                                                                 */
/* ---------------------------------------------------------------------- */

/* One row per message the expansion can receive. */
typedef struct {
  uint8_t cmd;    /* BP_CMD_SET or BP_CMD_GET */
  uint8_t arg;    /* message argument/id, see xxxProtocol.h ARG_xxx */
  uint8_t len;    /* expected payload length (no header, no CRC) */
  int8_t ans_idx; /* index into the bp_ans_entry_t table, or BP_NO_ANSWER */
  int8_t fn_idx;  /* index into the bp_fn_table, or BP_NO_FN */
} bp_rx_entry_t;

/* One row per possible answer. Several RX rows may point to the same ANS
 * row only if their answer is identical in every respect, which in practice
 * never happens: in general there is a 1:1 relation, kept as two tables
 * (rather than merged into one) so that messages with no answer need no
 * placeholder row in the answer table, and so answer metadata (cmd/arg/len)
 * stays grouped together exactly as the ANS_xxx defines already are in the
 * existing xxxProtocol.h headers. */
typedef struct {
  uint8_t ans_cmd; /* BP_ANS_SET or BP_ANS_GET */
  uint8_t ans_arg; /* answer argument/id, see xxxProtocol.h ANS_ARG_xxx */
  uint8_t ans_len; /* payload length of the answer */
} bp_ans_entry_t;

/* ---------------------------------------------------------------------- */
/* Table instances                                                        */
/* ---------------------------------------------------------------------- */

/* Defined by the expansion as plain "static const" flash-resident arrays
 * (there is only ever one active set of tables per firmware image), and
 * referenced here so that bp_table_dispatch() needs no table pointers/sizes
 * passed at every call site. */
extern const bp_rx_entry_t bp_rx_table[];
extern const uint8_t bp_rx_table_size;
extern const bp_ans_entry_t bp_ans_table[];
extern const uint8_t bp_ans_table_size;
extern const bp_msg_fn bp_fn_table[];
extern const uint8_t bp_fn_table_size;

/* ---------------------------------------------------------------------- */
/* Dispatcher                                                             */
/* ---------------------------------------------------------------------- */

/* Validates rx_buffer (rx_len bytes: header + payload [+ CRC]) against the
 * header/CRC and the rows of bp_rx_table (linear scan, bp_rx_table is
 * expected to be small - a few tens of entries at most - so this costs less
 * flash/RAM than the equivalent if/else chain it replaces and is plenty
 * fast for an I2C peripheral). On a match, it runs the bp_fn_table callback
 * (if any) and (if an answer is expected) assembles header + payload + CRC
 * into tx_buffer (which must be at least OPTA_I2C_BUFFER_DIM bytes).
 * Returns:
 *   > 0  number of bytes written into tx_buffer, to be sent back as the
 *        reply.
 *   0    message handled, no reply expected.
 *   < 0  message not recognized, too short, CRC mismatch, or the callback
 *        rejected it: caller should send the NACK sequence instead. */
int bp_table_dispatch(void *ctx, const uint8_t *rx_buffer, uint8_t rx_len,
                       uint8_t *tx_buffer);

#ifdef __cplusplus
}
#endif

#endif /* BP_MSG_TABLE_H */
