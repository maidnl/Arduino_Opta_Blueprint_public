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
 * devicetree. Returns false if any peripheral fails to initialize. */
bool adc_mng_setup(void);

/* Performs one hardware scan over every ADC channel and publishes the
 * result. Meant to be called once per main-loop iteration, right next to
 * spi_tx(), so the local ADC readings and the SPI-sourced ones (the other
 * board's ADC readings) stay in sync with each other. Takes as long as the
 * two adc_read() calls (hardware conversion time), nothing more. */
void adc_mng_poll(void);

/* Copies the latest complete set of raw measurements, in silk-printed pin
 * order (see silk_position[] in adc-mng.c: measurements are remapped out
 * of hardware scan order so index N is the reading of silk-printed pin N),
 * into out[ADC_MNG_NUM_CHANNELS]. Can be called safely at any time,
 * including while a new measurement is being acquired. */
void adc_mng_get_snapshot(uint32_t out[ADC_MNG_NUM_CHANNELS]);

#endif
