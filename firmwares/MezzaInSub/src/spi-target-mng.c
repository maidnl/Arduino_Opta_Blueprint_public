#include "spi-target-mng.h"
#include "adc-mng.h"
#include <stdint.h>
#include <string.h>

LOG_MODULE_REGISTER(spi_target_node, LOG_LEVEL_INF);

static const struct device *spi_ctrl = DEVICE_DT_GET(DT_NODELABEL(spi2));

static const struct spi_config spi_cfg = {
    /* SPI_LOCK_ON keeps the spi_context lock held across chained
     * spi_transceive_cb() calls made with this same spi_config. Without it,
     * re-arming the next transfer from inside the completion callback (see
     * spi_transfer_cb() below) deadlocks: the callback runs before the
     * driver releases the lock from the transfer that just completed, so
     * the re-arm call's attempt to re-take that lock never returns, and no
     * further transfer ever gets armed. */
    .operation = SPI_WORD_SET(8) | SPI_TRANSFER_MSB | SPI_OP_MODE_PERIPHERAL |
                 SPI_LOCK_ON,
    /* The controller (MezzaIn) drives the actual clock, but the STM32 SPI
     * driver still unconditionally computes a baud-rate prescaler from this
     * value, even in peripheral mode; a frequency of 0 makes that lookup
     * fail with -EINVAL. Match the controller's configured frequency. */
    .frequency = 1000000,
    .peripheral = 0, /* Replaces the deprecated .slave field */
};

BUILD_ASSERT(SPI_BUFFER_SIZE >= ADC_MNG_NUM_CHANNELS * sizeof(uint32_t),
             "SPI buffer too small to hold the measurement array");

static uint8_t tx_data[SPI_BUFFER_SIZE] = {0};
static uint8_t rx_data[SPI_BUFFER_SIZE] = {0};

/* Fetches the latest complete measurement set (double-buffered, so this is
 * safe even while a new measurement is being acquired) and places it at
 * the front of the reply sent on the next SPI transaction. */
static void spi_fill_reply_with_measurements(void) {
  uint32_t snapshot[ADC_MNG_NUM_CHANNELS];

  adc_mng_get_snapshot(snapshot);
  memcpy(tx_data, snapshot, sizeof(snapshot));
}

static const struct spi_buf tx_buf = {.buf = tx_data, .len = SPI_BUFFER_SIZE};
static const struct spi_buf rx_buf = {.buf = rx_data, .len = SPI_BUFFER_SIZE};

static const struct spi_buf_set tx_bufs = {.buffers = &tx_buf, .count = 1};
static const struct spi_buf_set rx_bufs = {.buffers = &rx_buf, .count = 1};

/* 4. Define the Callback Function */
static void spi_transfer_cb(const struct device *dev, int result,
                            void *userdata) {
  if (result == 0) {
    LOG_INF("Transfer Complete! Received: %02X %02X %02X %02X", rx_data[0],
            rx_data[1], rx_data[2], rx_data[3]);

    /* Update the reply content before re-arming, so the next transfer
     * sends it (updating it after arming would make the reply lag by one
     * transaction). */
    spi_fill_reply_with_measurements();
  } else {
    /* Do NOT return here without re-arming below: a failed transfer (e.g.
     * a transient bus error such as a slave-side FIFO underrun/overrun)
     * must not permanently stop listening, otherwise the controller side
     * is left talking to a peripheral that never answers again. */
    LOG_ERR("SPI Transfer failed with error: %d", result);
  }

  /* Re-arm the SPI peripheral to listen for the next transaction,
   * whether or not the previous one succeeded. */
  int err = spi_transceive_cb(dev, &spi_cfg, &tx_bufs, &rx_bufs,
                              spi_transfer_cb, NULL);

  if (err < 0) {
    LOG_ERR("Failed to re-arm SPI: %d", err);
  }
}

/* 5. Main Initialization */
bool spi_target_setup(void) {
  bool rv = true;

  if (!device_is_ready(spi_ctrl)) {
    LOG_ERR("SPI device not ready");
    return false;
  }

  LOG_INF("Starting SPI Peripheral non-blocking listener...");

  /* Populate the reply with the first available measurement set before
   * arming the very first transaction. */
  spi_fill_reply_with_measurements();

  /* Arm the DMA controller for the very first transaction */
  int err = spi_transceive_cb(spi_ctrl, &spi_cfg, &tx_bufs, &rx_bufs,
                              spi_transfer_cb, NULL);
  if (err < 0) {
    LOG_ERR("Failed to start initial SPI transfer: %d", err);
    rv = false;
  }

  return rv;
}
