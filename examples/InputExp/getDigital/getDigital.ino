/* -------------------------------------------------------------------------- */
/* FILE NAME:   getDigital.ino
   AUTHOR:      Daniele Aimo
   EMAIL:       d.aimo@arduino.cc
   DATE:        20261202
   DESCRIPTION: This sketch shows how to get the digital input status of an
                Input Expansion (MezzaIn) - a voltage channel is reported as
                an active digital input whenever its physical voltage is
                above a threshold, which can be changed at runtime via
                setDigitalInputThreshold().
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

/* voltage threshold (in volt) above which a channel is reported as an
 * active digital input */
#define DIGITAL_INPUT_THRESHOLD_VOLT 3.0f

/* -------------------------------------------------------------------------- */
/*                                 SETUP                                      */
/* -------------------------------------------------------------------------- */
void setup() {
  /* --------------------------------------------------------------------------
   */
  Serial.begin(115200);
  delay(2000);

  OptaController.begin();
}

/* -------------------------------------------------------------------------- */
/*                                  LOOP                                      */
/* -------------------------------------------------------------------------- */
void loop() {
  /* --------------------------------------------------------------------------
   */
  OptaController.update();

  InputExpansion ie = OptaController.getExpansion(INPUT_EXPANSION_POSITION);

  /* always check for the validity of the expansion */
  if (ie) {
    static bool threshold_set = false;
    if (!threshold_set) {
      /* set the threshold once: this is a SET message, it is not read back
       * by digitalRead()/updateDigitalInputs() below */
      ie.setDigitalInputThreshold(DIGITAL_INPUT_THRESHOLD_VOLT);
      threshold_set = true;
    }

    /* this will update the status of all the digital inputs in 1 single
     * I2C transaction; the same can be achieved using digitalRead() with
     * its update argument equal true, however in that case multiple i2c
     * transactions would be performed without reason */
    ie.updateDigitalInputs();

    for (int i = 0; i < MEZZA_IN_VOLTAGE_IN_NUM; i++) {
      /* this will just return the (already updated) status of channel i,
       * no further i2c transaction is performed since update defaults to
       * false */
      PinStatus v = ie.digitalRead(i);

      if (v == HIGH) {
        Serial.print("HH");
      } else {
        Serial.print("LL");
      }
      Serial.print(' ');
    }
    Serial.println();
  } else {
    Serial.println("Input expansion not found");
  }

  delay(1000);
}
