#include "DS3231Alarm.h"

#include "DS3231Util.h"

namespace pixeler
{
  bool DS3231Alarm::isEnabled(bool& enabled) const
  {
    uint8_t ctrl_reg;
    if (!_i2c.readRegister8(DS3231_ADDR, DS3231_REG_CTRL, &ctrl_reg, sizeof(ctrl_reg)))
      return false;

    enabled = (ctrl_reg & 0x06u) == 0x06u;
    return true;
  }

  bool DS3231Alarm::isAlarmed(bool& alarmed) const
  {
    uint8_t status_reg;

    if (!_i2c.readRegister8(DS3231_ADDR, DS3231_REG_STATUS, &status_reg, sizeof(status_reg)))
      return false;

    alarmed = (status_reg & _BV(DS3231_A2F)) != 0u;
    return true;
  }

  bool DS3231Alarm::setAlarmData(const DS3231AlarmTime& alarm_time) const
  {
    if (alarm_time.hour > 23u || alarm_time.minute > 59u)
      return false;

    const uint8_t buffer[3] = {uint8ToBcd(alarm_time.minute), uint8ToBcd(alarm_time.hour), 0x80u};
    return _i2c.writeRegister8(DS3231_ADDR, REG_ALARMTWO, buffer, sizeof(buffer));
  }

  bool DS3231Alarm::enable(bool enable_without_external_power) const
  {
    uint8_t data;
    if (!_i2c.readRegister8(DS3231_ADDR, DS3231_REG_CTRL, &data))
      return false;
    data |= 0x06u;
    if (enable_without_external_power)
      data |= 0x40u;
    else
      data &= ~0x40u;
    return _i2c.writeRegister8(DS3231_ADDR, DS3231_REG_CTRL, &data, sizeof(data));
  }

  bool DS3231Alarm::disable() const
  {
    uint8_t data;
    if (!_i2c.readRegister8(DS3231_ADDR, DS3231_REG_CTRL, &data))
      return false;
    data &= ~0x02u;
    return _i2c.writeRegister8(DS3231_ADDR, DS3231_REG_CTRL, &data, sizeof(data));
  }

  bool DS3231Alarm::getAlarmTime(DS3231AlarmTime& alarm_time) const
  {
    uint8_t buffer[REG_ALARMTWO_SIZE];
    if (!_i2c.readRegister8(DS3231_ADDR, REG_ALARMTWO, buffer, REG_ALARMTWO_SIZE))
      return false;

    const uint8_t minute_bcd = buffer[0] & 0x7Fu;
    const uint8_t hour_bcd = buffer[1] & 0x7Fu;
    const uint8_t hour_digits = hour_bcd & ((hour_bcd & 0x40u) ? 0x1Fu : 0x3Fu);
    if ((minute_bcd & 0x0Fu) > 9u || (minute_bcd >> 4) > 5u ||
        (hour_digits & 0x0Fu) > 9u || (hour_digits >> 4) > 2u)
      return false;
    if ((hour_bcd & 0x40u) && (bcdToUint8(hour_digits) < 1u || bcdToUint8(hour_digits) > 12u))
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
    uint8_t s_reg;
    if (!_i2c.readRegister8(DS3231_ADDR, DS3231_REG_STATUS, &s_reg, sizeof(s_reg)))
      return false;

    s_reg = (s_reg | 0x81u) & ~0x02u;
    return _i2c.writeRegister8(DS3231_ADDR, DS3231_REG_STATUS, &s_reg, sizeof(s_reg));
  }
}  // namespace pixeler
