/* -------------------------------------------------------------------------- */
/* FILE NAME:   testMezzaInI2CProtocol.ino
   DESCRIPTION: Stand-alone test for the SET I2C ADDRESS / GET I2C ADDRESS
                AND TYPE Blueprint protocol messages implemented in
                firmwares/Common/i2c-mng.c (MezzaIn).

                This sketch talks to MezzaIn directly over raw I2C (Wire),
                bypassing the OptaController/OptaBlue expansion-recognition
                framework (which also needs messages/behaviour MezzaIn does
                not implement yet, e.g. the detect-pin addressing handshake
                and GET PRODUCT TYPE). It only exercises the two messages
                described in Protocol.md and implemented so far.

   WIRING:      Connect this board's I2C bus (the default `Wire`, same one
                used by OptaController, SDA/SCL + common GND) to MezzaIn's
                i2c1 pins. Both boards must share a common ground, and the
                bus needs pull-ups (present on the Opta Controller bus).

   WHAT IT DOES:
                1. Sends GET I2C ADDRESS AND TYPE to the default address
                   (OPTA_DEFAULT_SLAVE_I2C_ADDRESS) and prints the answer.
                2. Sends SET I2C ADDRESS to change MezzaIn's address to
                   NEW_ADDRESS, waits for MezzaIn to apply it (see
                   i2c_change_address() in i2c-mng.c, polled every 1s), then
                   confirms the old address no longer answers and the new
                   one does, reporting the same (now updated) address.
                3. loop() keeps polling GET I2C ADDRESS AND TYPE on
                   NEW_ADDRESS every 2s so the result can be observed live
                   on the Serial Monitor.

   LICENSE:     Copyright (c) 2026 Arduino SA
                This Source Code Form is subject to the terms of the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.                              */
/* -------------------------------------------------------------------------- */

#include <Wire.h>

#include "OptaBluePrintCfg.h"
#include "OptaBlueProtocol.h"
#include "OptaCrc.h"
#include "OptaModuleProtocol.h"

/* Address MezzaIn is moved to during the test (anything other than
 * OPTA_DEFAULT_SLAVE_I2C_ADDRESS and not used by another device on the
 * bus). */
#define NEW_ADDRESS 0x15

#define ANS_BUFFER_DIM (BP_HEADER_DIM + 2 /* payload */ + 1 /* CRC */)

static uint8_t tx_buffer[OPTA_I2C_BUFFER_DIM];

/* -------------------------------------------------------------------------- */
/* Build and send a GET I2C ADDRESS AND TYPE request to "address", then read
 * back and validate the answer.
 * Returns true and fills reported_address/reported_type on success. */
static bool getAddressAndType(uint8_t address, uint8_t *reported_address,
                              uint8_t *reported_type) {
  /* ---- build request: CMD | ARG | LEN | CRC (no payload) ---- */
  tx_buffer[BP_CMD_POS] = BP_CMD_GET;
  tx_buffer[BP_ARG_POS] = ARG_ADDRESS_AND_TYPE;
  tx_buffer[BP_LEN_POS] = LEN_ADDRESS_AND_TYPE;
  uint8_t tx_len = BP_HEADER_DIM;
  tx_buffer[tx_len] = OptaCrc8::calc(tx_buffer, tx_len, 0);
  tx_len += 1;

  Wire.beginTransmission(address);
  for (int i = 0; i < tx_len; i++) {
    Wire.write(tx_buffer[i]);
  }
  if (Wire.endTransmission() != 0) {
    Serial.println("  (no ACK on write - device not present at this address)");
    return false;
  }

  /* ---- read back answer: CMD | ARG | LEN | address | type | CRC ---- */
  uint8_t rx_buffer[ANS_BUFFER_DIM];
  uint8_t rx_len = Wire.requestFrom((int)address, (int)ANS_BUFFER_DIM);
  for (int i = 0; i < rx_len && i < ANS_BUFFER_DIM; i++) {
    rx_buffer[i] = Wire.read();
  }

  if (rx_len != ANS_BUFFER_DIM) {
    Serial.println("  (unexpected answer length)");
    return false;
  }

  if (rx_buffer[BP_CMD_POS] == BP_NACK_BYTE_0 &&
      rx_buffer[BP_ARG_POS] == BP_NACK_BYTE_1) {
    Serial.println("  (device answered NACK: message not recognized)");
    return false;
  }

  if (rx_buffer[BP_CMD_POS] != BP_ANS_GET ||
      rx_buffer[BP_ARG_POS] != ANS_ARG_ADDRESS_AND_TYPE ||
      rx_buffer[BP_LEN_POS] != ANS_LEN_ADDRESS_AND_TYPE) {
    Serial.println("  (unexpected answer header)");
    return false;
  }

  if (!OptaCrc8::verify(rx_buffer[BP_HEADER_DIM + ANS_LEN_ADDRESS_AND_TYPE],
                        rx_buffer, BP_HEADER_DIM + ANS_LEN_ADDRESS_AND_TYPE)) {
    Serial.println("  (CRC mismatch)");
    return false;
  }

  *reported_address = rx_buffer[BP_PAYLOAD_START_POS];
  *reported_type = rx_buffer[BP_PAYLOAD_START_POS + 1];
  return true;
}

/* -------------------------------------------------------------------------- */
/* Build and send a SET I2C ADDRESS request, moving the device currently at
 * "address" to "new_address". No answer is expected for this message. */
static void setAddress(uint8_t address, uint8_t new_address) {
  tx_buffer[BP_CMD_POS] = BP_CMD_SET;
  tx_buffer[BP_ARG_POS] = ARG_ADDRESS;
  tx_buffer[BP_LEN_POS] = LEN_ADDRESS;
  tx_buffer[BP_PAYLOAD_START_POS] = new_address;
  uint8_t tx_len = BP_HEADER_DIM + LEN_ADDRESS;
  tx_buffer[tx_len] = OptaCrc8::calc(tx_buffer, tx_len, 0);
  tx_len += 1;

  Wire.beginTransmission(address);
  for (int i = 0; i < tx_len; i++) {
    Wire.write(tx_buffer[i]);
  }
  Wire.endTransmission();
}

/* -------------------------------------------------------------------------- */
static void printAddressAndType(const char *label, uint8_t address,
                                uint8_t type) {
  Serial.print(label);
  Serial.print(": address=0x");
  Serial.print(address, HEX);
  Serial.print(" type=");
  Serial.println(type);
}

/* -------------------------------------------------------------------------- */
/*                                 SETUP                                      */
/* -------------------------------------------------------------------------- */
void setup() {
  /* --------------------------------------------------------------------------
   */
  Serial.begin(115200);
  delay(2000);
  Wire.begin();
  Wire.setClock(400000);

  Serial.println(
      "\n --------- TEST MezzaIn I2C Blueprint protocol -------------");

  bool passed = true;
  uint8_t address, type;

  /* 1. GET I2C ADDRESS AND TYPE at the default address */
  Serial.println("1) GET I2C ADDRESS AND TYPE @ default address (0x" +
                 String(OPTA_DEFAULT_SLAVE_I2C_ADDRESS, HEX) + ")");
  if (getAddressAndType(OPTA_DEFAULT_SLAVE_I2C_ADDRESS, &address, &type)) {
    printAddressAndType("   got", address, type);
    if (address != OPTA_DEFAULT_SLAVE_I2C_ADDRESS) {
      Serial.println("   FAILED: reported address does not match");
      passed = false;
    }
  } else {
    Serial.println("   FAILED: no/invalid answer");
    passed = false;
  }

  /* 2. SET I2C ADDRESS to NEW_ADDRESS */
  Serial.println("2) SET I2C ADDRESS -> 0x" + String(NEW_ADDRESS, HEX));
  setAddress(OPTA_DEFAULT_SLAVE_I2C_ADDRESS, NEW_ADDRESS);
  /* i2c_change_address() (MezzaIn main loop) applies the change roughly every
   * 1s, give it time. */
  delay(1500);

  /* 3. old address must be gone */
  Serial.println("3) GET I2C ADDRESS AND TYPE @ old address (expect failure)");
  if (getAddressAndType(OPTA_DEFAULT_SLAVE_I2C_ADDRESS, &address, &type)) {
    Serial.println("   FAILED: old address still answers");
    passed = false;
  } else {
    Serial.println("   OK: old address no longer answers");
  }

  /* 4. new address must answer, and report itself */
  Serial.println("4) GET I2C ADDRESS AND TYPE @ new address (0x" +
                 String(NEW_ADDRESS, HEX) + ")");
  if (getAddressAndType(NEW_ADDRESS, &address, &type)) {
    printAddressAndType("   got", address, type);
    if (address != NEW_ADDRESS) {
      Serial.println("   FAILED: reported address does not match");
      passed = false;
    }
  } else {
    Serial.println("   FAILED: no/invalid answer");
    passed = false;
  }

  Serial.println(passed ? "\n       TEST PASSED" : "\n       TEST FAILED");
  Serial.println("(loop() will keep polling the new address every 2s)");
}

/* -------------------------------------------------------------------------- */
/*                                  LOOP                                      */
/* -------------------------------------------------------------------------- */
void loop() {
  /* --------------------------------------------------------------------------
   */
  uint8_t address, type;
  if (getAddressAndType(NEW_ADDRESS, &address, &type)) {
    printAddressAndType("poll", address, type);
  } else {
    Serial.println("poll: no answer");
  }
  delay(2000);
}
