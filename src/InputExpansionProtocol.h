/* -------------------------------------------------------------------------- */
/* FILE NAME:   InputExpansionProtocol.h
   AUTHOR:      Daniele Aimo
   EMAIL:       d.aimo@arduino.cc
   DATE:        20261125
   DESCRIPTION: Blueprint protocol ARG_/LEN_/ANS_ defines for InputExpansion,
                the controller-side counterpart of the MezzaIn Zephyr
                expansion firmware. These values MUST stay in sync with
                firmwares/MezzaIn/src/MezzaInProtocol.h (the firmware side):
                every define below reuses the exact same numeric value as its
                MezzaIn counterpart.
   LICENSE:     Copyright (c) 2026 Arduino SA
                his Source Code Form is subject to the terms fo the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.
   NOTES:                                                                     */
/* -------------------------------------------------------------------------- */

#ifndef INPUTEXPANSIONPROTOCOL
#define INPUTEXPANSIONPROTOCOL

#include "InputCommonCfg.h"
#include "OptaAnalogProtocol.h"
#include "OptaDigitalProtocol.h"
#include "OptaModuleProtocol.h"

/* msg get voltage adc (single channel, GET): same ARG/LEN as OptaDigital's
 * GET ANALOG INPUT message. */
#define ARG_GET_VOLTAGE_ADC ARG_OD_GET_ANALOG_INPUT
#define LEN_GET_VOLTAGE_ADC LEN_OD_GET_ANALOG_INPUT
#define ANS_ARG_GET_VOLTAGE_ADC ARG_GET_VOLTAGE_ADC
#define ANS_LEN_GET_VOLTAGE_ADC 2

/* msg get ALL voltage adc (GET): same ARG/LEN as OptaDigital's GET ALL
 * ANALOG INPUTS message; the answer is MEZZA_IN_VOLTAGE_IN_NUM (10) raw
 * 16 bit channels instead of OptaDigital's 16. */
#define ARG_GET_ALL_VOLTAGE_ADC ARG_OD_GET_ALL_ANALOG_INPUTS
#define LEN_GET_ALL_VOLTAGE_ADC LEN_OD_GET_ALL_ANALOG_INPUTS
#define ANS_ARG_GET_ALL_VOLTAGE_ADC ARG_GET_ALL_VOLTAGE_ADC
#define ANS_LEN_GET_ALL_VOLTAGE_ADC (MEZZA_IN_VOLTAGE_IN_NUM * 2)

/* msg get current adc (single channel, GET): same ARG/LEN as OptaAnalog's
 * GET ADC message. */
#define ARG_GET_CURRENT_ADC ARG_OA_GET_ADC
#define LEN_GET_CURRENT_ADC LEN_OA_GET_ADC
#define ANS_ARG_GET_CURRENT_ADC ARG_GET_CURRENT_ADC
#define ANS_LEN_GET_CURRENT_ADC 2

/* msg get ALL current adc (GET): same ARG/LEN as OptaAnalog's GET ALL ADC
 * message; the answer is MEZZA_IN_CURRENT_IN_NUM (8) raw 16 bit channels. */
#define ARG_GET_ALL_CURRENT_ADC ARG_OA_GET_ALL_ADC
#define LEN_GET_ALL_CURRENT_ADC LEN_OA_GET_ALL_ADC
#define ANS_ARG_GET_ALL_CURRENT_ADC ARG_GET_ALL_CURRENT_ADC
#define ANS_LEN_GET_ALL_CURRENT_ADC (MEZZA_IN_CURRENT_IN_NUM * 2)

/* ######################################################################## */
/* Physical value (engineering units) messages: new ARG values, no existing
 * OptaDigital/OptaAnalog message returns a physical value. Single-channel
 * answer layout mirrors OptaAnalog's GET RTD message: channel (1 byte,
 * echoed back) + value (4 byte IEEE-754 float, native byte order); the "get
 * all" variant has no channel byte, just one float per channel.           */
/* ######################################################################## */

#define ARG_GET_VOLTAGE 0x41
#define LEN_GET_VOLTAGE 1
#define ANS_ARG_GET_VOLTAGE ARG_GET_VOLTAGE
#define ANS_LEN_GET_VOLTAGE 5
/* firmware's ANS_GET_VOLTAGE_CHANNEL_POS/VALUE_POS (0/1) are relative to
 * ans_payload (= &tx_buffer[BP_PAYLOAD_START_POS]); ctrl->getRx()/setTx()
 * instead index the whole frame, so the controller side needs the
 * BP_PAYLOAD_START_POS offset added back in, exactly like
 * ANS_OA_GET_RTD_CHANNEL_POS/VALUE_POS do in OptaAnalogProtocol.h. */
#define ANS_GET_VOLTAGE_CHANNEL_POS (BP_PAYLOAD_START_POS + 0)
#define ANS_GET_VOLTAGE_VALUE_POS (BP_PAYLOAD_START_POS + 1)

#define ARG_GET_ALL_VOLTAGE 0x42
#define LEN_GET_ALL_VOLTAGE 0
#define ANS_ARG_GET_ALL_VOLTAGE ARG_GET_ALL_VOLTAGE
#define ANS_LEN_GET_ALL_VOLTAGE (MEZZA_IN_VOLTAGE_IN_NUM * 4)

#define ARG_GET_CURRENT 0x43
#define LEN_GET_CURRENT 1
#define ANS_ARG_GET_CURRENT ARG_GET_CURRENT
#define ANS_LEN_GET_CURRENT 5
#define ANS_GET_CURRENT_CHANNEL_POS (BP_PAYLOAD_START_POS + 0)
#define ANS_GET_CURRENT_VALUE_POS (BP_PAYLOAD_START_POS + 1)

#define ARG_GET_ALL_CURRENT 0x44
#define LEN_GET_ALL_CURRENT 0
#define ANS_ARG_GET_ALL_CURRENT ARG_GET_ALL_CURRENT
#define ANS_LEN_GET_ALL_CURRENT (MEZZA_IN_CURRENT_IN_NUM * 4)

/* ######################################################################## */
/* Current ADC "good signal" status message: new ARG, no OptaDigital/
 * OptaAnalog equivalent exists. Answer is a single byte bit mask, bit i =
 * channel i, 1 = signal good, 0 = signal not good (MEZZA_IN_CURRENT_IN_NUM
 * channels). When a channel's signal is not good, GET (ALL) CURRENT ADC /
 * GET (ALL) CURRENT already report that channel's raw/physical value
 * forced to its maximum (0xFFFF / the corresponding float) instead.       */
/* ######################################################################## */

#define ARG_GET_CURRENT_ADC_GOOD_STATUS 0x47
#define LEN_GET_CURRENT_ADC_GOOD_STATUS 0
#define ANS_ARG_GET_CURRENT_ADC_GOOD_STATUS ARG_GET_CURRENT_ADC_GOOD_STATUS
#define ANS_LEN_GET_CURRENT_ADC_GOOD_STATUS 1

/* ######################################################################## */
/* Digital input (threshold on the voltage ADC channels) messages.          */
/* ######################################################################## */

/* msg get ALL digital inputs (GET): same ARG/LEN as OptaDigital's GET
 * DIGITAL INPUTS message; only the low MEZZA_IN_VOLTAGE_IN_NUM (10) bits
 * are ever set. */
#define ARG_GET_ALL_DIGITAL_INPUTS ARG_OD_GET_DIGITAL_INPUTS
#define LEN_GET_ALL_DIGITAL_INPUTS LEN_OD_GET_DIGITAL_INPUTS
#define ANS_ARG_GET_ALL_DIGITAL_INPUTS ARG_GET_ALL_DIGITAL_INPUTS
#define ANS_LEN_GET_ALL_DIGITAL_INPUTS ANS_LEN_OD_GET_DIGITAL_INPUTS

/* msg get digital input (single channel, GET): new ARG, no OptaDigital/
 * OptaAnalog equivalent exists (they only expose a "get all" mask). */
#define ARG_GET_DIGITAL_INPUT 0x45
#define LEN_GET_DIGITAL_INPUT 1
#define ANS_ARG_GET_DIGITAL_INPUT ARG_GET_DIGITAL_INPUT
#define ANS_LEN_GET_DIGITAL_INPUT 2
#define ANS_GET_DIGITAL_INPUT_CHANNEL_POS (BP_PAYLOAD_START_POS + 0)
#define ANS_GET_DIGITAL_INPUT_STATUS_POS (BP_PAYLOAD_START_POS + 1)

/* msg set digital input threshold (SET): payload is the new threshold, in
 * volt, as a 4 byte IEEE-754 float. No answer. */
#define ARG_SET_DIGITAL_INPUT_THRESHOLD 0x46
#define LEN_SET_DIGITAL_INPUT_THRESHOLD 4

/* ######################################################################## */
/* LED messages.                                                            */
/* ######################################################################## */

/* msg set LED status (SET): same ARG (and meaning) as OptaAnalog's SET LED
 * message, but with a 2 byte (16 bit, little-endian) bitmask instead of 1
 * byte, since MezzaIn has MEZZA_IN_LED_NUM (10) user LEDs instead of
 * OptaAnalog's 8. */
#define ARG_SET_LED ARG_OA_SET_LED
#define LEN_SET_LED 2
#define ANS_ARG_SET_LED ANS_ARG_OA_ACK
#define ANS_LEN_SET_LED ANS_LEN_OA_ACK

/* ######################################################################## */
/* Reset message.                                                           */
/* ######################################################################## */

/* msg reset i2c address (SET): same ARG/LEN as the legacy
 * Module::parse_reset_controller() message, see OptaModuleProtocol.h. */
#define ARG_RESET_I2C_ADDRESS ARG_CONTROLLER_RESET
#define LEN_RESET_I2C_ADDRESS LEN_CONTROLLER_RESET

#endif
