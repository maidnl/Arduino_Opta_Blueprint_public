#include "detect-mng.h"

#define ZEPHYR_USER_NODE DT_PATH(zephyr_user)

/* Extract the GPIO specifications */
static const struct gpio_dt_spec detect_in =
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, detect_in_gpios);
static const struct gpio_dt_spec detect_out =
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, detect_out_gpios);

static bool detect_in_low_st = true;

bool detect_setup() {
  if (!gpio_is_ready_dt(&detect_in) || !gpio_is_ready_dt(&detect_out)) {
    return false;
  }

  int ret = gpio_pin_configure_dt(&detect_in, GPIO_OUTPUT_ACTIVE);
  detect_in_low_st = true;

  if (ret < 0) {
    return false;
  }

  ret = gpio_pin_configure_dt(&detect_out, GPIO_INPUT | GPIO_PULL_UP);
  if (ret < 0) {
    return false;
  }
  return true;
}

bool is_detect_out_low() {
  if (gpio_pin_get_dt(&detect_out)) {
    return true;
  }
  return false;
}

void set_detect_in(bool low) {
  if (low) {
    gpio_pin_set_dt(&detect_in, 1);
    detect_in_low_st = true;
  } else {
    gpio_pin_set_dt(&detect_in, 0);
    detect_in_low_st = false;
  }
}

void toggle_detect_out() {
  int ret = gpio_pin_configure_dt(&detect_out, GPIO_OUTPUT_ACTIVE);
  if (ret < 0) {
    return;
  }
  k_msleep(OM_DETECT_OUT_LOW_TIME);
  ret = gpio_pin_configure_dt(&detect_out, GPIO_INPUT | GPIO_PULL_UP);
  if (ret < 0) {
    return;
  }
}

/* Temporarily switches detect_in to input so it can sense whatever level is
 * actually present on the line (e.g. forced by the controller/a previous
 * device in the chain), then restores it as an output driven to whatever
 * logical level set_detect_in() last commanded (detect_in_low_st): unlike
 * the previous implementation, this never forces a new level of its own,
 * it only reads. */
bool is_detect_in_low() {
  bool rv = false;

  int ret = gpio_pin_configure_dt(&detect_in, GPIO_INPUT | GPIO_PULL_UP);
  if (ret < 0) {
    return false;
  }
  int count = 0;
  while (gpio_pin_get_dt(&detect_in)) {
    k_msleep(1);
    count++;
    if (count >= 10) {
      rv = true;
      break;
    }
  }
  gpio_pin_configure_dt(&detect_in,
                        detect_in_low_st ? GPIO_OUTPUT_ACTIVE
                                          : GPIO_OUTPUT_INACTIVE);
  return rv;
}
