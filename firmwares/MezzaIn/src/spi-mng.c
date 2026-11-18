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

/* Double buffer: current_measurement_raw[fill_idx] is being assembled by
 * spi_tx() while current_measurement_raw[fill_idx ^ 1] holds the latest
 * complete, ready-to-send set. meas_lock only guards the short pointer
 * swap / snapshot copy below, never the (slow) SPI transfer itself, so the
 * I2C side can safely read a consistent copy while a new SPI transfer is
 * in flight. */
static uint32_t current_measurement_raw[2][SPI_MNG_NUM_MEASUREMENTS];
static uint8_t ready_idx = 0;
static struct k_mutex meas_lock;

const struct device *spi_dev = DEVICE_DT_GET(DT_NODELABEL(spi2));

bool spi_setup() {
  k_mutex_init(&meas_lock);

  if (!device_is_ready(spi_dev)) {
    LOG_ERR("SPI device is not ready");
    return false;
  }
  return true;
}

void spi_mng_get_snapshot(uint32_t out[SPI_MNG_NUM_MEASUREMENTS]) {
  k_mutex_lock(&meas_lock, K_FOREVER);
  memcpy(out, current_measurement_raw[ready_idx],
         sizeof(current_measurement_raw[ready_idx]));
  k_mutex_unlock(&meas_lock);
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

    /* Not yet exposed to readers (spi_mng_get_snapshot() only ever reads
     * current_measurement_raw[ready_idx]), so it is safe to fill it in
     * directly, without a local staging array or holding meas_lock. */
    uint8_t fill_idx = ready_idx ^ 1;

    /* The first SPI_MNG_NUM_MEASUREMENTS words of the reply are the ADC
     * measurements sent by MezzaInSub. */
    memcpy(current_measurement_raw[fill_idx], rx_buffer,
           sizeof(current_measurement_raw[fill_idx]));

    /* Publish the now-complete buffer: this single-word update is the
     * only part that needs to be mutually exclusive with a concurrent
     * snapshot read. */
    k_mutex_lock(&meas_lock, K_FOREVER);
    ready_idx = fill_idx;
    k_mutex_unlock(&meas_lock);
  } else {
    rv = false;
    LOG_ERR("SPI transceive error: %d", ret);
  }
  return rv;
}
