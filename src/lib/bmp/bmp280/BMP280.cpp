#include "BMP280.h"

#include <Arduino.h>
#include <math.h>

#include "bus/I2C_Bus.h"

static constexpr uint8_t BMP280_ID_REGISTER = 0xD0;
static constexpr uint8_t BMP280_CHIP_ID = 0x58;
static constexpr uint8_t BMP280_RESET_REGISTER = 0xE0;
static constexpr uint8_t BMP280_RESET_COMMAND = 0xB6;
static constexpr uint8_t BMP280_CALIBRATION_REGISTER = 0x88;
static constexpr uint8_t BMP280_STATUS_REGISTER = 0xF3;
static constexpr uint8_t BMP280_CONTROL_REGISTER = 0xF4;
static constexpr uint8_t BMP280_DATA_REGISTER = 0xF7;
static constexpr uint8_t BMP280_STATUS_CALIBRATING = 0x01u;
static constexpr uint8_t BMP280_STATUS_BUSY = 0x09u;
static constexpr uint8_t BMP280_FORCED_MODE = 0x01u;
static constexpr uint8_t BMP280_ADDRESS_LOW = 0x76u;
static constexpr uint8_t BMP280_ADDRESS_HIGH = 0x77u;
static constexpr uint32_t BMP280_RESET_TIMEOUT_MS = 50u;

namespace pixeler
{
  BMP280::BMP280(uint8_t address) : _ADDRESS{address} {}

  bool BMP280::begin(I2C_Bus* bus)
  {
    _is_inited = false;
    _i2c = bus ? bus : I2C_Bus::getBus(0);
    if ((_ADDRESS != BMP280_ADDRESS_LOW && _ADDRESS != BMP280_ADDRESS_HIGH) ||
        !_i2c || (!_i2c->isInited() && !_i2c->begin(PIN_I2C_SDA, PIN_I2C_SCL)))
      return false;

    uint8_t id;
    if (!_i2c->readRegister8RepeatedStart(_ADDRESS, BMP280_ID_REGISTER, &id) || id != BMP280_CHIP_ID)
      return false;

    const uint8_t reset = BMP280_RESET_COMMAND;
    if (!_i2c->writeRegister8(_ADDRESS, BMP280_RESET_REGISTER, &reset, sizeof(reset)))
      return false;

    delay(2);
    const unsigned long start = millis();
    uint8_t status;
    do
    {
      if (!_i2c->readRegister8RepeatedStart(_ADDRESS, BMP280_STATUS_REGISTER, &status))
        return false;

      if ((status & BMP280_STATUS_CALIBRATING) == 0u)
        break;

      if (millis() - start >= BMP280_RESET_TIMEOUT_MS)
        return false;

      delay(1);
    } while (true);

    uint8_t data[24];
    if (!_i2c->readRegister8RepeatedStart(_ADDRESS, BMP280_CALIBRATION_REGISTER, data, sizeof(data)))
      return false;

    const auto word = [&data](uint8_t offset) -> uint16_t
    { return static_cast<uint16_t>(data[offset]) | (static_cast<uint16_t>(data[offset + 1u]) << 8); };

    const uint16_t t1 = word(0);
    const uint16_t p1 = word(6);
    if (t1 == 0u || t1 == 0xFFFFu || p1 == 0u || p1 == 0xFFFFu)
      return false;

    _t1 = t1;
    _t2 = static_cast<int16_t>(word(2));
    _t3 = static_cast<int16_t>(word(4));
    _p1 = p1;
    _p2 = static_cast<int16_t>(word(8));
    _p3 = static_cast<int16_t>(word(10));
    _p4 = static_cast<int16_t>(word(12));
    _p5 = static_cast<int16_t>(word(14));
    _p6 = static_cast<int16_t>(word(16));
    _p7 = static_cast<int16_t>(word(18));
    _p8 = static_cast<int16_t>(word(20));
    _p9 = static_cast<int16_t>(word(22));
    _is_inited = true;
    return true;
  }

  bool BMP280::setOversampling(Oversampling temperature, Oversampling pressure)
  {
    if (temperature < OVERSAMPLING_1 || temperature > OVERSAMPLING_16 ||
        pressure < OVERSAMPLING_1 || pressure > OVERSAMPLING_16)
      return false;

    _temperature_oversampling = temperature;
    _pressure_oversampling = pressure;
    return true;
  }

  bool BMP280::read(BmpSample& sample) const
  {
    if (!_is_inited)
      return false;

    if (!isReady())
      return false;

    const uint8_t control = (static_cast<uint8_t>(_temperature_oversampling) << 5) |
        (static_cast<uint8_t>(_pressure_oversampling) << 2) | BMP280_FORCED_MODE;
    if (!_i2c->writeRegister8(_ADDRESS, BMP280_CONTROL_REGISTER, &control, sizeof(control)))
      return false;

    const uint32_t temperature_count = 1u << (static_cast<uint8_t>(_temperature_oversampling) - 1u);
    const uint32_t pressure_count = 1u << (static_cast<uint8_t>(_pressure_oversampling) - 1u);
    delay(2u + 3u * (temperature_count + pressure_count));

    if (!isReady())
      return false;

    uint8_t data[6];
    if (!_i2c->readRegister8RepeatedStart(_ADDRESS, BMP280_DATA_REGISTER, data, sizeof(data)))
      return false;

    const uint32_t raw_pressure = (static_cast<uint32_t>(data[0]) << 12) |
        (static_cast<uint32_t>(data[1]) << 4) | (data[2] >> 4);
    const uint32_t raw_temperature = (static_cast<uint32_t>(data[3]) << 12) |
        (static_cast<uint32_t>(data[4]) << 4) | (data[5] >> 4);
    if (raw_temperature == 0x80000u || raw_pressure == 0x80000u)
      return false;

    const float t1 = (static_cast<float>(raw_temperature) / 16384.0f - _t1 / 1024.0f) * _t2;
    const float delta = static_cast<float>(raw_temperature) / 131072.0f - _t1 / 8192.0f;
    const float t_fine = t1 + delta * delta * _t3;
    const float temperature = t_fine / 5120.0f;
    float var1 = t_fine / 2.0f - 64000.0f;
    float var2 = var1 * var1 * _p6 / 32768.0f;
    var2 += var1 * _p5 * 2.0f;
    var2 = var2 / 4.0f + _p4 * 65536.0f;
    var1 = (_p3 * var1 * var1 / 524288.0f + _p2 * var1) / 524288.0f;
    var1 = (1.0f + var1 / 32768.0f) * _p1;
    if (var1 <= 0.0f)
      return false;

    float pressure = (1048576.0f - static_cast<float>(raw_pressure) - var2 / 4096.0f) * 6250.0f / var1;
    var1 = _p9 * pressure * pressure / 2147483648.0f;
    var2 = pressure * _p8 / 32768.0f;
    pressure += (var1 + var2 + _p7) / 16.0f;
    if (!isfinite(temperature) || !isfinite(pressure) || pressure <= 0.0f)
      return false;

    sample.temperature_c = temperature;
    sample.pressure_pa = pressure;
    return true;
  }

  bool BMP280::isReady() const
  {
    uint8_t status;
    return _i2c && _i2c->readRegister8RepeatedStart(_ADDRESS, BMP280_STATUS_REGISTER, &status) &&
        (status & BMP280_STATUS_BUSY) == 0u;
  }
}  // namespace pixeler
