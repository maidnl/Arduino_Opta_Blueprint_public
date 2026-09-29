#ifndef MEZZA_IN_LED
#define MEZZA_IN_LED
#include <stdbool.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>

#define NUM_OF_LEDS 10

bool leds_ready();
void leds_loop();
void led_on(int n);
void led_off(int n);
void leds_start_thread(void);
#endif
