/*
 * Copyright (c) 2026 Arduino SA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ADC_MNG_H
#define ADC_MNG_H

#include <stdbool.h>
#include <stdint.h>

/* PA0..PA7 (ADC1_IN0..ADC1_IN7) followed by PB0, PB1 (ADC2_IN6, ADC2_IN7). */
#define ADC_MNG_NUM_ADC1_CHANNELS 8
#define ADC_MNG_NUM_ADC2_CHANNELS 2
#define ADC_MNG_NUM_CHANNELS \
  (ADC_MNG_NUM_ADC1_CHANNELS + ADC_MNG_NUM_ADC2_CHANNELS)

/* Sets up the 10 ADC channels (PA0..PA7, PB0, PB1) described in the
 * devicetree, then starts the background thread that continuously performs
 * the hardware ADC scans. Returns false if any peripheral fails to
 * initialize. */
bool adc_mng_setup(void);

/* Copies the latest complete set of raw measurements, in PA0..PA7, PB0, PB1
 * order, into out[ADC_MNG_NUM_CHANNELS]. Can be called safely at any time,
 * including while a new measurement is being acquired. */
void adc_mng_get_snapshot(uint32_t out[ADC_MNG_NUM_CHANNELS]);

#endif
