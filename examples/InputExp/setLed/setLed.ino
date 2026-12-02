/* -------------------------------------------------------------------------- */
/* FILE NAME:   setLed.ino
   AUTHOR:      Daniele Aimo
   EMAIL:       d.aimo@arduino.cc
   DATE:        20261202
   DESCRIPTION: This sketch shows how to set the user LEDs of an Input
                Expansion (MezzaIn): every LED is switched on one by one,
                then switched back off in the inverted order (the last LED
                switched on is the first one switched off).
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
    /* switch the LEDs on one by one, 0 .. MEZZA_IN_LED_NUM - 1 */
    for (int led = 0; led < MEZZA_IN_LED_NUM; led++) {
      /* update = true: the new status is immediately transferred to the
       * expansion (1 single I2C transaction for this LED) */
      ie.setLed(led, true, true);
      delay(300);
    }

    /* switch the LEDs back off in the inverted order: the last LED
     * switched on (MEZZA_IN_LED_NUM - 1) is the first one switched off */
    for (int led = MEZZA_IN_LED_NUM - 1; led >= 0; led--) {
      ie.setLed(led, false, true);
      delay(300);
    }
  } else {
    Serial.println("Input expansion not found");
    delay(1000);
  }
}
