/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>

#include "led.h"

bool init() {
	bool rv = true;
   
	if(!leds_ready())	{
		rv = false;
	}
	return rv;
}

int main(void)
{
	if(!init()) {
		return 0;
	}

	
	leds_start_thread();
	
	int led = 0;
	int prev = -1;
	while (1) {

		led_on(led);
		led_off(prev);

		prev = led;

		led++;
		if(led >= 10)
			led = 0;
		
		k_msleep(1000);
	}
	return 0;
}
