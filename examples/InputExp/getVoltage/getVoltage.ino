/* -------------------------------------------------------------------------- */
/* FILE NAME:   getVoltage.ino
   AUTHOR:      Daniele Aimo
   EMAIL:       d.aimo@arduino.cc
   DATE:        20261202
   DESCRIPTION: This sketch shows how to get the voltage input values of an
                Input Expansion (MezzaIn), both the raw ADC reading and the
                physical value (in volt), reading either a single channel
                immediately or all channels together in 1 single I2C
                transaction.
   LICENSE:     Copyright (c) 2026 Arduino SA
                This Source Code Form is subject to the terms fo the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.
   NOTES:                                                                     */
/* -------------------------------------------------------------------------- */

#include "OptaBlue.h"

using namespace Opta;

/* position (0-based) of the Input Expansion in the expansion chain */
#define INPUT_EXPANSION_POSITION 0

/* -------------------------------------------------------------------------- */
/*                                 SETUP                                      */
/* -------------------------------------------------------------------------- */
void setup() {
  /* -------------------------------------------------------------------------- */
  Serial.begin(115200);
  delay(2000);

  OptaController.begin();
}

/* -------------------------------------------------------------------------- */
/*                                  LOOP                                      */
/* -------------------------------------------------------------------------- */
void loop() {
  /* -------------------------------------------------------------------------- */
  OptaController.update();

  InputExpansion ie = OptaController.getExpansion(INPUT_EXPANSION_POSITION);

  /* always check for the validity of the expansion */
  if (ie) {
    Serial.println("--- immediate read (1 I2C transaction per channel) ---");
    for (int i = 0; i < MEZZA_IN_VOLTAGE_IN_NUM; i++) {
      /* this performs an i2c transaction to get the raw ADC value of
       * channel i */
      int raw = ie.voltageAdcRead(i);
      /* this performs another i2c transaction to get the physical voltage
       * (in volt) of channel i */
      float v = ie.pinVoltage(i);
      Serial.print("Channel ");
      Serial.print(i);
      Serial.print(": raw = ");
      Serial.print(raw);
      Serial.print(", voltage = ");
      Serial.print(v);
      Serial.println(" V");
    }

    Serial.println("--- \"all together\" read (1 I2C transaction for every channel) ---");
    /* update the raw ADC value of every channel in 1 single I2C
     * transaction */
    ie.updateVoltageAdcInputs();
    /* update the physical voltage of every channel in 1 single I2C
     * transaction */
    ie.updateVoltageInputs();
    for (int i = 0; i < MEZZA_IN_VOLTAGE_IN_NUM; i++) {
      /* passing update = false just reads back the values already
       * retrieved above, without any further i2c transaction */
      int raw = ie.voltageAdcRead(i, false);
      float v = ie.pinVoltage(i, false);
      Serial.print("Channel ");
      Serial.print(i);
      Serial.print(": raw = ");
      Serial.print(raw);
      Serial.print(", voltage = ");
      Serial.print(v);
      Serial.println(" V");
    }
  } else {
    Serial.println("Input expansion not found");
  }

  delay(2000);
}
