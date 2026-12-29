#include "BMP180.h"

#include <Arduino.h>

#include "bus/I2C_Bus.h"

static constexpr uint8_t BMP180_ADDRESS = 0x77;
static constexpr uint8_t BMP180_ID_REGISTER = 0xD0;
static constexpr uint8_t BMP180_CHIP_ID = 0x55;
static constexpr uint8_t BMP180_CALIBRATION_REGISTER = 0xAA;
static constexpr uint8_t BMP180_CONTROL_REGISTER = 0xF4;
static constexpr uint8_t BMP180_DATA_REGISTER = 0xF6;
static constexpr uint8_t BMP180_STATUS_BUSY = 0x20u;
static constexpr uint8_t BMP180_TEMPERATURE_COMMAND = 0x2Eu;
static constexpr uint8_t BMP180_PRESSURE_COMMAND = 0x34u;
static constexpr uint8_t BMP180_TEMPERATURE_DELAY_MS = 5u;
static constexpr uint8_t BMP180_PRESSURE_DELAYS[] = {5, 8, 14, 26};

namespace pixeler
{
  bool BMP180::begin(I2C_Bus* bus)
  {
    _is_inited = false;
    _i2c = bus ? bus : I2C_Bus::getBus(0);
    if (!_i2c || (!_i2c->isInited() && !_i2c->begin(PIN_I2C_SDA, PIN_I2C_SCL)))
      return false;

    uint8_t id;
    if (!_i2c->readRegister8RepeatedStart(BMP180_ADDRESS, BMP180_ID_REGISTER, &id) || id != BMP180_CHIP_ID)
      return false;

    uint8_t data[22];
    if (!_i2c->readRegister8RepeatedStart(BMP180_ADDRESS, BMP180_CALIBRATION_REGISTER, data, sizeof(data)))
      return false;

    uint16_t words[11];
    for (uint8_t i = 0; i < 11u; ++i)
    {
      words[i] = (static_cast<uint16_t>(data[i * 2u]) << 8) | data[i * 2u + 1u];
      if (words[i] == 0u || words[i] == 0xFFFFu)
        return false;
    }

    _ac1 = static_cast<int16_t>(words[0]);
    _ac2 = static_cast<int16_t>(words[1]);
    _ac3 = static_cast<int16_t>(words[2]);
    _ac4 = words[3];
    _ac5 = words[4];
    _ac6 = words[5];
    _b1 = static_cast<int16_t>(words[6]);
    _b2 = static_cast<int16_t>(words[7]);
    _mc = static_cast<int16_t>(words[9]);
    _md = static_cast<int16_t>(words[10]);
    _is_inited = true;
    return true;
  }

  bool BMP180::setOversampling(Oversampling oversampling)
  {
    if (oversampling > ULTRA_HIGH_RESOLUTION)
      return false;

    _oversampling = oversampling;
    return true;
  }

  bool BMP180::read(BmpSample& sample) const
  {
    if (!_is_inited)
      return false;

    if (!isReady())
      return false;

    uint8_t command = BMP180_TEMPERATURE_COMMAND;
    if (!_i2c->writeRegister8(BMP180_ADDRESS, BMP180_CONTROL_REGISTER, &command, sizeof(command)))
      return false;

    delay(BMP180_TEMPERATURE_DELAY_MS);

    uint8_t data[3];
    if (!isReady() || !_i2c->readRegister8RepeatedStart(BMP180_ADDRESS, BMP180_DATA_REGISTER, data, 2u))
      return false;

    const int32_t raw_temperature = (static_cast<uint32_t>(data[0]) << 8) | data[1];

    command = static_cast<uint8_t>(BMP180_PRESSURE_COMMAND | (static_cast<uint8_t>(_oversampling) << 6));
    if (!_i2c->writeRegister8(BMP180_ADDRESS, BMP180_CONTROL_REGISTER, &command, sizeof(command)))
      return false;

    delay(BMP180_PRESSURE_DELAYS[_oversampling]);
    if (!isReady() || !_i2c->readRegister8RepeatedStart(BMP180_ADDRESS, BMP180_DATA_REGISTER, data, sizeof(data)))
      return false;

    const uint32_t raw_pressure = ((static_cast<uint32_t>(data[0]) << 16) |
                                   (static_cast<uint32_t>(data[1]) << 8) | data[2]) >>
        (8u - _oversampling);

    const int64_t x1_temp = ((static_cast<int64_t>(raw_temperature) - _ac6) * _ac5) >> 15;
    const int64_t divisor = x1_temp + _md;
    if (divisor == 0)
      return false;

    const int64_t b5 = x1_temp + (static_cast<int64_t>(_mc) * 2048) / divisor;
    if (b5 < -50000 || b5 > 50000)
      return false;

    const int64_t b6 = b5 - 4000;
    int64_t x1 = (static_cast<int64_t>(_b2) * ((b6 * b6) >> 12)) >> 11;
    int64_t x2 = (static_cast<int64_t>(_ac2) * b6) >> 11;
    int64_t x3 = x1 + x2;
    const int64_t b3 = (((static_cast<int64_t>(_ac1) * 4 + x3) * (1u << _oversampling)) + 2) >> 2;
    x1 = (static_cast<int64_t>(_ac3) * b6) >> 13;
    x2 = (static_cast<int64_t>(_b1) * ((b6 * b6) >> 12)) >> 16;
    x3 = (x1 + x2 + 2) >> 2;
    const int64_t b4 = (static_cast<int64_t>(_ac4) * (x3 + 32768)) >> 15;
    if (b4 <= 0 || static_cast<int64_t>(raw_pressure) < b3)
      return false;

    const int64_t b7 = (static_cast<int64_t>(raw_pressure) - b3) * (50000u >> _oversampling);
    int64_t pressure = (b7 * 2) / b4;
    if (pressure <= 0 || pressure > 1000000)
      return false;

    x1 = ((pressure >> 8) * (pressure >> 8) * 3038) >> 16;
    x2 = (-7357 * pressure) >> 16;
    pressure += (x1 + x2 + 3791) >> 4;
    if (pressure <= 0)
      return false;

    sample.temperature_c = static_cast<float>((b5 + 8) >> 4) * 0.1f;
    sample.pressure_pa = static_cast<float>(pressure);
    return true;
  }

  bool BMP180::isReady() const
  {
    uint8_t control;
    return _i2c && _i2c->readRegister8RepeatedStart(BMP180_ADDRESS, BMP180_CONTROL_REGISTER, &control) &&
        (control & BMP180_STATUS_BUSY) == 0u;
  }
}  // namespace pixeler
