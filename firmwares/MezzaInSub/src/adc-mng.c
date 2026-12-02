/*
 * Copyright (c) 2026 Arduino SA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "adc-mng.h"
#include "zephyr/sleep.h"

#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

LOG_MODULE_REGISTER(adc_mng, LOG_LEVEL_INF);

#define ZEPHYR_USER_NODE DT_PATH(zephyr_user)
#define ADC_RESOLUTION 12

#define ADC_THREAD_STACK_SIZE 1024
/* Higher priority (lower number) than the main thread: the acquisition
 * thread blocks on the hardware conversion-complete interrupt while
 * adc_read() is in progress, which is when the lower priority main loop
 * (good-signal polling, LED, SPI housekeeping) actually runs. */
#define ADC_THREAD_PRIORITY 4

static const struct device *adc_dev = DEVICE_DT_GET(DT_NODELABEL(adc1));

/* "Good" indicator GPIOs, one per ADC channel, active low as per
 * devicetree. */
static const struct gpio_dt_spec good_gpios[ADC_MNG_NUM_CHANNELS] = {
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, adc1_good_gpios),
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, adc2_good_gpios),
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, adc3_good_gpios),
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, adc4_good_gpios),
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, adc5_good_gpios),
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, adc6_good_gpios),
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, adc7_good_gpios),
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, adc8_good_gpios),
};

/* Bitmask of the channels currently reported as "good". Only ever written
 * by adc_mng_poll_good_signals() (main loop) and read by the acquisition
 * thread, so an atomic variable is enough: no mutex required. */
static atomic_t good_mask;

/* Raw sample buffer for a single hardware scan across all 8 channels. One
 * adc_read() call samples every selected channel in hardware, without CPU
 * intervention in between. */
static int16_t raw_samples[ADC_MNG_NUM_CHANNELS];

static const struct adc_sequence sequence = {
    .channels = BIT_MASK(ADC_MNG_NUM_CHANNELS),
    .buffer = raw_samples,
    .buffer_size = sizeof(raw_samples),
    .resolution = ADC_RESOLUTION,
};

/* Double buffer: measurements[fill_idx] is being assembled by the
 * acquisition thread while measurements[fill_idx ^ 1] holds the latest
 * complete, ready-to-send set. meas_lock only guards the short pointer
 * swap / snapshot copy below, never the (slow) ADC acquisition itself. */
static uint32_t measurements[2][ADC_MNG_NUM_CHANNELS];
static uint8_t ready_idx;
static struct k_spinlock meas_lock;

static K_THREAD_STACK_DEFINE(adc_thread_stack, ADC_THREAD_STACK_SIZE);
static struct k_thread adc_thread_data;

static bool adc_channels_setup(void) {
  if (!device_is_ready(adc_dev)) {
    LOG_ERR("ADC device not ready");
    return false;
  }

  for (uint8_t ch = 0; ch < ADC_MNG_NUM_CHANNELS; ch++) {
    struct adc_channel_cfg ch_cfg = {
        .gain = ADC_GAIN_1,
        .reference = ADC_REF_INTERNAL,
        .acquisition_time = ADC_ACQ_TIME_DEFAULT,
        .channel_id = ch,
    };

    int err = adc_channel_setup(adc_dev, &ch_cfg);
    if (err < 0) {
      LOG_ERR("Failed to setup ADC channel %u: %d", ch, err);
      return false;
    }
  }

  return true;
}

static bool good_gpios_setup(void) {
  for (uint8_t i = 0; i < ADC_MNG_NUM_CHANNELS; i++) {
    if (!gpio_is_ready_dt(&good_gpios[i])) {
      LOG_ERR("Good-signal GPIO %u not ready", i);
      return false;
    }

    int err = gpio_pin_configure_dt(&good_gpios[i], GPIO_INPUT);
    if (err < 0) {
      LOG_ERR("Failed to configure good-signal GPIO %u: %d", i, err);
      return false;
    }
  }

  return true;
}

void adc_mng_poll_good_signals(void) {
  uint32_t mask = 0;

  for (uint8_t i = 0; i < ADC_MNG_NUM_CHANNELS; i++) {
    if (gpio_pin_get_dt(&good_gpios[i]) > 0) {
      mask |= BIT(i);
    }
  }

  atomic_set(&good_mask, mask);
}

void adc_mng_get_snapshot(uint32_t out[ADC_MNG_NUM_CHANNELS]) {
  k_spinlock_key_t key = k_spin_lock(&meas_lock);
  memcpy(out, measurements[ready_idx], sizeof(measurements[ready_idx]));
  k_spin_unlock(&meas_lock, key);
}

static void adc_acquisition_thread(void *p1, void *p2, void *p3) {
  ARG_UNUSED(p1);
  ARG_UNUSED(p2);
  ARG_UNUSED(p3);

  while (1) {
    /* A single adc_read() triggers one hardware scan over all 8 selected
     * channels; the conversion and channel multiplexing is carried out
     * entirely by the ADC peripheral while this thread blocks. */
    int err = adc_read(adc_dev, &sequence);
    if (err < 0) {
      LOG_ERR("ADC read failed: %d", err);
      k_msleep(10);
      continue;
    }

    uint32_t mask = atomic_get(&good_mask);

    /* Not yet exposed to readers (adc_mng_get_snapshot() only ever reads
     * measurements[ready_idx]), so it is safe to fill it in directly,
     * without a local staging array or holding meas_lock. */
    uint8_t fill_idx = ready_idx ^ 1;

    for (uint8_t i = 0; i < ADC_MNG_NUM_CHANNELS; i++) {
      uint32_t value = (uint16_t)raw_samples[i];

      if (mask & BIT(i)) {
        value |= ADC_MNG_GOOD_BIT;
      }

      measurements[fill_idx][i] = value;
    }

    /* Publish the now-complete buffer: this single-word update is the
     * only part that needs to be mutually exclusive with a concurrent
     * snapshot read. */
    k_spinlock_key_t key = k_spin_lock(&meas_lock);
    ready_idx = fill_idx;
    k_spin_unlock(&meas_lock, key);
  }
}

bool adc_mng_setup(void) {
  if (!adc_channels_setup() || !good_gpios_setup()) {
    return false;
  }
  k_thread_create(&adc_thread_data, adc_thread_stack,
                  K_THREAD_STACK_SIZEOF(adc_thread_stack),
                  adc_acquisition_thread, NULL, NULL, NULL, ADC_THREAD_PRIORITY,
                  0, K_NO_WAIT);
  k_thread_name_set(&adc_thread_data, "adc_acq");
  return true;
}
