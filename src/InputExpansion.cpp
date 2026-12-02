/* -------------------------------------------------------------------------- */
/* FILE NAME:   InputExpansion.cpp
   AUTHOR:      Daniele Aimo
   EMAIL:       d.aimo@arduino.cc
   DATE:        20261125
   DESCRIPTION: see InputExpansion.h
   LICENSE:     Copyright (c) 2026 Arduino SA
                his Source Code Form is subject to the terms fo the Mozilla
                Public License (MPL), v 2.0. You can obtain a copy of the MPL
                at http://mozilla.org/MPL/2.0/.
   NOTES:                                                                     */
/* -------------------------------------------------------------------------- */

#if defined(ARDUINO_OPTA) || defined(OPTA_PINS) || defined(ARDUINO_MEZZA)

#include "InputExpansion.h"
namespace Opta {
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

InputExpansion::InputExpansion() {
  iregs[CTRL_ADD_EXPANSION_PIN] = 0;
  for (int i = 0; i < MEZZA_IN_VOLTAGE_IN_NUM; i++) {
    iregs[VOLTAGE_RAW_IN_FIRST_REG + i] = 0;
    fregs[VOLTAGE_IN_FIRST_REG + i] = 0.0f;
  }
  for (int i = 0; i < MEZZA_IN_CURRENT_IN_NUM; i++) {
    iregs[CURRENT_RAW_IN_FIRST_REG + i] = 0;
    fregs[CURRENT_IN_FIRST_REG + i] = 0.0f;
  }
  iregs[ADD_DIGITAL_INPUT] = 0;
  fregs[ADD_DIGITAL_INPUT_THRESHOLD] =
      MEZZA_IN_DEFAULT_DIGITAL_INPUT_THRESHOLD_VOLT;
  iregs[ADD_LED_STATUS] = 0;
  init_msg_table();
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
InputExpansion::InputExpansion(Expansion &other) {
  type = EXPANSION_NOT_VALID;
  i2c_address = 0;
  ctrl = other.getCtrl();
  index = 255;

  if (other.getType() == EXPANSION_MEZZA_IN) {
    iregs = other.getIregs();
    fregs = other.getFregs();
    type = other.getType();
    i2c_address = other.getI2CAddress();
    ctrl = other.getCtrl();
    index = other.getIndex();
  }
  init_msg_table();
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

Expansion *InputExpansion::makeExpansion() { return new InputExpansion(); }

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

std::string InputExpansion::getProduct() {
  std::string rv(MEZZA_IN_DESCRIPTION);
  return rv;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* MezzaIn has no per-channel "default output value + timeout" concept to
 * restore after an address (re)assignment (its LEDs are not safety-critical
 * outputs, unlike DigitalExpansion's relay/transistor outputs), so there is
 * nothing to send here. */
void InputExpansion::startUp(Controller *ptr) { (void)ptr; }

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ---------------------------- raw voltage ADC -------------------------- */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_get_voltage_adc() {
  if (ctrl != nullptr && addressExist(CTRL_ADD_EXPANSION_PIN)) {
    ctrl->setTx(iregs[CTRL_ADD_EXPANSION_PIN], BP_PAYLOAD_START_POS);
    return prepareGetMsg(ctrl->getTxBuffer(), ARG_GET_VOLTAGE_ADC,
                         LEN_GET_VOLTAGE_ADC);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_get_voltage_adc() {
  if (ctrl != nullptr) {
    if (checkAnsGetReceived(ctrl->getRxBuffer(), ANS_ARG_GET_VOLTAGE_ADC,
                            ANS_LEN_GET_VOLTAGE_ADC)) {
      int offset = iregs[CTRL_ADD_EXPANSION_PIN];
      iregs[VOLTAGE_RAW_IN_FIRST_REG + offset] =
          ctrl->getRx(BP_PAYLOAD_START_POS);
      iregs[VOLTAGE_RAW_IN_FIRST_REG + offset] +=
          (ctrl->getRx(BP_PAYLOAD_START_POS + 1) << 8);
      return true;
    }
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_get_all_voltage_adc() {
  if (ctrl != nullptr) {
    return prepareGetMsg(ctrl->getTxBuffer(), ARG_GET_ALL_VOLTAGE_ADC,
                         LEN_GET_ALL_VOLTAGE_ADC);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_get_all_voltage_adc() {
  if (ctrl != nullptr) {
    if (checkAnsGetReceived(ctrl->getRxBuffer(), ANS_ARG_GET_ALL_VOLTAGE_ADC,
                            ANS_LEN_GET_ALL_VOLTAGE_ADC)) {
      for (int i = 0, j = 0; i < MEZZA_IN_VOLTAGE_IN_NUM; i++, j += 2) {
        iregs[VOLTAGE_RAW_IN_FIRST_REG + i] =
            ctrl->getRx(BP_PAYLOAD_START_POS + j);
        iregs[VOLTAGE_RAW_IN_FIRST_REG + i] +=
            (ctrl->getRx(BP_PAYLOAD_START_POS + j + 1) << 8);
      }
      return true;
    }
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ---------------------------- raw current ADC --------------------------- */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_get_current_adc() {
  if (ctrl != nullptr && addressExist(CTRL_ADD_EXPANSION_PIN)) {
    ctrl->setTx(iregs[CTRL_ADD_EXPANSION_PIN], BP_PAYLOAD_START_POS);
    return prepareGetMsg(ctrl->getTxBuffer(), ARG_GET_CURRENT_ADC,
                         LEN_GET_CURRENT_ADC);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_get_current_adc() {
  if (ctrl != nullptr) {
    if (checkAnsGetReceived(ctrl->getRxBuffer(), ANS_ARG_GET_CURRENT_ADC,
                            ANS_LEN_GET_CURRENT_ADC)) {
      int offset = iregs[CTRL_ADD_EXPANSION_PIN];
      iregs[CURRENT_RAW_IN_FIRST_REG + offset] =
          ctrl->getRx(BP_PAYLOAD_START_POS);
      iregs[CURRENT_RAW_IN_FIRST_REG + offset] +=
          (ctrl->getRx(BP_PAYLOAD_START_POS + 1) << 8);
      return true;
    }
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_get_all_current_adc() {
  if (ctrl != nullptr) {
    return prepareGetMsg(ctrl->getTxBuffer(), ARG_GET_ALL_CURRENT_ADC,
                         LEN_GET_ALL_CURRENT_ADC);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_get_all_current_adc() {
  if (ctrl != nullptr) {
    if (checkAnsGetReceived(ctrl->getRxBuffer(), ANS_ARG_GET_ALL_CURRENT_ADC,
                            ANS_LEN_GET_ALL_CURRENT_ADC)) {
      for (int i = 0, j = 0; i < MEZZA_IN_CURRENT_IN_NUM; i++, j += 2) {
        iregs[CURRENT_RAW_IN_FIRST_REG + i] =
            ctrl->getRx(BP_PAYLOAD_START_POS + j);
        iregs[CURRENT_RAW_IN_FIRST_REG + i] +=
            (ctrl->getRx(BP_PAYLOAD_START_POS + j + 1) << 8);
      }
      return true;
    }
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ---------------------------- physical voltage -------------------------- */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_get_voltage() {
  if (ctrl != nullptr && addressExist(CTRL_ADD_EXPANSION_PIN)) {
    ctrl->setTx(iregs[CTRL_ADD_EXPANSION_PIN], BP_PAYLOAD_START_POS);
    return prepareGetMsg(ctrl->getTxBuffer(), ARG_GET_VOLTAGE, LEN_GET_VOLTAGE);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_get_voltage() {
  if (ctrl != nullptr) {
    if (checkAnsGetReceived(ctrl->getRxBuffer(), ANS_ARG_GET_VOLTAGE,
                            ANS_LEN_GET_VOLTAGE)) {
      Float_u v;
      for (int i = 0; i < 4; i++) {
        v.bytes[i] = ctrl->getRx(ANS_GET_VOLTAGE_VALUE_POS + i);
      }
      uint8_t ch = ctrl->getRx(ANS_GET_VOLTAGE_CHANNEL_POS);
      fregs[VOLTAGE_IN_FIRST_REG + ch] = v.value;
      return true;
    }
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_get_all_voltage() {
  if (ctrl != nullptr) {
    return prepareGetMsg(ctrl->getTxBuffer(), ARG_GET_ALL_VOLTAGE,
                         LEN_GET_ALL_VOLTAGE);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_get_all_voltage() {
  if (ctrl != nullptr) {
    if (checkAnsGetReceived(ctrl->getRxBuffer(), ANS_ARG_GET_ALL_VOLTAGE,
                            ANS_LEN_GET_ALL_VOLTAGE)) {
      for (int i = 0, j = 0; i < MEZZA_IN_VOLTAGE_IN_NUM; i++, j += 4) {
        Float_u v;
        for (int k = 0; k < 4; k++) {
          v.bytes[k] = ctrl->getRx(BP_PAYLOAD_START_POS + j + k);
        }
        fregs[VOLTAGE_IN_FIRST_REG + i] = v.value;
      }
      return true;
    }
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ---------------------------- physical current -------------------------- */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_get_current() {
  if (ctrl != nullptr && addressExist(CTRL_ADD_EXPANSION_PIN)) {
    ctrl->setTx(iregs[CTRL_ADD_EXPANSION_PIN], BP_PAYLOAD_START_POS);
    return prepareGetMsg(ctrl->getTxBuffer(), ARG_GET_CURRENT, LEN_GET_CURRENT);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_get_current() {
  if (ctrl != nullptr) {
    if (checkAnsGetReceived(ctrl->getRxBuffer(), ANS_ARG_GET_CURRENT,
                            ANS_LEN_GET_CURRENT)) {
      Float_u v;
      for (int i = 0; i < 4; i++) {
        v.bytes[i] = ctrl->getRx(ANS_GET_CURRENT_VALUE_POS + i);
      }
      uint8_t ch = ctrl->getRx(ANS_GET_CURRENT_CHANNEL_POS);
      fregs[CURRENT_IN_FIRST_REG + ch] = v.value;
      return true;
    }
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_get_all_current() {
  if (ctrl != nullptr) {
    return prepareGetMsg(ctrl->getTxBuffer(), ARG_GET_ALL_CURRENT,
                         LEN_GET_ALL_CURRENT);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_get_all_current() {
  if (ctrl != nullptr) {
    if (checkAnsGetReceived(ctrl->getRxBuffer(), ANS_ARG_GET_ALL_CURRENT,
                            ANS_LEN_GET_ALL_CURRENT)) {
      for (int i = 0, j = 0; i < MEZZA_IN_CURRENT_IN_NUM; i++, j += 4) {
        Float_u v;
        for (int k = 0; k < 4; k++) {
          v.bytes[k] = ctrl->getRx(BP_PAYLOAD_START_POS + j + k);
        }
        fregs[CURRENT_IN_FIRST_REG + i] = v.value;
      }
      return true;
    }
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_get_current_adc_good_status() {
  if (ctrl != nullptr) {
    return prepareGetMsg(ctrl->getTxBuffer(), ARG_GET_CURRENT_ADC_GOOD_STATUS,
                         LEN_GET_CURRENT_ADC_GOOD_STATUS);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_get_current_adc_good_status() {
  if (ctrl != nullptr) {
    if (checkAnsGetReceived(ctrl->getRxBuffer(),
                            ANS_ARG_GET_CURRENT_ADC_GOOD_STATUS,
                            ANS_LEN_GET_CURRENT_ADC_GOOD_STATUS)) {
      iregs[ADD_CURRENT_ADC_GOOD_STATUS] =
          ctrl->getRx(BP_PAYLOAD_START_POS);
      return true;
    }
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* -------------------------------- digital input ------------------------- */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_get_digital_input() {
  if (ctrl != nullptr && addressExist(CTRL_ADD_EXPANSION_PIN)) {
    ctrl->setTx(iregs[CTRL_ADD_EXPANSION_PIN], BP_PAYLOAD_START_POS);
    return prepareGetMsg(ctrl->getTxBuffer(), ARG_GET_DIGITAL_INPUT,
                         LEN_GET_DIGITAL_INPUT);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_get_digital_input() {
  if (ctrl != nullptr) {
    if (checkAnsGetReceived(ctrl->getRxBuffer(), ANS_ARG_GET_DIGITAL_INPUT,
                            ANS_LEN_GET_DIGITAL_INPUT)) {
      uint8_t ch = ctrl->getRx(ANS_GET_DIGITAL_INPUT_CHANNEL_POS);
      uint8_t status = ctrl->getRx(ANS_GET_DIGITAL_INPUT_STATUS_POS);
      /* single bitmask register, same convention used by
       * DigitalExpansion::digitalRead()/ADD_DIGITAL_INPUT, not one
       * register per channel */
      if (status) {
        iregs[ADD_DIGITAL_INPUT] |= (1 << ch);
      } else {
        iregs[ADD_DIGITAL_INPUT] &= ~(1 << ch);
      }
      return true;
    }
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_get_all_digital_input() {
  if (ctrl != nullptr) {
    return prepareGetMsg(ctrl->getTxBuffer(), ARG_GET_ALL_DIGITAL_INPUTS,
                         LEN_GET_ALL_DIGITAL_INPUTS);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_get_all_digital_input() {
  if (ctrl != nullptr) {
    if (checkAnsGetReceived(ctrl->getRxBuffer(), ANS_ARG_GET_ALL_DIGITAL_INPUTS,
                            ANS_LEN_GET_ALL_DIGITAL_INPUTS)) {
      iregs[ADD_DIGITAL_INPUT] = ctrl->getRx(BP_PAYLOAD_START_POS);
      iregs[ADD_DIGITAL_INPUT] += (ctrl->getRx(BP_PAYLOAD_START_POS + 1) << 8);
      return true;
    }
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_set_digital_input_threshold() {
  if (ctrl != nullptr && addressFloatExist(ADD_DIGITAL_INPUT_THRESHOLD)) {
    Float_u v;
    v.value = fregs[ADD_DIGITAL_INPUT_THRESHOLD];
    for (int i = 0; i < 4; i++) {
      ctrl->setTx(v.bytes[i], BP_PAYLOAD_START_POS + i);
    }
    return prepareSetMsg(ctrl->getTxBuffer(), ARG_SET_DIGITAL_INPUT_THRESHOLD,
                         LEN_SET_DIGITAL_INPUT_THRESHOLD);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ------------------------------------ LED -------------------------------- */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

uint8_t InputExpansion::msg_set_led() {
  if (ctrl != nullptr && addressExist(ADD_LED_STATUS)) {
    ctrl->setTx((uint8_t)(iregs[ADD_LED_STATUS] & 0xFF), BP_PAYLOAD_START_POS);
    ctrl->setTx((uint8_t)((iregs[ADD_LED_STATUS] & 0xFF00) >> 8),
                BP_PAYLOAD_START_POS + 1);
    return prepareSetMsg(ctrl->getTxBuffer(), ARG_SET_LED, LEN_SET_LED);
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::parse_ans_set_led() {
  if (ctrl != nullptr) {
    return checkAnsSetReceived(ctrl->getRxBuffer(), ANS_ARG_SET_LED,
                               ANS_LEN_SET_LED);
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ---------------------- declarative message table ------------------------ */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::init_msg_table() {
  msg_table = {
      {GET_SINGLE_ANALOG_INPUT, [this]() { return msg_get_voltage_adc(); },
       [this]() { return parse_ans_get_voltage_adc(); },
       getExpectedAnsLen(ANS_LEN_GET_VOLTAGE_ADC)},
      {GET_ALL_ANALOG_INPUT, [this]() { return msg_get_all_voltage_adc(); },
       [this]() { return parse_ans_get_all_voltage_adc(); },
       getExpectedAnsLen(ANS_LEN_GET_ALL_VOLTAGE_ADC)},
      {GET_SINGLE_CURRENT_ADC_INPUT, [this]() { return msg_get_current_adc(); },
       [this]() { return parse_ans_get_current_adc(); },
       getExpectedAnsLen(ANS_LEN_GET_CURRENT_ADC)},
      {GET_ALL_CURRENT_ADC_INPUT,
       [this]() { return msg_get_all_current_adc(); },
       [this]() { return parse_ans_get_all_current_adc(); },
       getExpectedAnsLen(ANS_LEN_GET_ALL_CURRENT_ADC)},
      {GET_SINGLE_VOLTAGE_INPUT, [this]() { return msg_get_voltage(); },
       [this]() { return parse_ans_get_voltage(); },
       getExpectedAnsLen(ANS_LEN_GET_VOLTAGE)},
      {GET_ALL_VOLTAGE_INPUT, [this]() { return msg_get_all_voltage(); },
       [this]() { return parse_ans_get_all_voltage(); },
       getExpectedAnsLen(ANS_LEN_GET_ALL_VOLTAGE)},
      {GET_SINGLE_CURRENT_INPUT, [this]() { return msg_get_current(); },
       [this]() { return parse_ans_get_current(); },
       getExpectedAnsLen(ANS_LEN_GET_CURRENT)},
      {GET_ALL_CURRENT_INPUT, [this]() { return msg_get_all_current(); },
       [this]() { return parse_ans_get_all_current(); },
       getExpectedAnsLen(ANS_LEN_GET_ALL_CURRENT)},
      {GET_CURRENT_ADC_GOOD_STATUS,
       [this]() { return msg_get_current_adc_good_status(); },
       [this]() { return parse_ans_get_current_adc_good_status(); },
       getExpectedAnsLen(ANS_LEN_GET_CURRENT_ADC_GOOD_STATUS)},
      {GET_DIGITAL_INPUT, [this]() { return msg_get_all_digital_input(); },
       [this]() { return parse_ans_get_all_digital_input(); },
       getExpectedAnsLen(ANS_LEN_GET_ALL_DIGITAL_INPUTS)},
      {GET_SINGLE_DIGITAL_INPUT, [this]() { return msg_get_digital_input(); },
       [this]() { return parse_ans_get_digital_input(); },
       getExpectedAnsLen(ANS_LEN_GET_DIGITAL_INPUT)},
      {SET_DIGITAL_INPUT_THRESHOLD,
       [this]() { return msg_set_digital_input_threshold(); },
       /* no answer at all comes back (BP_NO_ANSWER in the firmware), so
        * ans_len is literally 0 (not getExpectedAnsLen(0)): this mirrors
        * how the base class handles WRITE_FLASH, see
        * I2C_TRANSACTION(msg_set_flash, parse_dummy, 0) in
        * Expansion::execute() */
       [this]() { return parse_dummy(); }, 0},
      {SET_LED, [this]() { return msg_set_led(); },
       [this]() { return parse_ans_set_led(); },
       getExpectedAnsLen(ANS_LEN_SET_LED)},
  };
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

unsigned int InputExpansion::execute(uint32_t what) {
  i2c_rv = EXECUTE_OK;
  if (ctrl != nullptr) {
    bool found = false;
    for (auto &entry : msg_table) {
      if (entry.what == what) {
        prepare_msg = entry.prepare;
        parse_msg = entry.parse;
        i2c_transaction(entry.ans_len);
        found = true;
        break;
      }
    }
    if (!found) {
      i2c_rv = Expansion::execute(what);
    }
    ctrl->updateRegs(*this);
  } else {
    i2c_rv = EXECUTE_ERR_NO_CONTROLLER;
  }
  return i2c_rv;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ------------------------------ public API -------------------------------- */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

int InputExpansion::voltageAdcRead(int channel, bool update /* = true */) {
  if (channel >= 0 && channel < MEZZA_IN_VOLTAGE_IN_NUM) {
    if (update) {
      write(CTRL_ADD_EXPANSION_PIN, (unsigned int)channel);
      execute(GET_SINGLE_ANALOG_INPUT);
    }
    return iregs[VOLTAGE_RAW_IN_FIRST_REG + channel];
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::updateVoltageAdcInputs() { execute(GET_ALL_ANALOG_INPUT); }

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

int InputExpansion::currentAdcRead(int channel, bool update /* = true */) {
  if (channel >= 0 && channel < MEZZA_IN_CURRENT_IN_NUM) {
    if (update) {
      write(CTRL_ADD_EXPANSION_PIN, (unsigned int)channel);
      execute(GET_SINGLE_CURRENT_ADC_INPUT);
    }
    return iregs[CURRENT_RAW_IN_FIRST_REG + channel];
  }
  return 0;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::updateCurrentAdcInputs() {
  execute(GET_ALL_CURRENT_ADC_INPUT);
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

float InputExpansion::pinVoltage(int channel, bool update /* = true */) {
  if (channel >= 0 && channel < MEZZA_IN_VOLTAGE_IN_NUM) {
    if (update) {
      write(CTRL_ADD_EXPANSION_PIN, (unsigned int)channel);
      execute(GET_SINGLE_VOLTAGE_INPUT);
    }
    return fregs[VOLTAGE_IN_FIRST_REG + channel];
  }
  return 0.0f;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::updateVoltageInputs() { execute(GET_ALL_VOLTAGE_INPUT); }

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

float InputExpansion::pinCurrent(int channel, bool update /* = true */) {
  if (channel >= 0 && channel < MEZZA_IN_CURRENT_IN_NUM) {
    if (update) {
      write(CTRL_ADD_EXPANSION_PIN, (unsigned int)channel);
      execute(GET_SINGLE_CURRENT_INPUT);
    }
    return fregs[CURRENT_IN_FIRST_REG + channel];
  }
  return 0.0f;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::updateCurrentInputs() { execute(GET_ALL_CURRENT_INPUT); }

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::currentAdcIsGood(int channel, bool update /* = true */) {
  if (channel >= 0 && channel < MEZZA_IN_CURRENT_IN_NUM) {
    if (update) {
      updateCurrentAdcGoodStatus();
    }
    return (iregs[ADD_CURRENT_ADC_GOOD_STATUS] & (1 << channel)) != 0;
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::updateCurrentAdcGoodStatus() {
  execute(GET_CURRENT_ADC_GOOD_STATUS);
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

PinStatus InputExpansion::digitalRead(int channel, bool update /* = false */) {
  if (channel >= 0 && channel < MEZZA_IN_VOLTAGE_IN_NUM) {
    if (update) {
      write(CTRL_ADD_EXPANSION_PIN, (unsigned int)channel);
      execute(GET_SINGLE_DIGITAL_INPUT);
    }
    if (iregs[ADD_DIGITAL_INPUT] & (1 << channel)) {
      return HIGH;
    }
  }
  return LOW;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::updateDigitalInputs() { execute(GET_DIGITAL_INPUT); }

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::setDigitalInputThreshold(float threshold_volt) {
  fregs[ADD_DIGITAL_INPUT_THRESHOLD] = threshold_volt;
  execute(SET_DIGITAL_INPUT_THRESHOLD);
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::setLed(int led, bool status, bool update /* = false */) {
  if (led >= 0 && led < MEZZA_IN_LED_NUM) {
    if (status) {
      iregs[ADD_LED_STATUS] |= (1 << led);
    } else {
      iregs[ADD_LED_STATUS] &= ~(1 << led);
    }
    if (update) {
      updateLeds();
    }
  }
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::ledRead(int led) {
  if (led >= 0 && led < MEZZA_IN_LED_NUM) {
    return (iregs[ADD_LED_STATUS] & (1 << led)) != 0;
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::updateLeds() { execute(SET_LED); }

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::verify_address(unsigned int add) {
  if (add == CTRL_ADD_EXPANSION_PIN) {
    return true;
  } else if (add >= VOLTAGE_RAW_IN_FIRST_REG &&
             add < (VOLTAGE_RAW_IN_FIRST_REG + MEZZA_IN_VOLTAGE_IN_NUM)) {
    return true;
  } else if (add >= CURRENT_RAW_IN_FIRST_REG &&
             add < (CURRENT_RAW_IN_FIRST_REG + MEZZA_IN_CURRENT_IN_NUM)) {
    return true;
  } else if (add >= VOLTAGE_IN_FIRST_REG &&
             add < (VOLTAGE_IN_FIRST_REG + MEZZA_IN_VOLTAGE_IN_NUM)) {
    return true;
  } else if (add >= CURRENT_IN_FIRST_REG &&
             add < (CURRENT_IN_FIRST_REG + MEZZA_IN_CURRENT_IN_NUM)) {
    return true;
  } else if (add >= DIGITAL_IN_FIRST_REG &&
             add < (DIGITAL_IN_FIRST_REG + MEZZA_IN_VOLTAGE_IN_NUM)) {
    return true;
  } else if (add == ADD_DIGITAL_INPUT) {
    return true;
  } else if (add == ADD_DIGITAL_INPUT_THRESHOLD) {
    return true;
  } else if (add == ADD_LED_STATUS) {
    return true;
  }
  return false;
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::write(unsigned int address, unsigned int value) {
  if (!verify_address(address)) {
    return;
  }
  if (address == ADD_LED_STATUS) {
    iregs[ADD_LED_STATUS] = value;
    return;
  } else if (address >= DIGITAL_IN_FIRST_REG &&
             address < (DIGITAL_IN_FIRST_REG + MEZZA_IN_VOLTAGE_IN_NUM)) {
    /* can't write a digital input */
    return;
  } else if (address >= VOLTAGE_RAW_IN_FIRST_REG &&
             address < (VOLTAGE_RAW_IN_FIRST_REG + MEZZA_IN_VOLTAGE_IN_NUM)) {
    /* can't write an ADC input */
    return;
  } else if (address >= CURRENT_RAW_IN_FIRST_REG &&
             address < (CURRENT_RAW_IN_FIRST_REG + MEZZA_IN_CURRENT_IN_NUM)) {
    /* can't write an ADC input */
    return;
  }
  return Expansion::write(address, value);
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

void InputExpansion::write(unsigned int address, float value) {
  if (!verify_address(address)) {
    return;
  }
  if (address == ADD_DIGITAL_INPUT_THRESHOLD) {
    fregs[ADD_DIGITAL_INPUT_THRESHOLD] = value;
    return;
  } else if (address >= VOLTAGE_IN_FIRST_REG &&
             address < (VOLTAGE_IN_FIRST_REG + MEZZA_IN_VOLTAGE_IN_NUM)) {
    /* can't write a physical voltage input */
    return;
  } else if (address >= CURRENT_IN_FIRST_REG &&
             address < (CURRENT_IN_FIRST_REG + MEZZA_IN_CURRENT_IN_NUM)) {
    /* can't write a physical current input */
    return;
  }
  return Expansion::write(address, value);
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::read(unsigned int address, unsigned int &value) {
  if (!verify_address(address)) {
    return false;
  }
  if (address >= DIGITAL_IN_FIRST_REG &&
      address < (DIGITAL_IN_FIRST_REG + MEZZA_IN_VOLTAGE_IN_NUM)) {
    int pin = address - DIGITAL_IN_FIRST_REG;
    value = (iregs[ADD_DIGITAL_INPUT] & (1 << pin)) ? 1 : 0;
    return true;
  } else if (address >= VOLTAGE_RAW_IN_FIRST_REG &&
             address < (VOLTAGE_RAW_IN_FIRST_REG + MEZZA_IN_VOLTAGE_IN_NUM)) {
    value = iregs[address];
    return true;
  } else if (address >= CURRENT_RAW_IN_FIRST_REG &&
             address < (CURRENT_RAW_IN_FIRST_REG + MEZZA_IN_CURRENT_IN_NUM)) {
    value = iregs[address];
    return true;
  } else if (address == ADD_LED_STATUS) {
    value = iregs[ADD_LED_STATUS];
    return true;
  }
  return Expansion::read(address, value);
}

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

bool InputExpansion::read(unsigned int address, float &value) {
  if (!verify_address(address)) {
    return false;
  }
  if (address == ADD_DIGITAL_INPUT_THRESHOLD) {
    value = fregs[ADD_DIGITAL_INPUT_THRESHOLD];
    return true;
  } else if (address >= VOLTAGE_IN_FIRST_REG &&
             address < (VOLTAGE_IN_FIRST_REG + MEZZA_IN_VOLTAGE_IN_NUM)) {
    value = fregs[address];
    return true;
  } else if (address >= CURRENT_IN_FIRST_REG &&
             address < (CURRENT_IN_FIRST_REG + MEZZA_IN_CURRENT_IN_NUM)) {
    value = fregs[address];
    return true;
  }
  return Expansion::read(address, value);
}

} // namespace Opta
#endif
