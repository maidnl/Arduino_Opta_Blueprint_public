# Prototype: a flash-resident, table-driven I2C message dispatcher

This directory is a **prototype / exploration**, not wired into any real
firmware build. It shows a way to simplify how expansions (the I2C slave
side: `src/OptaBlueModule.cpp`, `src/OptaDigital.cpp`, `src/OptaAnalog.cpp`
and the Zephyr-based `firmwares/MezzaIn`) recognize an incoming Blueprint I2C
message and build its answer, replacing two different "naive" mechanisms
with one shared, flash-resident one. It does **not** touch the Controller
side (`src/OptaExpansion.cpp`/`src/OptaController.cpp`), as requested.

## The two problems being solved

1. **Arduino expansions (OptaDigital, OptaAnalog, ...)**: `parse_rx()` is a
   growing `if / else if` chain, one branch per message, each calling a
   `parse_xxx()` (match + apply) and, on match, a `prepare_ans_xxx()` (build
   the answer). See `src/OptaBlueModule.cpp::Module::parse_rx()` and
   `src/OptaDigital.cpp::OptaDigital::parse_rx()`. Adding a message means
   touching 3 places (the two functions + one more `else if` branch) and the
   chain is scanned linearly in source order every single time, with no
   separation between "what a message looks like" and "what to do with it".

2. **MezzaIn (`firmwares/Common/protocol-mng.c`)**: already table-driven and
   generic (`bp_protocol_dispatch()`), which is good, but the table
   (`registry[BP_MAX_REGISTERED_MSG]`) is a **RAM** array populated at
   `i2c_setup()` time by repeated `bp_protocol_register()` calls. The table
   content never actually changes at runtime, so keeping it in RAM and
   rebuilding it on every boot is unnecessary RAM/flash/code cost.

## The proposed design

`bp_msg_table.h` / `bp_msg_table.c` define a single dispatcher,
`bp_table_dispatch()`, driven by three **`static const`** C arrays supplied by
each expansion:

* `bp_rx_entry_t bp_rx_table[]` — one row per receivable message: the triplet
  that identifies it (`cmd`, `arg`, `len`, exactly the 3 arguments already
  passed to `checkSetMsgReceived()`/`checkGetMsgReceived()` today), the
  index of its answer in `bp_ans_table` (or `BP_NO_ANSWER`), and the index of
  its callback in `bp_fn_table` (or `BP_NO_FN`).

* `bp_ans_entry_t bp_ans_table[]` — one row per answer: just `ans_cmd`/
  `ans_arg`/`ans_len` (the former `prepareXxxAns()` arguments), no function
  pointer: building the answer payload is the same callback referenced by
  the RX row, see below.

* `bp_msg_fn bp_fn_table[]` — one row per distinct callback: the address of
  a single function that both applies a request's side-effects (the former
  `parse_xxx()` body) *and*, if the message expects an answer, builds its
  payload (the former `prepare_ans_xxx()` body). Which of the two applies is
  already known from the matching RX row (whether `ans_idx` is
  `BP_NO_ANSWER` or not), so there is no ambiguity for the callback to
  resolve, and no need for two separate callback types/tables.

Because these tables are plain `static const` arrays of PODs (not
`std::function`s, not objects with vtables), the compiler places them in
flash together with the rest of the program's read-only data, exactly like
any other `const` lookup table (e.g. a CRC table) — there is no equivalent
of `protocol-mng.c`'s RAM `registry[]`, and no equivalent of
`bp_protocol_register()`: the tables already *are* the registry, fully
populated before `main()`/`setup()` runs.

The three tables are referenced by `bp_msg_table.h` only as `extern const`:
each expansion defines exactly one set of them (there is only ever one
"active" set per firmware image), so `bp_table_dispatch()` itself takes no
table pointers/sizes at all, just the message buffers.

The callback signature (`bp_msg_fn`) takes a `void *ctx` pointer, forwarded
unchanged by `bp_table_dispatch()`, instead of being bound to a specific
object/global:

* MezzaIn (Zephyr/C) can keep passing `NULL` and reading/writing the same
  file-scope `static` state it uses today (see `i2c-mng.c`), with
  `bp_protocol_register()` + the RAM `registry[]` deleted entirely. This is
  the migration actually carried out in `firmwares/Common/protocol-mng.c` /
  `firmwares/Common/i2c-mng.c`, see "Status" below.
* Arduino expansions (OptaDigital, OptaAnalog, ...) could pass `this` (the
  single instance, same object `OptaExpansion` already points to) and have
  the callback be a small `static` member function reading/writing its
  members — no `std::function`, no per-instance closures, same
  zero-RAM-table property as MezzaIn. Note the global tables mean only one
  "active" expansion type can be linked into a given firmware image at a
  time, which already holds for both MezzaIn and any single Arduino sketch.

This is why the same header/dispatcher works, unmodified, for both: it is
plain C (`extern "C"` guarded), has no dependency on Arduino or Zephyr, and
only needs `OptaBlueProtocol.h` (header/CRC layout, already shared) and
`OptaCrc.h` (CRC8, already shared by `protocol-mng.c` today).

## Example: porting `OptaDigital::parse_set_digital()` /
`prepare_ans_set_digital()`

Today (`src/OptaDigital.cpp`, abridged):

```cpp
bool OptaDigital::parse_set_digital() {
  if (checkSetMsgReceived(rx_buffer, ARG_OD_SET_DIGITAL_OUTPUTS,
                          LEN_OD_SET_DIGITAL_OUTPUTS)) {
    return true;
  }
  return false;
}
int OptaDigital::prepare_ans_set_digital() {
  return prepareSetAns(tx_buffer, ANS_ARG_OD_SET_DIGITAL_OUTPUTS,
                       ANS_LEN_OD_SET_DIGITAL_OUTPUTS);
}
// and, in parse_rx():
if (parse_set_digital()) {
  uint8_t value = rx_buffer[BP_PAYLOAD_START_POS];
  for (int i = 0; i < OPTA_DIGITAL_OUT_NUM; i++) { ... }
  rv = prepare_ans_set_digital();
}
```

With the table dispatcher, the match/framing boilerplate disappears and only
the actual logic remains:

```cpp
// fn(): former parse_set_digital() + prepare_ans_set_digital() bodies
// merged into one callback (the check is now done by the dispatcher); no
// answer payload to write here, so ans is unused and 0 is returned.
static int fn_set_digital(void *ctx, const uint8_t *rx, uint8_t *ans) {
  (void)ans;
  auto *self = static_cast<OptaDigital *>(ctx);
  uint8_t value = rx[BP_PAYLOAD_START_POS];
  for (int i = 0; i < OPTA_DIGITAL_OUT_NUM; i++) {
    self->digital_out[i] = value & (1 << i);
    digitalWrite(self->out_map[i], self->digital_out[i] ? HIGH : LOW);
  }
  return 0;
}

enum { FN_SET_DIGITAL, /* ... */ };
const bp_msg_fn bp_fn_table[] = {
  [FN_SET_DIGITAL] = fn_set_digital,
  /* ... */
};
enum { ANS_SET_DIGITAL, /* ... */ };
const bp_ans_entry_t bp_ans_table[] = {
  [ANS_SET_DIGITAL] = {BP_ANS_SET, ANS_ARG_OD_SET_DIGITAL_OUTPUTS,
                       ANS_LEN_OD_SET_DIGITAL_OUTPUTS},
  /* ... */
};
const bp_rx_entry_t bp_rx_table[] = {
  {BP_CMD_SET, ARG_OD_SET_DIGITAL_OUTPUTS, LEN_OD_SET_DIGITAL_OUTPUTS,
   ANS_SET_DIGITAL, FN_SET_DIGITAL},
  /* ... */
};
```

and `OptaDigital::parse_rx()` becomes, in its entirety:

```cpp
int OptaDigital::parse_rx() {
  timer_call_num = 0;
  int rv = Module::parse_rx();     // addressing-related messages, unchanged
  if (rv != -1) return rv;
  return bp_table_dispatch(this, rx_buffer, rx_num, tx_buffer);
}
```

`Module::parse_rx()` (the common addressing/version/flash/reboot messages
in `src/OptaBlueModule.cpp`) can be ported the same way and shared by every
expansion (Arduino and Zephyr alike), removing another whole set of
duplicated `parse_xxx()`/`prepare_ans_xxx()` pairs.

### Verified: also usable by OptaDigital/OptaAnalog, no existing code changed

`test_bp_msg_table_legacy_compat.cpp` checks this claim without touching a
single line of `src/OptaDigital.cpp`, `src/OptaAnalog.cpp`,
`src/OptaMsgCommon.cpp`, `src/OptaCrc.cpp` or any `*Protocol.h`: it compiles
them completely unmodified (host-side, with a minimal local `Arduino.h`
stub providing `String`/`Serial` for `OptaMsgCommon.cpp`'s disabled-by-default
debug logging) and, for one representative message of each expansion
(`SET_DIGITAL_OUTPUTS`/`GET_DIGITAL_INPUTS` for OptaDigital, `GET_ADC` for
OptaAnalog), compares the bytes produced by `bp_table_dispatch()` (driven by
small local tables/callbacks mirroring the existing `parse_xxx()`/
`prepare_ans_xxx()` logic) against the bytes produced by the real,
unmodified `prepareSetAns()`/`prepareGetAns()`/`addCrc()` helpers for the
same payload: they are byte-for-byte identical, confirming the table
dispatcher is a wire-compatible, drop-in replacement for the current
`if`/`else` chain in both expansions.

## Why this satisfies the stated goals

* **Compatible with the present implementation**: same header/CRC layout
  (`OptaBlueProtocol.h`), same `(cmd, arg, len)` message identity already
  used by `checkXxxReceived()`, same split between "apply" and "build" the
  code already has as `parse_xxx()`/`prepare_ans_xxx()` pairs — porting is a
  near-mechanical extraction of existing function bodies into table rows and
  free/static callbacks, not a redesign.
* **Less code**: one dispatcher shared by all expansions and by the
  Controller-independent "common" messages, instead of one `if/else` chain
  per expansion plus a RAM registry + registration calls for MezzaIn. One
  callback per message instead of two (apply + build), and no table
  pointers/sizes to thread through every call site.
* **Simpler to add a message**: one row per table + one small callback; the
  dispatcher itself never needs to change.
* **Usable by old (OptaAnalog, OptaDigital) and new (MezzaIn) expansions**:
  the header is plain, portable C (compiles unchanged under C++ for
  Arduino and C11 for Zephyr), verified by `test_bp_msg_table.cpp` (generic
  dispatcher logic) and `test_bp_msg_table_legacy_compat.cpp`
  (byte-for-byte wire compatibility with OptaDigital/OptaAnalog's current,
  unmodified messages), both of which build and run on the host with a
  plain `g++`/`gcc`, no Arduino/Zephyr toolchain required (see the build
  command in each file's header comment).

## Status

This directory (the generic `bp_msg_table.h`/`.c` dispatcher and its host
tests) is intentionally **not** added to any CMakeLists/build (it lives in a
subdirectory not matched by `firmwares/MezzaIn/CMakeLists.txt`'s
`file(GLOB ... "../Common/*.c")`): it is meant purely to validate the idea
on the host before migrating real firmware code to it.

The idea **has** been applied to `firmwares/MezzaIn` (the only project that
builds `firmwares/Common/*.c`, see its `CMakeLists.txt`):
`firmwares/Common/protocol-mng.c`/`.h` were rewritten around the same
rx/ans/fn flash-table design described above (the RAM `registry[]` and
`bp_protocol_register()` are gone), and `firmwares/Common/i2c-mng.c` now
defines the (single, global) `bp_rx_table`/`bp_ans_table`/`bp_fn_table`
instead of calling `bp_protocol_register()` from `i2c_setup()`.
`OptaBlueModule`/`OptaDigital`/`OptaAnalog` (Arduino expansions) are
untouched, as requested.
