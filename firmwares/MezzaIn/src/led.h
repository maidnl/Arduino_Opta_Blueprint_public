#ifndef MEZZA_IN_LED
#define MEZZA_IN_LED
#include <stdbool.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>

typedef enum { LED_STATUS_RED, LED_STATUS_GREEN, LED_STATUS_BLUE } LED_COLOR_t;

#define NUM_OF_LEDS 10

bool leds_setup();
void leds_loop();
void led_on(int n);
void led_off(int n);
void leds_start_thread(void);
void led_status(LED_COLOR_t c);

static inline void led_status_wait_for_address() { led_status(LED_STATUS_BLUE); }
static inline void led_status_ready_for_address() { led_status(LED_STATUS_RED); }
static inline void led_status_has_address() { led_status(LED_STATUS_GREEN); }
#endif
