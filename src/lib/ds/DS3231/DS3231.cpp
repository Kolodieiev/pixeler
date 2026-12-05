#include "DS3231.h"

#include "DS3231Util.h"

namespace pixeler
{
  bool DS3231::begin() const
  {
    return IRtc::begin();
  }

  bool DS3231::isDateTimeValid(bool& valid) const
  {
    uint8_t status_reg;
    if (!_i2c.readRegister8(DS3231_ADDR, DS3231_REG_STATUS, &status_reg, sizeof(status_reg)))
      return false;

    valid = (status_reg & _BV(STS_BIT_OSF)) == 0u;
    return true;
  }

  bool DS3231::isBatteryOscillatorEnabled(bool& enabled) const
  {
    uint8_t ctrl_reg;
    if (!_i2c.readRegister8(DS3231_ADDR, DS3231_REG_CTRL, &ctrl_reg, sizeof(ctrl_reg)))
      return false;

    enabled = (ctrl_reg & _BV(CNTRL_BIT_EOSC)) == 0u;
    return true;
  }

  bool DS3231::enable() const
  {
    uint8_t ctrl_reg;
    if (!_i2c.readRegister8(DS3231_ADDR, DS3231_REG_CTRL, &ctrl_reg, sizeof(ctrl_reg)))
      return false;

    ctrl_reg &= ~_BV(CNTRL_BIT_EOSC);
    return _i2c.writeRegister8(DS3231_ADDR, DS3231_REG_CTRL, &ctrl_reg, sizeof(ctrl_reg));
  }

  bool DS3231::disable() const
  {
    uint8_t ctrl_reg;
    if (!_i2c.readRegister8(DS3231_ADDR, DS3231_REG_CTRL, &ctrl_reg, sizeof(ctrl_reg)))
      return false;

    ctrl_reg |= _BV(CNTRL_BIT_EOSC);
    return _i2c.writeRegister8(DS3231_ADDR, DS3231_REG_CTRL, &ctrl_reg, sizeof(ctrl_reg));
  }

  bool DS3231::setDateTime(const RtcDateTime& date_time) const
  {
    if (!writeDateTime(date_time, true, 0u))
      return false;

    uint8_t status_reg;
    if (!_i2c.readRegister8(DS3231_ADDR, DS3231_REG_STATUS, &status_reg, sizeof(status_reg)))
      return false;

    status_reg = (status_reg & ~_BV(STS_BIT_OSF)) | 0x03u;
    return _i2c.writeRegister8(DS3231_ADDR, DS3231_REG_STATUS, &status_reg, sizeof(status_reg));
  }

  bool DS3231::isConnected() const
  {
    return _i2c.hasConnect(DS3231_ADDR);
  }

  bool DS3231::getDateTime(RtcDateTime& date_time) const
  {
    return readDateTime(date_time, true);
  }

  bool DS3231::getTemperature(float& temperature) const
  {
    uint8_t data[2];
    if (!_i2c.readRegister8(DS3231_ADDR, 0x11u, data, sizeof(data)))
      return false;
    temperature = static_cast<int8_t>(data[0]) + (data[1] >> 6) * 0.25f;
    return true;
  }

  uint8_t DS3231::dayOfWeek(uint16_t year, uint8_t month, uint8_t day_of_month) const
  {
    if (year == 0u || month < 1u || month > 12u || day_of_month < 1u || day_of_month > 31u)
      return 0u;
    const uint8_t offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    const uint32_t adjusted_year = year - (month < 3u ? 1u : 0u);
    const uint32_t sunday_based = (adjusted_year + adjusted_year / 4u - adjusted_year / 100u +
                                   adjusted_year / 400u + offsets[month - 1u] + day_of_month) % 7u;
    return sunday_based == 0u ? 7u : sunday_based;
  }

  RtcDateTime DS3231::compiledToRtcDateTime(const char* date, const char* time) const
  {
    RtcDateTime dt{};

    dt.year = (date[7] - '0') * 1000u + (date[8] - '0') * 100u + (date[9] - '0') * 10u + (date[10] - '0');

    switch (date[0])
    {
      case 'J':
        if (date[1] == 'a')
          dt.month = 1;
        else if (date[2] == 'n')
          dt.month = 6;
        else
          dt.month = 7;
        break;
      case 'F':
        dt.month = 2;
        break;
      case 'A':
        dt.month = date[1] == 'p' ? 4 : 8;
        break;
      case 'M':
        dt.month = date[2] == 'r' ? 3 : 5;
        break;
      case 'S':
        dt.month = 9;
        break;
      case 'O':
        dt.month = 10;
        break;
      case 'N':
        dt.month = 11;
        break;
      case 'D':
        dt.month = 12;
        break;
    }

    dt.day_of_month = strToUint8(date + 4);
    dt.hour = strToUint8(time);
    dt.minute = strToUint8(time + 3);
    dt.second = strToUint8(time + 6);

    return dt;
  }
}  // namespace pixeler
