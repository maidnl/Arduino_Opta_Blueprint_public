#ifndef SPI_MNG_MASTER_H
#define SPI_MNG_MASTER_H

#include <stdint.h>

#include <zephyr/device.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#define SPI_BUFFER_SIZE 32

/* Number of ADC channels reported by MezzaInSub, and therefore the number
 * of 32-bit words at the front of every SPI reply. Must match
 * ADC_MNG_NUM_CHANNELS on the MezzaInSub side. */
#define SPI_MNG_NUM_MEASUREMENTS 8

/* Latest raw measurement set received from MezzaInSub over SPI: each word
 * carries the 12-bit ADC sample in its lower bits and the "good" signal
 * state in its most significant bit (see MezzaInSub's ADC_MNG_GOOD_BIT).
 * Updated at the end of every successful spi_tx() call. */
extern uint32_t current_measurement_raw[SPI_MNG_NUM_MEASUREMENTS];

bool spi_setup();
bool spi_tx();

#endif
