#ifndef MEZZA_EXPANSION_I2C
#define MEZZA_EXPANSION_I2C

#include <stdbool.h>
#include <stdint.h>

bool i2c_setup();
bool i2c_start(uint8_t address);
bool i2c_stop();

#endif
