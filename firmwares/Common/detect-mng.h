#ifndef MEZZA_EXPANSION_DETECT
#define MEZZA_EXPANSION_DETECT

#include <stdbool.h>
#include <stdint.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>

#define OM_DETECT_OUT_LOW_TIME 1000

bool detect_setup();
bool is_detect_out_low();
void set_detect_in(bool low);
void toggle_detect_out();
bool is_detect_in_low();

#endif
