#include "DS1307.h"

#include "bus/I2C_BusGuard.h"

static constexpr uint8_t DS1307_ADDR = 0x68;
static constexpr uint8_t DS1307_SECONDS_REG = 0x00;
static constexpr uint8_t DS1307_HALT = 0x80;
static constexpr uint8_t DS1307_CONTROL_REG = 0x07;
static constexpr uint8_t DS1307_RAM_REG = 0x08;
static constexpr uint8_t DS1307_RAM_SIZE = 56;
static constexpr uint8_t DS1307_OUTPUT_LOW = 0x00u;
static constexpr uint8_t DS1307_OUTPUT_HIGH = 0x80u;
static constexpr uint8_t DS1307_OUTPUT_1_HZ = 0x10u;
static constexpr uint8_t DS1307_OUTPUT_4096_HZ = 0x11u;
static constexpr uint8_t DS1307_OUTPUT_8192_HZ = 0x12u;
static constexpr uint8_t DS1307_OUTPUT_32768_HZ = 0x13u;

namespace pixeler
{
  bool DS1307::getDateTime(RtcDateTime& date_time) const
  {
    return readDateTime(date_time, false);
  }

  bool DS1307::setDateTime(const RtcDateTime& date_time) const
  {
    if (!_i2c)
      return false;

    I2C_BusGuard lock(*_i2c);
    if (!lock)
      return false;

    uint8_t seconds;
    if (!_i2c->readRegister8(DS1307_ADDR, DS1307_SECONDS_REG, &seconds))
      return false;

    return writeDateTime(date_time, false, seconds & DS1307_HALT);
  }

  bool DS1307::isRunning(bool& running) const
  {
    uint8_t seconds;
    if (!_i2c || !_i2c->readRegister8(DS1307_ADDR, DS1307_SECONDS_REG, &seconds))
      return false;

    running = (seconds & DS1307_HALT) == 0u;
    return true;
  }

  bool DS1307::setRunning(bool enabled) const
  {
    if (!_i2c)
      return false;

    I2C_BusGuard lock(*_i2c);
    if (!lock)
      return false;

    uint8_t seconds;
    if (!_i2c->readRegister8(DS1307_ADDR, DS1307_SECONDS_REG, &seconds))
      return false;

    seconds = enabled ? (seconds & ~DS1307_HALT) : (seconds | DS1307_HALT);
    return _i2c->writeRegister8(DS1307_ADDR, DS1307_SECONDS_REG, &seconds, sizeof(seconds));
  }

  bool DS1307::setOutput(Output output) const
  {
    uint8_t control;
    switch (output)
    {
      case OUTPUT_LOW:
        control = DS1307_OUTPUT_LOW;
        break;
      case OUTPUT_HIGH:
        control = DS1307_OUTPUT_HIGH;
        break;
      case OUTPUT_1_HZ:
        control = DS1307_OUTPUT_1_HZ;
        break;
      case OUTPUT_4096_HZ:
        control = DS1307_OUTPUT_4096_HZ;
        break;
      case OUTPUT_8192_HZ:
        control = DS1307_OUTPUT_8192_HZ;
        break;
      case OUTPUT_32768_HZ:
        control = DS1307_OUTPUT_32768_HZ;
        break;
      default:
        return false;
    }

    return _i2c && _i2c->writeRegister8(DS1307_ADDR, DS1307_CONTROL_REG, &control, sizeof(control));
  }

  bool DS1307::readRam(uint8_t offset, void* data, uint8_t size) const
  {
    if (offset > DS1307_RAM_SIZE || size > DS1307_RAM_SIZE - offset)
      return false;

    if (size == 0u)
      return true;

    return _i2c && _i2c->readRegister8(DS1307_ADDR, DS1307_RAM_REG + offset, data, size);
  }

  bool DS1307::writeRam(uint8_t offset, const void* data, uint8_t size) const
  {
    if (offset > DS1307_RAM_SIZE || size > DS1307_RAM_SIZE - offset)
      return false;

    if (size == 0u)
      return true;

    return _i2c && _i2c->writeRegister8(DS1307_ADDR, DS1307_RAM_REG + offset, data, size);
  }
}  // namespace pixeler
