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

bool spi_setup();
bool spi_tx();

/* Copies the latest raw measurement set received from MezzaInSub over SPI
 * (updated at the end of every successful spi_tx() call) into
 * out[SPI_MNG_NUM_MEASUREMENTS]. Each word carries the 12-bit ADC sample in
 * its lower bits and the "good" signal state in its most significant bit
 * (see MezzaInSub's ADC_MNG_GOOD_BIT). Can be called safely at any time,
 * including while spi_tx() is updating the measurements, e.g. so that the
 * I2C side can safely read a consistent copy to send out. */
void spi_mng_get_snapshot(uint32_t out[SPI_MNG_NUM_MEASUREMENTS]);

#endif
