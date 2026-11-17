#include "spi-mng.h"

#include <string.h>

LOG_MODULE_REGISTER(spi_controller_node, LOG_LEVEL_INF);

BUILD_ASSERT(SPI_BUFFER_SIZE >= SPI_MNG_NUM_MEASUREMENTS * sizeof(uint32_t),
             "SPI buffer too small to hold the measurement array");

/* 1. Configure the SPI mode for Controller */
static const struct spi_config spi_cfg = {
    .frequency = 1000000,
    /* Standard 8-bit word, single line, MSB first. No peripheral flag. */
    .operation = SPI_WORD_SET(8) | SPI_LINES_SINGLE | SPI_TRANSFER_MSB,
    .peripheral = 0,
    .cs =
        NULL, /* Set to a spi_cs_control struct if managing multiple CS pins */
};

static uint8_t tx_buffer[SPI_BUFFER_SIZE] = "Ping Peripheral!";
static uint8_t rx_buffer[SPI_BUFFER_SIZE];

uint32_t current_measurement_raw[SPI_MNG_NUM_MEASUREMENTS];

const struct device *spi_dev = DEVICE_DT_GET(DT_NODELABEL(spi2));

bool spi_setup() {
  if (!device_is_ready(spi_dev)) {
    LOG_ERR("SPI device is not ready");
    return false;
  }
  return true;
}

bool spi_tx() {
  bool rv = true;
  struct spi_buf tx_buf = {.buf = tx_buffer, .len = sizeof(tx_buffer)};
  struct spi_buf rx_buf = {.buf = rx_buffer, .len = sizeof(rx_buffer)};

  struct spi_buf_set tx_bufs = {.buffers = &tx_buf, .count = 1};
  struct spi_buf_set rx_bufs = {.buffers = &rx_buf, .count = 1};

  int ret = spi_transceive(spi_dev, &spi_cfg, &tx_bufs, &rx_bufs);

  if (ret == 0) {
    LOG_INF("Transfer complete. Received: %s", rx_buffer);

    /* The first SPI_MNG_NUM_MEASUREMENTS words of the reply are the ADC
     * measurements sent by MezzaInSub. */
    memcpy(current_measurement_raw, rx_buffer, sizeof(current_measurement_raw));
  } else {
    rv = false;
    LOG_ERR("SPI transceive error: %d", ret);
  }
  return rv;
}
