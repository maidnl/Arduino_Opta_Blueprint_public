/*
 * Copyright (c) 2026 Arduino SA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ADC_MNG_H
#define ADC_MNG_H

#include <stdbool.h>
#include <stdint.h>

#define ADC_MNG_NUM_CHANNELS 8

/* Most significant bit of each measurement word reports the state of the
 * related "good" signal: 1 = signal good, 0 = signal not good. */
#define ADC_MNG_GOOD_BIT (1UL << 31)

/* Sets up the 8 ADC channels and the 8 "good" signal GPIOs described in the
 * devicetree. Returns false if any peripheral fails to initialize. */
bool adc_mng_setup(void);

/* Performs one hardware scan over all 8 ADC channels, merges in the latest
 * "good" signal mask, and publishes the result. Meant to be called once
 * per main-loop iteration, next to adc_mng_poll_good_signals(). */
void adc_mng_poll(void);

/* Samples all the "good" signal GPIOs and updates the mask that is merged
 * into the next completed ADC measurement set. Meant to be invoked
 * repeatedly (e.g. from the main loop) so the good/not-good state is kept
 * up to date continuously. */
void adc_mng_poll_good_signals(void);

/* Copies the latest complete set of measurements (ADC value in the lower
 * bits, good flag in the MSB), in silk-printed pin order (see
 * silk_position[] in adc-mng.c), into out[ADC_MNG_NUM_CHANNELS]. Can be
 * called safely at any time, including while a new measurement is being
 * acquired, and from ISR context (e.g. from the SPI transfer-complete
 * callback, which the Zephyr STM32 SPI driver invokes directly from its
 * interrupt handler). */
void adc_mng_get_snapshot(uint32_t out[ADC_MNG_NUM_CHANNELS]);

#endif
