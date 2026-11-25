/* -------------------------------------------------------------------------- */
/* FILE NAME:   InputCommonCfg.h
   AUTHOR:      Daniele Aimo
   EMAIL:       d.aimo@arduino.cc
   DATE:        20261125
   DESCRIPTION: Common configuration for the controller-side counterpart of
                the MezzaIn Zephyr expansion firmware (firmwares/MezzaIn).
   LICENSE:     Copyright (c) 2026 Arduino SA
                his Source Code Form is subject to the terms fo the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.
   NOTES:                                                                     */
/* -------------------------------------------------------------------------- */

#ifndef COMMONINPUT
#define COMMONINPUT

/* number of voltage/digital-input ADC channels sampled by MezzaIn itself,
 * see ADC_MNG_NUM_CHANNELS in firmwares/MezzaIn/src/adc-mng.h */
#define MEZZA_IN_VOLTAGE_IN_NUM 10
/* number of current ADC channels sampled by MezzaInSub and forwarded to
 * MezzaIn over SPI, see SPI_MNG_NUM_MEASUREMENTS in
 * firmwares/MezzaIn/src/spi-mng.h */
#define MEZZA_IN_CURRENT_IN_NUM 8
/* number of user LEDs, see NUM_OF_LEDS in firmwares/MezzaIn/src/led.h */
#define MEZZA_IN_LED_NUM 10

/* same default as MEZZAIN_DEFAULT_DIGITAL_INPUT_THRESHOLD_VOLT in
 * firmwares/MezzaIn/src/MezzaInProtocol.h */
#define MEZZA_IN_DEFAULT_DIGITAL_INPUT_THRESHOLD_VOLT 5.0f

#define MEZZA_IN_DESCRIPTION "ARDUINO MEZZA IN"

#endif
