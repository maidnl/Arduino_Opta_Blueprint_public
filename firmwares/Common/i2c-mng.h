#ifndef MEZZA_EXPANSION_I2C
#define MEZZA_EXPANSION_I2C

#include <stdbool.h>
#include <stdint.h>

bool i2c_setup();
bool i2c_start(uint8_t address);
bool i2c_stop();
/* true if the address has been assigned (so is is different from default one)*/
bool i2c_address_assigned();

/* Must be called periodically from thread context (e.g. the main loop).
 * I2C target callbacks run from the I2C driver's ISR, where it is not safe
 * to call i2c_target_unregister()/i2c_target_register() (they block on a
 * semaphore, see the SET I2C ADDRESS handler in i2c-mng.c): this function
 * applies any address change requested via a SET I2C ADDRESS message. */
void i2c_change_address();

#endif
