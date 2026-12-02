/* the module handles all the LEDs present on Arduino Mezza In both the
 * charlieplexed ones and the the 3 relate to RGB LED */

#include "led.h"
#include "zephyr/drivers/gpio.h"
#include <zephyr/sys/atomic.h>

/* Written from led_on()/led_off() (called from the I2C ISR, see i2c-mng.c's
 * target_write_received()/do_dispatch()) and read from the LED thread's
 * leds_loop(). atomic_t keeps this ISR-safe (no blocking, unlike a mutex)
 * while still giving each element well-defined, non-cached access. */
static atomic_t leds_active[NUM_OF_LEDS];

#define LED_BLUE DT_ALIAS(status_led_blue)
#define LED_RED DT_ALIAS(status_led_red)
#define LED_GREEN DT_ALIAS(status_led_green)

#define ZEPHYR_USER_NODE DT_PATH(zephyr_user)

static const struct gpio_dt_spec led_rows[4] = {
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, led_row1_gpios),
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, led_row2_gpios),
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, led_row3_gpios),
    GPIO_DT_SPEC_GET(ZEPHYR_USER_NODE, led_row4_gpios)};

static const struct gpio_dt_spec led_red = GPIO_DT_SPEC_GET(LED_RED, gpios);
static const struct gpio_dt_spec led_green = GPIO_DT_SPEC_GET(LED_GREEN, gpios);
static const struct gpio_dt_spec led_blue = GPIO_DT_SPEC_GET(LED_BLUE, gpios);

struct charlie_map {
  uint8_t high_row;
  uint8_t low_row;
};

static const struct charlie_map led_matrix[10] = {
    {1, 0}, /* DL2:  Anode Vertical 2 (ROW2), Cathode ROW1 */
    {2, 0}, /* DL3:  Anode Vertical 3 (ROW3), Cathode ROW1 */
    {3, 0}, /* DL4:  Anode Vertical 4 (ROW4), Cathode ROW1 */
    {0, 1}, /* DL5:  Anode Vertical 1 (ROW1), Cathode ROW2 */
    {2, 1}, /* DL6:  Anode Vertical 3 (ROW3), Cathode ROW2 */
    {3, 1}, /* DL7:  Anode Vertical 4 (ROW4), Cathode ROW2 */
    {0, 2}, /* DL8:  Anode Vertical 1 (ROW1), Cathode ROW3 */
    {1, 2}, /* DL9:  Anode Vertical 2 (ROW2), Cathode ROW3 */
    {3, 2}, /* DL10: Anode Vertical 4 (ROW4), Cathode ROW3 */
    {0, 3}  /* DL11: Anode Vertical 1 (ROW1), Cathode ROW4 */
};

static void charlieplex_show_led(int led_idx) {
  /* 1. Put all pins into High-Z (disconnected) state to prevent ghosting */
  for (int i = 0; i < 4; i++) {
    gpio_pin_configure_dt(&led_rows[i], GPIO_DISCONNECTED);
  }

  /* 2. Drive the target pins if a valid LED is selected */
  if (led_idx >= 0 && led_idx < 10) {
    uint8_t high = led_matrix[led_idx].high_row;
    uint8_t low = led_matrix[led_idx].low_row;

    /* Configure cathode as Output LOW */
    gpio_pin_configure_dt(&led_rows[low], GPIO_OUTPUT | GPIO_OUTPUT_INIT_LOW);

    /* Configure anode as Output HIGH */
    gpio_pin_configure_dt(&led_rows[high], GPIO_OUTPUT | GPIO_OUTPUT_INIT_HIGH);
  }
}

bool leds_setup() {
  for (int i = 0; i < 4; i++) {
    if (!gpio_is_ready_dt(&led_rows[i])) {
      return false;
    }
  }

  if (!gpio_is_ready_dt(&led_blue) || !gpio_is_ready_dt(&led_green) ||
      !gpio_is_ready_dt(&led_red)) {
    return false;
  }
  return true;
}

void led_status(LED_COLOR_t c) {
  if (c == LED_STATUS_RED) {
    gpio_pin_set_dt(&led_red, 1);
    gpio_pin_set_dt(&led_blue, 0);
    gpio_pin_set_dt(&led_green, 0);

  } else if (c == LED_STATUS_GREEN) {
    gpio_pin_set_dt(&led_red, 0);
    gpio_pin_set_dt(&led_blue, 0);
    gpio_pin_set_dt(&led_green, 1);

  } else if (c == LED_STATUS_BLUE) {
    gpio_pin_set_dt(&led_red, 0);
    gpio_pin_set_dt(&led_blue, 1);
    gpio_pin_set_dt(&led_green, 0);
  }
}

void leds_loop() {
  for (int i = 0; i < NUM_OF_LEDS; i++) {
    if (atomic_get(&leds_active[i])) {
      charlieplex_show_led(i);
    } else {
      charlieplex_show_led(-1);
    }
    k_usleep(100);
  }
}

void led_on(int n) {
  if (n < NUM_OF_LEDS) {
    atomic_set(&leds_active[n], 1);
  }
}

void led_off(int n) {
  if (n < NUM_OF_LEDS) {
    atomic_set(&leds_active[n], 0);
  }
}

#define LED_THREAD_STACK_SIZE 512
#define LED_THREAD_PRIORITY 5

K_THREAD_STACK_DEFINE(led_thread_stack, LED_THREAD_STACK_SIZE);
struct k_thread led_thread_data;

static void led_thread_entry(void *p1, void *p2, void *p3) {
  while (1) {
    leds_loop();
  }
}

void leds_start_thread(void) {
  k_thread_create(&led_thread_data, led_thread_stack,
                  K_THREAD_STACK_SIZEOF(led_thread_stack), led_thread_entry,
                  NULL, NULL, NULL, LED_THREAD_PRIORITY, 0, K_NO_WAIT);
}
