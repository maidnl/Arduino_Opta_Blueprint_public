#ifndef SPI_MNG_MASTER_H
#define SPI_MNG_MASTER_H

#include <zephyr/device.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#define SPI_BUFFER_SIZE 32

bool spi_setup();
bool spi_tx();

#endif
