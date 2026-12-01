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
 * semaphore, see i2c_request_address_change() below): this function
 * applies any address change requested via i2c_request_address_change(). */
void i2c_change_address();

/* Current I2C address this device answers to, as reported by GET I2C
 * ADDRESS AND TYPE. Exposed so that a device's own Blueprint message table
 * (see protocol-mng.h) can build that answer without duplicating the
 * address state already kept here. */
uint8_t i2c_get_current_address();

/* Requests the I2C address to be changed to new_address, applied later by
 * i2c_change_address() (thread context, see above). Exposed so that a
 * device's own SET I2C ADDRESS handler can request the change without
 * touching this file's internal state. */
void i2c_request_address_change(uint8_t new_address);

#endif
