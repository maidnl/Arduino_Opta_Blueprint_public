#ifndef SPI_TARGET_MNG_H
#define SPI_TARGET_MNG_H

#include <zephyr/device.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#define SPI_BUFFER_SIZE 32

bool spi_target_setup();

#endif
