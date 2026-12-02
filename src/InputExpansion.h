/* -------------------------------------------------------------------------- */
/* FILE NAME:   InputExpansion.h
   AUTHOR:      Daniele Aimo
   EMAIL:       d.aimo@arduino.cc
   DATE:        20261125
   DESCRIPTION: Controller-side counterpart of the MezzaIn Zephyr expansion
                firmware (firmwares/MezzaIn): samples 10 voltage/digital
                input channels locally and 8 current channels forwarded by
                MezzaInSub over SPI, and drives 10 user LEDs. Modeled after
                DigitalExpansion, but dispatches its I2C messages through a
                declarative table (msg_table, built in the constructor)
                instead of a hand written switch/case in execute(), mirroring
                the generic, table-driven dispatcher used on the MezzaIn
                firmware side (firmwares/Common/protocol-mng.c): each table
                row still needs its own msg_*()/parse_ans_*() pair (the
                payload layout genuinely differs message to message, exactly
                like every bp_rx_table[] row in the firmware still needs its
                own handle_*() function), but adding a message no longer
                requires touching execute()'s control flow.
   LICENSE:     Copyright (c) 2026 Arduino SA
                his Source Code Form is subject to the terms fo the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.
   NOTES:                                                                     */
/* -------------------------------------------------------------------------- */

#ifndef INPUTEXPANSION
#define INPUTEXPANSION
#include "ExpansionOperations.h"
#include "InputCommonCfg.h"
#include "InputExpansionAddresses.h"
#include "InputExpansionProtocol.h"
#include "OptaBluePrintCfg.h"
#include "OptaController.h"
#include "OptaExpansion.h"
#include <functional>
#include <stdint.h>
#include <vector>

namespace Opta {

class InputExpansion : public Expansion {
protected:
  bool verify_address(unsigned int add) override;

  /* raw voltage ADC (single channel, GET) */
  uint8_t msg_get_voltage_adc();
  bool parse_ans_get_voltage_adc();
  /* raw voltage ADC (all channels, GET) */
  uint8_t msg_get_all_voltage_adc();
  bool parse_ans_get_all_voltage_adc();

  /* raw current ADC (single channel, GET) */
  uint8_t msg_get_current_adc();
  bool parse_ans_get_current_adc();
  /* raw current ADC (all channels, GET) */
  uint8_t msg_get_all_current_adc();
  bool parse_ans_get_all_current_adc();

  /* physical voltage, in volt (single channel, GET) */
  uint8_t msg_get_voltage();
  bool parse_ans_get_voltage();
  /* physical voltage, in volt (all channels, GET) */
  uint8_t msg_get_all_voltage();
  bool parse_ans_get_all_voltage();

  /* physical current, in milliampere (single channel, GET) */
  uint8_t msg_get_current();
  bool parse_ans_get_current();
  /* physical current, in milliampere (all channels, GET) */
  uint8_t msg_get_all_current();
  bool parse_ans_get_all_current();

  /* current ADC "good signal" status, all channels packed into 1 byte
   * (GET) */
  uint8_t msg_get_current_adc_good_status();
  bool parse_ans_get_current_adc_good_status();

  /* digital input, derived from a threshold on the voltage channels */
  uint8_t msg_get_digital_input();
  bool parse_ans_get_digital_input();
  uint8_t msg_get_all_digital_input();
  bool parse_ans_get_all_digital_input();
  /* no answer at all is sent back for this one (mirrors WRITE_FLASH/
   * Expansion::parse_dummy()), see ARG_SET_DIGITAL_INPUT_THRESHOLD being
   * registered as BP_NO_ANSWER in firmwares/Common/i2c-mng.c */
  uint8_t msg_set_digital_input_threshold();

  /* user LED status: this one does get a real (0 payload) ACK back,
   * mirroring AnalogExpansion's SET_LED handling */
  uint8_t msg_set_led();
  bool parse_ans_set_led();

  /* ---- declarative message table, see the file header comment above ---- */
  using PrepareFn = std::function<uint8_t()>;
  using ParseFn = std::function<bool()>;
  struct MsgEntry {
    uint32_t what;
    PrepareFn prepare;
    ParseFn parse;
    uint8_t ans_len;
  };
  std::vector<MsgEntry> msg_table;
  void init_msg_table();

public:
  InputExpansion();
  InputExpansion(Expansion &other);
  unsigned int execute(uint32_t what) override;
  static Expansion *makeExpansion();
  static std::string getProduct();
  static void startUp(Controller *ptr);

  /* get the raw ADC value of a voltage/digital input channel
   * if update is true an actual i2c communication is performed to get the
   * value from the expansion, otherwise the last updated value is returned
   */
  int voltageAdcRead(int channel, bool update = true);
  /* get the raw ADC value of every voltage/digital input channel in 1
   * single I2C transaction */
  void updateVoltageAdcInputs();

  /* get the raw ADC value of a current channel (sampled by MezzaInSub and
   * forwarded to MezzaIn over SPI) */
  int currentAdcRead(int channel, bool update = true);
  /* get the raw ADC value of every current channel in 1 single I2C
   * transaction */
  void updateCurrentAdcInputs();

  /* get the physical voltage, in volt, of a channel */
  float pinVoltage(int channel, bool update = true);
  /* get the physical voltage, in volt, of every channel in 1 single I2C
   * transaction */
  void updateVoltageInputs();

  /* get the physical current, in milliampere, of a channel */
  float pinCurrent(int channel, bool update = true);
  /* get the physical current, in milliampere, of every channel in 1 single
   * I2C transaction */
  void updateCurrentInputs();

  /* get whether a current channel's measurement is trustworthy: when the
   * related "good" signal is not asserted, currentAdcRead()/pinCurrent()
   * report the maximum possible value (0xFFFF raw, the corresponding
   * physical value) instead of a meaningless sample, see
   * MezzaInProtocol.h's ARG_GET_CURRENT_ADC_GOOD_STATUS.
   * if update is true an actual i2c communication is performed to get the
   * status of every channel from the expansion (they all come back in 1
   * single I2C transaction), otherwise the last updated value is used */
  bool currentAdcIsGood(int channel, bool update = true);
  /* get the status of every current channel's "good" signal in 1 single
   * I2C transaction */
  void updateCurrentAdcGoodStatus();

  /* get the status of a digital input (threshold on the voltage channel)
   * if update is false the status is read from a local variable which may
   * not be aligned with the actual status, allowing a coherent photograph
   * of the digital inputs at a certain moment in time
   * if update is true the status is first updated from the expansion via
   * i2c communication */
  PinStatus digitalRead(int channel, bool update = false);
  /* this function will update the local status of every digital input to
   * the actual status present on the expansion (all digital inputs are
   * transferred in 1 single I2C transaction) */
  void updateDigitalInputs();
  /* set the voltage threshold (in volt) above which a channel is reported
   * as an active digital input */
  void setDigitalInputThreshold(float threshold_volt);

  /* set the status of a user LED
   * if update is false the new status is set on a local variable but not
   * sent to the expansion, allowing more LEDs to be set and then updated at
   * once; if update is true the new status is immediately transferred to
   * the expansion (all LEDs are transferred in 1 single I2C transaction) */
  void setLed(int led, bool status, bool update = false);
  /* get the status an LED has been set to */
  bool ledRead(int led);
  /* this function will update the LEDs of the expansion with the status
   * set by setLed() */
  void updateLeds();

  void write(unsigned int address, unsigned int value) override;
  void write(unsigned int address, float value) override;
  bool read(unsigned int address, unsigned int &value) override;
  bool read(unsigned int address, float &value) override;
};

} // namespace Opta
#endif
