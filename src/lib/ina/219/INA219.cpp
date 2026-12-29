//    FILE: INA219.cpp
//  AUTHOR: Rob Tillaart
// VERSION: 0.4.2
//    DATE: 2021-05-18
// PURPOSE: Arduino library for INA219 voltage, current and power sensor
//     URL: https://github.com/RobTillaart/INA219

#include "INA219.h"

#include "bus/I2C_BusGuard.h"

static constexpr TickType_t BUS_TIMEOUT = pdMS_TO_TICKS(I2C_AWAIT_TIME_MS);

//  REGISTER ADDRESSES
#define INA219_CONFIGURATION 0x00
#define INA219_SHUNT_VOLTAGE 0x01
#define INA219_BUS_VOLTAGE 0x02
#define INA219_POWER 0x03
#define INA219_CURRENT 0x04
#define INA219_CALIBRATION 0x05
#define INA219_MASK_ENABLE 0x06
#define INA219_ALERT_LIMIT 0x07
#define INA219_MANUFACTURER 0xFE
#define INA219_DIE_ID 0xFF

//  CONFIGURATION REGISTER MASKS
#define INA219_CONF_RESET 0x8000
#define INA219_CONF_BUS_RANGE_VOLTAGE 0x2000
#define INA219_CONF_PROG_GAIN 0x1800
#define INA219_CONF_BUS_ADC 0x0780
#define INA219_CONF_SHUNT_ADC 0x0078
#define INA219_CONF_MODE 0x0007

////////////////////////////////////////////////////////
//
//  CONSTRUCTOR
//
INA219::INA219(uint8_t address)
{
  _address = address;
  //  no calibrated values by default.
  _current_LSB = 0;
  _maxCurrent = 0;
  _shunt = 0;
  _error = 0;
}

bool INA219::begin(pixeler::I2C_Bus* bus)
{
  _i2c = bus ? bus : pixeler::I2C_Bus::getBus(0);
  return isConnected();
}

bool INA219::isConnected()
{
  if ((_address < 0x40) || (_address > 0x4F) || !_i2c)
    return false;

  const pixeler::I2C_BusGuard lock(*_i2c, BUS_TIMEOUT);
  if (!lock || !_i2c->hasConnect(_address))
  {
    _error = -1;
    return false;
  }

  return true;
}

uint8_t INA219::getAddress()
{
  return _address;
}

////////////////////////////////////////////////////////
//
//  CORE FUNCTIONS
//
float INA219::getShuntVoltage()
{
  const int16_t value = _readRegister(INA219_SHUNT_VOLTAGE);
  return value * 1e-5f;  //  fixed 10 uV
}

float INA219::getBusVoltage()
{
  const uint16_t value = _readRegister(INA219_BUS_VOLTAGE);
  if (value & 0x01)
    return -100.0f;

  return (value >> 3) * 4e-3f;
}

float INA219::getPower()
{
  uint16_t value = _readRegister(INA219_POWER);
  return value * (_current_LSB * 20);  //  fixed 20 Watt
}

//  needs _current_LSB factor?
float INA219::getCurrent()
{
  int16_t value = _readRegister(INA219_CURRENT);
  return value * _current_LSB;
}

bool INA219::getMathOverflowFlag()
{
  uint16_t value = _readRegister(INA219_BUS_VOLTAGE);
  return ((value & 0x0001) == 0x0001);
}

bool INA219::getConversionFlag()
{
  uint16_t value = _readRegister(INA219_BUS_VOLTAGE);
  return ((value & 0x0002) == 0x0002);
}

////////////////////////////////////////////////////////
//
//  CONFIGURATION
//
bool INA219::updateConfig(uint16_t mask, uint16_t value)
{
  if (!_i2c)
  {
    _error = -1;
    return false;
  }

  const pixeler::I2C_BusGuard lock(*_i2c, BUS_TIMEOUT);
  uint8_t data[2];
  if (!lock || !_i2c->readRegister8(_address, INA219_CONFIGURATION, data, sizeof(data)))
  {
    _error = -2;
    return false;
  }

  const uint16_t config = (data[0] << 8) | data[1];
  return _writeRegister(INA219_CONFIGURATION, (config & ~mask) | value) == 0;
}

bool INA219::reset()
{
  if (_writeRegister(INA219_CONFIGURATION, INA219_CONF_RESET) != 0)
    return false;

  //  reset calibration
  _current_LSB = 0;
  _maxCurrent = 0;
  _shunt = 0;
  return true;
}

bool INA219::setBusVoltageRange(uint8_t voltage)
{
  if (voltage > 32)
    return false;

  return updateConfig(INA219_CONF_BUS_RANGE_VOLTAGE, voltage > 16 ? INA219_CONF_BUS_RANGE_VOLTAGE : 0);
}

uint8_t INA219::getBusVoltageRange()
{
  uint16_t config = _readRegister(INA219_CONFIGURATION);
  if (config & INA219_CONF_BUS_RANGE_VOLTAGE)
    return 32;
  return 16;  //  volts
}

bool INA219::setGain(uint8_t factor)
{
  switch (factor)
  {
    case 1:
      return updateConfig(INA219_CONF_PROG_GAIN, 0);
    case 2:
      return updateConfig(INA219_CONF_PROG_GAIN, 1 << 11);
    case 4:
      return updateConfig(INA219_CONF_PROG_GAIN, 2 << 11);
    case 8:
      return updateConfig(INA219_CONF_PROG_GAIN, 3 << 11);
    default:
      return false;
  }
}

uint8_t INA219::getGain()
{
  uint16_t config = _readRegister(INA219_CONFIGURATION);
  uint16_t mask = (config & INA219_CONF_PROG_GAIN);
  if (mask == 0x0000)
    return 1;
  else if (mask == 0x0800)
    return 2;
  else if (mask == 0x1000)
    return 4;
  return 8;
}

int INA219::getMaxShuntVoltage()
{
  int gain = getGain();  //  1,  2,  4,   8
  return gain * 40;      //  40, 80, 160, 320
}

////////////////////////////////////////////////////////
//
//  BUS
//
bool INA219::setBusResolution(uint8_t bits)
{
  if ((bits < 9) || (bits > 12))
    return false;

  return setBusADC(bits - 9);
}

//  value = 0..7, always 12 bit resolution
bool INA219::setBusSamples(uint8_t value)
{
  if (value > 7)
    return false;

  return setBusADC(value | 8);
}

bool INA219::setBusADC(uint8_t mask)
{
  if (mask > 0x0F)
    return false;

  return updateConfig(INA219_CONF_BUS_ADC, mask << 7);
}

uint8_t INA219::getBusADC()
{
  uint16_t config = _readRegister(INA219_CONFIGURATION);
  config &= INA219_CONF_BUS_ADC;
  return config >> 7;
}

////////////////////////////////////////////////////////
//
//  SHUNT
//
bool INA219::setShuntResolution(uint8_t bits)
{
  if ((bits < 9) || (bits > 12))
    return false;

  return setShuntADC(bits - 9);
}

//  value = 0..7, always 12 bit resolution
bool INA219::setShuntSamples(uint8_t value)
{
  if (value > 7)
    return false;

  return setShuntADC(value | 8);
}

bool INA219::setShuntADC(uint8_t mask)
{
  if (mask > 0x0F)
    return false;

  return updateConfig(INA219_CONF_SHUNT_ADC, mask << 3);
}

uint8_t INA219::getShuntADC()
{
  uint16_t config = _readRegister(INA219_CONFIGURATION);
  config &= INA219_CONF_SHUNT_ADC;
  return config >> 3;
}

////////////////////////////////////////////////////////
//
//  MODE
//
bool INA219::setMode(uint8_t mode)
{
  if (mode > 7)
    return false;

  return updateConfig(INA219_CONF_MODE, mode);
}

uint8_t INA219::getMode()
{
  uint16_t config = _readRegister(INA219_CONFIGURATION);
  config &= INA219_CONF_MODE;
  return config;
}

////////////////////////////////////////////////////////
//
//  CALIBRATION
//
bool INA219::setMaxCurrentShunt(float maxCurrent, float shunt)
{
  if (maxCurrent < 0.001f || shunt < 0.001f)
    return false;

  const float current_lsb = maxCurrent / 32768.0f;
  const float calibration = 0.04096f / (current_lsb * shunt);
  if (!isfinite(calibration) || calibration < 2.0f)
    return false;

  // The calibration register reserves bit 0; small shunts can exceed its range.
  const uint16_t calib = static_cast<uint16_t>(fminf(calibration, 65534.0f)) & 0xFFFE;
  if (_writeRegister(INA219_CALIBRATION, calib) != 0)
    return false;

  _current_LSB = calibration > 65534.0f ? 0.04096f / (calib * shunt) : current_lsb;
  _maxCurrent = maxCurrent;
  _shunt = shunt;

#ifdef PRINTDEBUG
  Serial.println();
  Serial.print("current_LSB:\t");
  Serial.print(_current_LSB, 8);
  Serial.println(" uA / bit");

  Serial.print("Calibration:\t");
  Serial.println(calib);
  Serial.print("Max current:\t");
  Serial.print(_maxCurrent, 3);
  Serial.println(" A");
  Serial.print("Shunt:\t");
  Serial.print(_shunt, 8);
  Serial.println(" ohm Ω");
#endif

  return true;
}

////////////////////////////////////////////////////////
//
//  ERROR HANDLING
//
int INA219::getLastError()
{
  int e = _error;
  _error = 0;
  return e;
}

////////////////////////////////////////////////////////
//
//  PRIVATE
//

uint16_t INA219::_readRegister(uint8_t reg)
{
  if (!_i2c)
  {
    _error = -1;
    return 0;
  }

  const pixeler::I2C_BusGuard lock(*_i2c, BUS_TIMEOUT);
  if (!lock || !_i2c->write(_address, &reg, sizeof(reg)))
  {
    _error = -1;
    return 0;
  }

  uint8_t data[2]{};
  if (!_i2c->read(_address, data, static_cast<uint8_t>(sizeof(data))))
  {
    _error = -2;
    return 0;
  }

  return (static_cast<uint16_t>(data[0]) << 8) | data[1];
}

uint16_t INA219::_writeRegister(uint8_t reg, uint16_t value)
{
  if (!_i2c)
  {
    _error = -1;
    return 1;
  }

  const uint8_t data[2]{
      static_cast<uint8_t>(value >> 8),
      static_cast<uint8_t>(value & 0xFFu)};

  const pixeler::I2C_BusGuard lock(*_i2c, BUS_TIMEOUT);
  if (!lock || !_i2c->writeRegister8(_address, reg, data, sizeof(data)))
  {
    _error = -1;
    return 1;
  }

  return 0;
}

//  -- END OF FILE --
