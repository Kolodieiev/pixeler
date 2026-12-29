#include "DS3231Alarm.h"

#include "DS3231Util.h"
#include "bus/I2C_BusGuard.h"

static constexpr uint8_t REG_ALARMTWO = 0x0B;
static constexpr uint8_t REG_ALARMTWO_SIZE = 3;
static constexpr uint8_t CTRL_A2IE = 0x02;
static constexpr uint8_t CTRL_INTCN = 0x04;
static constexpr uint8_t CTRL_BBSQW = 0x40;
static constexpr uint8_t STATUS_A1F = 0x01;
static constexpr uint8_t STATUS_A2F = 0x02;
static constexpr uint8_t STATUS_OSF = 0x80;
static constexpr uint8_t ALARM_MATCH_ANY_DAY = 0x80;
static constexpr uint8_t ALARM_VALUE_MASK = 0x7Fu;
static constexpr uint8_t HOUR_12_MODE = 0x40u;
static constexpr uint8_t HOUR_12_DIGITS = 0x1Fu;
static constexpr uint8_t HOUR_24_DIGITS = 0x3Fu;

namespace pixeler
{
  bool DS3231Alarm::begin(I2C_Bus* bus)
  {
    _i2c = bus ? bus : I2C_Bus::getBus(0);
    return _i2c && (_i2c->isInited() || _i2c->begin(PIN_I2C_SDA, PIN_I2C_SCL));
  }

  bool DS3231Alarm::isEnabled(bool& enabled) const
  {
    uint8_t ctrl_reg;
    if (!_i2c || !_i2c->readRegister8(DS3231_ADDR, DS3231_REG_CTRL, &ctrl_reg, sizeof(ctrl_reg)))
      return false;

    enabled = (ctrl_reg & (CTRL_A2IE | CTRL_INTCN)) == (CTRL_A2IE | CTRL_INTCN);
    return true;
  }

  bool DS3231Alarm::isAlarmed(bool& alarmed) const
  {
    uint8_t status_reg;

    if (!_i2c || !_i2c->readRegister8(DS3231_ADDR, DS3231_REG_STATUS, &status_reg, sizeof(status_reg)))
      return false;

    alarmed = (status_reg & STATUS_A2F) != 0u;
    return true;
  }

  bool DS3231Alarm::setAlarmData(const DS3231AlarmTime& alarm_time) const
  {
    if (alarm_time.hour > 23u || alarm_time.minute > 59u)
      return false;

    const uint8_t buffer[REG_ALARMTWO_SIZE] = {uint8ToBcd(alarm_time.minute), uint8ToBcd(alarm_time.hour), ALARM_MATCH_ANY_DAY};
    return _i2c && _i2c->writeRegister8(DS3231_ADDR, REG_ALARMTWO, buffer, sizeof(buffer));
  }

  bool DS3231Alarm::enable(bool enable_without_external_power) const
  {
    if (!_i2c)
      return false;

    I2C_BusGuard lock(*_i2c);
    if (!lock)
      return false;

    uint8_t data;
    if (!_i2c->readRegister8(DS3231_ADDR, DS3231_REG_CTRL, &data))
      return false;

    data |= CTRL_A2IE | CTRL_INTCN;
    if (enable_without_external_power)
      data |= CTRL_BBSQW;
    else
      data &= ~CTRL_BBSQW;

    return _i2c->writeRegister8(DS3231_ADDR, DS3231_REG_CTRL, &data, sizeof(data));
  }

  bool DS3231Alarm::disable() const
  {
    if (!_i2c)
      return false;

    I2C_BusGuard lock(*_i2c);
    if (!lock)
      return false;

    uint8_t data;
    if (!_i2c->readRegister8(DS3231_ADDR, DS3231_REG_CTRL, &data))
      return false;

    data &= ~CTRL_A2IE;
    return _i2c->writeRegister8(DS3231_ADDR, DS3231_REG_CTRL, &data, sizeof(data));
  }

  bool DS3231Alarm::getAlarmTime(DS3231AlarmTime& alarm_time) const
  {
    uint8_t buffer[REG_ALARMTWO_SIZE];
    if (!_i2c || !_i2c->readRegister8(DS3231_ADDR, REG_ALARMTWO, buffer, REG_ALARMTWO_SIZE))
      return false;

    const uint8_t minute_bcd = buffer[0] & ALARM_VALUE_MASK;
    const uint8_t hour_bcd = buffer[1] & ALARM_VALUE_MASK;
    const uint8_t hour_digits = hour_bcd & ((hour_bcd & HOUR_12_MODE) ? HOUR_12_DIGITS : HOUR_24_DIGITS);
    if ((minute_bcd & 0x0Fu) > 9u || (minute_bcd >> 4) > 5u ||
        (hour_digits & 0x0Fu) > 9u || (hour_digits >> 4) > 2u)
      return false;

    const uint8_t decoded_hour = bcdToUint8(hour_digits);
    if ((hour_bcd & HOUR_12_MODE) && (decoded_hour < 1u || decoded_hour > 12u))
      return false;

    const uint8_t minute = bcdToUint8(minute_bcd);
    const uint8_t hour = bcdToBin24Hour(hour_bcd);

    if (hour > 23u || minute > 59u)
      return false;

    alarm_time = DS3231AlarmTime{hour, minute};
    return true;
  }

  bool DS3231Alarm::procAlarm() const
  {
    if (!_i2c)
      return false;

    I2C_BusGuard lock(*_i2c);
    if (!lock)
      return false;

    uint8_t s_reg;
    if (!_i2c->readRegister8(DS3231_ADDR, DS3231_REG_STATUS, &s_reg, sizeof(s_reg)))
      return false;

    s_reg = (s_reg | STATUS_OSF | STATUS_A1F) & ~STATUS_A2F;
    return _i2c->writeRegister8(DS3231_ADDR, DS3231_REG_STATUS, &s_reg, sizeof(s_reg));
  }
}  // namespace pixeler
