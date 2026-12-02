/* -------------------------------------------------------------------------- */
/* FILE NAME:   MezzaInProtocol.h
   DESCRIPTION: Blueprint protocol message defines specific to MezzaIn (the
                ARG_/LEN_ values the legacy Arduino Opta Controller/Expansion
                code does not already define in OptaModuleProtocol.h), used
                by firmwares/Common/i2c-mng.c.
   LICENSE:     Copyright (c) 2026 Arduino SA
                This Source Code Form is subject to the terms of the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.                              */
/* -------------------------------------------------------------------------- */

#ifndef MEZZAINPROTOCOL
#define MEZZAINPROTOCOL

#include "OptaAnalogProtocol.h"
#include "OptaDigitalProtocol.h"
#include "OptaModuleProtocol.h"
#include "adc-mng.h"
#include "spi-mng.h"

/* msg get voltage adc (single channel, GET): same ARG/LEN (and meaning - get
 * one analog/voltage channel reading) as OptaDigital's GET ANALOG INPUT
 * message, see OptaDigitalProtocol.h. */
#define ARG_GET_VOLTAGE_ADC ARG_OD_GET_ANALOG_INPUT
#define LEN_GET_VOLTAGE_ADC LEN_OD_GET_ANALOG_INPUT

/* answer get voltage adc: payload is the 16 bit raw ADC/voltage reading of
 * the requested channel. */
#define ANS_ARG_GET_VOLTAGE_ADC ARG_GET_VOLTAGE_ADC
#define ANS_LEN_GET_VOLTAGE_ADC 2

/* msg get ALL voltage adc (GET): same ARG/LEN (and meaning - get all
 * analog/voltage channel readings) as OptaDigital's GET ALL ANALOG INPUTS
 * message, see OptaDigitalProtocol.h. */
#define ARG_GET_ALL_VOLTAGE_ADC ARG_OD_GET_ALL_ANALOG_INPUTS
#define LEN_GET_ALL_VOLTAGE_ADC LEN_OD_GET_ALL_ANALOG_INPUTS

/* answer get ALL voltage adc: payload is the 16 bit raw ADC/voltage reading
 * of every channel (ADC_MNG_NUM_CHANNELS of them), in the same
 * silk-printed pin order returned by adc_mng_get_snapshot(). This differs
 * from OptaDigital's ANS_LEN_OD_GET_ALL_ANALOG_INPUTS (16 channels):
 * MezzaIn exposes ADC_MNG_NUM_CHANNELS channels instead. */
#define ANS_ARG_GET_ALL_VOLTAGE_ADC ARG_GET_ALL_VOLTAGE_ADC
#define ANS_LEN_GET_ALL_VOLTAGE_ADC (ADC_MNG_NUM_CHANNELS * 2)

/* msg get current adc (single channel, GET): same ARG/LEN (and meaning - get
 * one ADC channel reading, here a current-loop measurement coming from
 * MezzaInSub over SPI) as OptaAnalog's GET ADC message, see
 * OptaAnalogProtocol.h. */
#define ARG_GET_CURRENT_ADC ARG_OA_GET_ADC
#define LEN_GET_CURRENT_ADC LEN_OA_GET_ADC

/* answer get current adc: payload is the 16 bit raw ADC/current reading of
 * the requested channel. */
#define ANS_ARG_GET_CURRENT_ADC ARG_GET_CURRENT_ADC
#define ANS_LEN_GET_CURRENT_ADC 2

/* msg get ALL current adc (GET): same ARG/LEN (and meaning - get all ADC
 * channel readings) as OptaAnalog's GET ALL ADC message, see
 * OptaAnalogProtocol.h. */
#define ARG_GET_ALL_CURRENT_ADC ARG_OA_GET_ALL_ADC
#define LEN_GET_ALL_CURRENT_ADC LEN_OA_GET_ALL_ADC

/* answer get ALL current adc: payload is the 16 bit raw ADC/current reading
 * of every channel (SPI_MNG_NUM_MEASUREMENTS of them), in the same order
 * returned by spi_mng_get_snapshot(). */
#define ANS_ARG_GET_ALL_CURRENT_ADC ARG_GET_ALL_CURRENT_ADC
#define ANS_LEN_GET_ALL_CURRENT_ADC (SPI_MNG_NUM_MEASUREMENTS * 2)

/* ######################################################################## */
/* Physical value (engineering units) messages.                             */
/* Same answer layout as OptaAnalog's GET RTD message (channel byte followed
 * by a 4 byte IEEE-754 float, native byte order, see ARG_OA_GET_RTD /
 * OptaAnalog::parse_get_rtd_value() in OptaAnalog.cpp): a single channel
 * index selects the reading, the answer echoes it back together with the
 * float value. The "get all" variants instead return one float per channel,
 * with no channel byte (mirroring GET ALL ADC/GET ALL ANALOG INPUTS). New
 * ARG values are used since neither OptaDigital nor OptaAnalog have an
 * equivalent "get physical value" message to reuse.                        */
/* ######################################################################## */

/* Raw-ADC-to-volt conversion, see adc_mng_get_snapshot(): 12 bit ADC with a
 * 3.3V reference, scaled by the board's input voltage divider (3.4783):
 * (3.3 / 4095) * 3.4783. */
#define MEZZAIN_VOLTAGE_ADC_TO_VOLT 0.002803f

/* Raw-ADC-to-milliampere conversion, see spi_mng_get_snapshot(): current
 * (mA) = raw * MEZZAIN_CURRENT_ADC_TO_MA_FACTOR. */
#define MEZZAIN_CURRENT_ADC_TO_MA_FACTOR 0.0053724f

/* msg get voltage (single channel, GET): payload is the requested channel
 * index. */
#define ARG_GET_VOLTAGE 0x41
#define LEN_GET_VOLTAGE 1

/* answer get voltage: channel (1 byte) + voltage in volt (4 byte float). */
#define ANS_ARG_GET_VOLTAGE ARG_GET_VOLTAGE
#define ANS_LEN_GET_VOLTAGE 5
#define ANS_GET_VOLTAGE_CHANNEL_POS 0
#define ANS_GET_VOLTAGE_VALUE_POS 1

/* msg get ALL voltage (GET): no payload. */
#define ARG_GET_ALL_VOLTAGE 0x42
#define LEN_GET_ALL_VOLTAGE 0

/* answer get ALL voltage: one voltage in volt (4 byte float) per channel
 * (ADC_MNG_NUM_CHANNELS of them), in the same order returned by
 * adc_mng_get_snapshot(). */
#define ANS_ARG_GET_ALL_VOLTAGE ARG_GET_ALL_VOLTAGE
#define ANS_LEN_GET_ALL_VOLTAGE (ADC_MNG_NUM_CHANNELS * 4)

/* msg get current (single channel, GET): payload is the requested channel
 * index. */
#define ARG_GET_CURRENT 0x43
#define LEN_GET_CURRENT 1

/* answer get current: channel (1 byte) + current in milliampere (4 byte
 * float). */
#define ANS_ARG_GET_CURRENT ARG_GET_CURRENT
#define ANS_LEN_GET_CURRENT 5
#define ANS_GET_CURRENT_CHANNEL_POS 0
#define ANS_GET_CURRENT_VALUE_POS 1

/* msg get ALL current (GET): no payload. */
#define ARG_GET_ALL_CURRENT 0x44
#define LEN_GET_ALL_CURRENT 0

/* answer get ALL current: one current in milliampere (4 byte float) per
 * channel (SPI_MNG_NUM_MEASUREMENTS of them), in the same order returned by
 * spi_mng_get_snapshot(). */
#define ANS_ARG_GET_ALL_CURRENT ARG_GET_ALL_CURRENT
#define ANS_LEN_GET_ALL_CURRENT (SPI_MNG_NUM_MEASUREMENTS * 4)

/* ######################################################################## */
/* Current ADC "good signal" status message.                                */
/* The MSB of every SPI word reported by MezzaInSub (see SPI_MNG_GOOD_BIT)
 * flags whether the related current channel's measurement is trustworthy.
 * Whenever it is not, GET (ALL) CURRENT ADC / GET (ALL) CURRENT force the
 * raw/physical value to its maximum (0xFFFF / the float this maps to, see
 * current_adc_raw_value() in bp-msg-table.c) instead of returning a
 * meaningless sample; this message lets the controller also retrieve the
 * per-channel good/not-good flags directly.                                */
/* ######################################################################## */

/* msg get current adc good status (GET): no payload. Brand new message, not
 * handled by any legacy Opta expansion. */
#define ARG_GET_CURRENT_ADC_GOOD_STATUS 0x47
#define LEN_GET_CURRENT_ADC_GOOD_STATUS 0

/* answer get current adc good status: payload is a single byte bit mask,
 * bit i = channel i (of the SPI_MNG_NUM_MEASUREMENTS current channels),
 * 1 = signal good, 0 = signal not good. */
#define ANS_ARG_GET_CURRENT_ADC_GOOD_STATUS ARG_GET_CURRENT_ADC_GOOD_STATUS
#define ANS_LEN_GET_CURRENT_ADC_GOOD_STATUS 1

/* ######################################################################## */
/* Digital input (threshold on the voltage ADC channels) messages.          */
/* ######################################################################## */

/* Default threshold (volt, see MEZZAIN_VOLTAGE_ADC_TO_VOLT) above which a
 * voltage ADC channel is reported as an active digital input: a channel
 * reads "active" when its physical voltage is strictly greater than this
 * threshold, "inactive" otherwise. Changeable at runtime via the SET
 * DIGITAL INPUT THRESHOLD message. */
#define MEZZAIN_DEFAULT_DIGITAL_INPUT_THRESHOLD_VOLT 5.0f

/* msg get ALL digital inputs (GET): same ARG/LEN (and meaning - get all
 * digital input states compressed into a bit mask) as OptaDigital's GET
 * DIGITAL INPUTS message, see OptaDigitalProtocol.h. */
#define ARG_GET_ALL_DIGITAL_INPUTS ARG_OD_GET_DIGITAL_INPUTS
#define LEN_GET_ALL_DIGITAL_INPUTS LEN_OD_GET_DIGITAL_INPUTS

/* answer get ALL digital inputs: payload is a 16 bit mask (2 bytes, little
 * endian, bit i = channel i), same ANS_LEN as OptaDigital's GET DIGITAL
 * INPUTS (which also uses a 16 bit mask): large enough to cover MezzaIn's
 * ADC_MNG_NUM_CHANNELS (10) channels, the unused high bits are always 0. */
#define ANS_ARG_GET_ALL_DIGITAL_INPUTS ARG_GET_ALL_DIGITAL_INPUTS
#define ANS_LEN_GET_ALL_DIGITAL_INPUTS ANS_LEN_OD_GET_DIGITAL_INPUTS

/* msg get digital input (single channel, GET): payload is the requested
 * channel index. No OptaDigital/OptaAnalog equivalent exists (they only
 * expose a "get all" mask), so a new ARG value is used. */
#define ARG_GET_DIGITAL_INPUT 0x45
#define LEN_GET_DIGITAL_INPUT 1

/* answer get digital input: channel (1 byte, echoed back) + status (1 byte,
 * 1 = active/above threshold, 0 = inactive). */
#define ANS_ARG_GET_DIGITAL_INPUT ARG_GET_DIGITAL_INPUT
#define ANS_LEN_GET_DIGITAL_INPUT 2
#define ANS_GET_DIGITAL_INPUT_CHANNEL_POS 0
#define ANS_GET_DIGITAL_INPUT_STATUS_POS 1

/* msg set digital input threshold (SET): payload is the new threshold, in
 * volt, as a 4 byte IEEE-754 float. Brand new message, not handled by any
 * legacy Opta expansion. No answer is sent back (mirrors SET ADDRESS). */
#define ARG_SET_DIGITAL_INPUT_THRESHOLD 0x46
#define LEN_SET_DIGITAL_INPUT_THRESHOLD 4

/* ######################################################################## */
/* LED messages.                                                            */
/* ######################################################################## */

/* msg set LED status (SET): same ARG (and meaning - set every user LED's
 * on/off state from a single bitmask, bit i = LED i, 1 = on) as OptaAnalog's
 * SET LED message, see ARG_OA_SET_LED/OptaAnalog::parse_set_led() in
 * OptaAnalogProtocol.h/OptaAnalog.cpp. OptaAnalog uses a 1 byte bitmask
 * since it only has OA_NUMBER_OF_LEDS (8) LEDs; MezzaIn has NUM_OF_LEDS (10)
 * user LEDs (see led.h), so a 2 byte (16 bit, little-endian) bitmask is used
 * instead - the same adaptation already used by GET (ALL) VOLTAGE ADC / GET
 * ALL DIGITAL INPUTS for a different channel count than their OptaDigital/
 * OptaAnalog equivalent. */
#define ARG_SET_LED ARG_OA_SET_LED
#define LEN_SET_LED 2

/* answer set LED status: same 0 byte ACK as OptaAnalog's SET LED answer,
 * see ANS_ARG_OA_ACK/ANS_LEN_OA_ACK in OptaAnalogProtocol.h. */
#define ANS_ARG_SET_LED ANS_ARG_OA_ACK
#define ANS_LEN_SET_LED ANS_LEN_OA_ACK

/* ######################################################################## */
/* Reset messages.                                                          */
/* ######################################################################## */

/* msg reset i2c address (SET): same ARG/LEN (and meaning - force this
 * expansion back to its default I2C address, so it goes back to waiting
 * for a new one from the controller) as the legacy
 * Module::parse_reset_controller() message, see OptaModuleProtocol.h. The
 * payload must contain CONTROLLER_RESET_CODE as a safety check, otherwise
 * the message is ignored. No answer is sent back (mirrors SET ADDRESS). */
#define ARG_RESET_I2C_ADDRESS ARG_CONTROLLER_RESET
#define LEN_RESET_I2C_ADDRESS LEN_CONTROLLER_RESET

#endif
