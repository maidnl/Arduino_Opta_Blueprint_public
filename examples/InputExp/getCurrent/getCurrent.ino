/* -------------------------------------------------------------------------- */
/* FILE NAME:   getCurrent.ino
   AUTHOR:      Daniele Aimo
   EMAIL:       d.aimo@arduino.cc
   DATE:        20261202
   DESCRIPTION: This sketch shows how to get the current input values of an
                Input Expansion (MezzaIn), both the raw ADC reading and the
                physical value (in milliampere), reading either a single
                channel immediately or all channels together in 1 single I2C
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
    for (int i = 0; i < MEZZA_IN_CURRENT_IN_NUM; i++) {
      /* this performs an i2c transaction to get the raw ADC value of
       * channel i (sampled by MezzaInSub and forwarded over SPI) */
      int raw = ie.currentAdcRead(i);
      /* this performs another i2c transaction to get the physical current
       * (in milliampere) of channel i */
      float c = ie.pinCurrent(i);
      Serial.print("Channel ");
      Serial.print(i);
      Serial.print(": raw = ");
      Serial.print(raw);
      Serial.print(", current = ");
      Serial.print(c);
      Serial.println(" mA");
    }

    Serial.println("--- \"all together\" read (1 I2C transaction for every channel) ---");
    /* update the raw ADC value of every channel in 1 single I2C
     * transaction */
    ie.updateCurrentAdcInputs();
    /* update the physical current of every channel in 1 single I2C
     * transaction */
    ie.updateCurrentInputs();
    for (int i = 0; i < MEZZA_IN_CURRENT_IN_NUM; i++) {
      /* passing update = false just reads back the values already
       * retrieved above, without any further i2c transaction */
      int raw = ie.currentAdcRead(i, false);
      float c = ie.pinCurrent(i, false);
      Serial.print("Channel ");
      Serial.print(i);
      Serial.print(": raw = ");
      Serial.print(raw);
      Serial.print(", current = ");
      Serial.print(c);
      Serial.println(" mA");
    }
  } else {
    Serial.println("Input expansion not found");
  }

  delay(2000);
}
