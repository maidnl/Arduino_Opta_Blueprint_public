/*
 * Copyright (c) 2026 Arduino SA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "adc-mng.h"

#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

LOG_MODULE_REGISTER(adc_mng, LOG_LEVEL_INF);

#define ADC_RESOLUTION 12

#define ADC_THREAD_STACK_SIZE 1024
/* Higher priority (lower number) than the main thread: the acquisition
 * thread blocks on the hardware conversion-complete interrupt while
 * adc_read() is in progress, which is when the lower priority main loop
 * actually runs. */
#define ADC_THREAD_PRIORITY 4

/* PB0/PB1 are wired to ADC2_IN6/ADC2_IN7, not the first two channels of
 * adc2. */
#define ADC2_CHANNEL_PB0 6
#define ADC2_CHANNEL_PB1 7

static const struct device *adc1_dev = DEVICE_DT_GET(DT_NODELABEL(adc1));
static const struct device *adc2_dev = DEVICE_DT_GET(DT_NODELABEL(adc2));

/* Raw sample buffers for a single hardware scan across the channels of
 * each ADC instance. One adc_read() call samples every selected channel in
 * hardware, without CPU intervention in between. */
static int16_t raw_samples_adc1[ADC_MNG_NUM_ADC1_CHANNELS];
static int16_t raw_samples_adc2[ADC_MNG_NUM_ADC2_CHANNELS];

static const struct adc_sequence sequence_adc1 = {
    .channels = BIT_MASK(ADC_MNG_NUM_ADC1_CHANNELS),
    .buffer = raw_samples_adc1,
    .buffer_size = sizeof(raw_samples_adc1),
    .resolution = ADC_RESOLUTION,
};

static const struct adc_sequence sequence_adc2 = {
    .channels = BIT(ADC2_CHANNEL_PB0) | BIT(ADC2_CHANNEL_PB1),
    .buffer = raw_samples_adc2,
    .buffer_size = sizeof(raw_samples_adc2),
    .resolution = ADC_RESOLUTION,
};

/* Double buffer: voltage_measurement_raw[fill_idx] is being assembled by
 * the acquisition thread while voltage_measurement_raw[fill_idx ^ 1] holds
 * the latest complete, ready-to-send set, in PA0..PA7, PB0, PB1 order.
 * meas_lock only guards the short pointer swap / snapshot copy below,
 * never the (slow) ADC acquisition itself. */
static uint32_t voltage_measurement_raw[2][ADC_MNG_NUM_CHANNELS];
static uint8_t ready_idx;
static struct k_mutex meas_lock;

static K_THREAD_STACK_DEFINE(adc_thread_stack, ADC_THREAD_STACK_SIZE);
static struct k_thread adc_thread_data;

static bool adc_channels_setup(void) {
  if (!device_is_ready(adc1_dev)) {
    LOG_ERR("ADC1 device not ready");
    return false;
  }

  if (!device_is_ready(adc2_dev)) {
    LOG_ERR("ADC2 device not ready");
    return false;
  }

  for (uint8_t ch = 0; ch < ADC_MNG_NUM_ADC1_CHANNELS; ch++) {
    struct adc_channel_cfg ch_cfg = {
        .gain = ADC_GAIN_1,
        .reference = ADC_REF_INTERNAL,
        .acquisition_time = ADC_ACQ_TIME_DEFAULT,
        .channel_id = ch,
    };

    int err = adc_channel_setup(adc1_dev, &ch_cfg);
    if (err < 0) {
      LOG_ERR("Failed to setup ADC1 channel %u: %d", ch, err);
      return false;
    }
  }

  static const uint8_t adc2_channel_ids[ADC_MNG_NUM_ADC2_CHANNELS] = {
      ADC2_CHANNEL_PB0,
      ADC2_CHANNEL_PB1,
  };

  for (uint8_t i = 0; i < ADC_MNG_NUM_ADC2_CHANNELS; i++) {
    struct adc_channel_cfg ch_cfg = {
        .gain = ADC_GAIN_1,
        .reference = ADC_REF_INTERNAL,
        .acquisition_time = ADC_ACQ_TIME_DEFAULT,
        .channel_id = adc2_channel_ids[i],
    };

    int err = adc_channel_setup(adc2_dev, &ch_cfg);
    if (err < 0) {
      LOG_ERR("Failed to setup ADC2 channel %u: %d", adc2_channel_ids[i],
              err);
      return false;
    }
  }

  return true;
}

void adc_mng_get_snapshot(uint32_t out[ADC_MNG_NUM_CHANNELS]) {
  k_mutex_lock(&meas_lock, K_FOREVER);
  memcpy(out, voltage_measurement_raw[ready_idx],
         sizeof(voltage_measurement_raw[ready_idx]));
  k_mutex_unlock(&meas_lock);
}

static void adc_acquisition_thread(void *p1, void *p2, void *p3) {
  ARG_UNUSED(p1);
  ARG_UNUSED(p2);
  ARG_UNUSED(p3);

  while (1) {
    /* Each adc_read() triggers one hardware scan over all the selected
     * channels of that ADC instance; the conversion and channel
     * multiplexing is carried out entirely by the ADC peripheral while
     * this thread blocks. */
    int err = adc_read(adc1_dev, &sequence_adc1);
    if (err < 0) {
      LOG_ERR("ADC1 read failed: %d", err);
      k_msleep(10);
      continue;
    }

    err = adc_read(adc2_dev, &sequence_adc2);
    if (err < 0) {
      LOG_ERR("ADC2 read failed: %d", err);
      k_msleep(10);
      continue;
    }

    /* Not yet exposed to readers (adc_mng_get_snapshot() only ever reads
     * voltage_measurement_raw[ready_idx]), so it is safe to fill it in
     * directly, without a local staging array or holding meas_lock. */
    uint8_t fill_idx = ready_idx ^ 1;

    for (uint8_t i = 0; i < ADC_MNG_NUM_ADC1_CHANNELS; i++) {
      voltage_measurement_raw[fill_idx][i] = (uint16_t)raw_samples_adc1[i];
    }

    for (uint8_t i = 0; i < ADC_MNG_NUM_ADC2_CHANNELS; i++) {
      voltage_measurement_raw[fill_idx][ADC_MNG_NUM_ADC1_CHANNELS + i] =
          (uint16_t)raw_samples_adc2[i];
    }

    /* Publish the now-complete buffer: this single-word update is the
     * only part that needs to be mutually exclusive with a concurrent
     * snapshot read. */
    k_mutex_lock(&meas_lock, K_FOREVER);
    ready_idx = fill_idx;
    k_mutex_unlock(&meas_lock);
  }
}

bool adc_mng_setup(void) {
  k_mutex_init(&meas_lock);

  if (!adc_channels_setup()) {
    return false;
  }

  k_thread_create(&adc_thread_data, adc_thread_stack,
                  K_THREAD_STACK_SIZEOF(adc_thread_stack),
                  adc_acquisition_thread, NULL, NULL, NULL,
                  ADC_THREAD_PRIORITY, 0, K_NO_WAIT);
  k_thread_name_set(&adc_thread_data, "adc_acq");

  return true;
}
