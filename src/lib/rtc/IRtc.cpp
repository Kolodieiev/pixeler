#include "IRtc.h"

#include "bus/I2C_Bus.h"

static constexpr uint8_t RTC_ADDR = 0x68;
static constexpr uint8_t RTC_TIME_REG = 0x00;
static constexpr uint8_t RTC_TIME_SIZE = 7;
static constexpr uint8_t RTC_DAYS_IN_MONTH[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

/**
 * @brief Обчислює кількість днів у місяці.
 *
 * @param year Рік.
 * @param month Місяць від 1 до 12.
 * @return Кількість днів у місяці.
 */
static uint8_t daysInMonth(uint16_t year, uint8_t month)
{
  const bool leap = year % 4u == 0u && (year % 100u != 0u || year % 400u == 0u);
  return RTC_DAYS_IN_MONTH[month - 1u] + ((month == 2u && leap) ? 1u : 0u);
}

namespace pixeler
{
  bool IRtc::begin(I2C_Bus* bus)
  {
    _i2c = bus ? bus : I2C_Bus::getBus(0);
    if (!_i2c)
      return false;

    const bool ready = _i2c->isInited() || _i2c->begin(PIN_I2C_SDA, PIN_I2C_SCL);
    return ready && isConnected();
  }

  bool IRtc::isConnected() const
  {
    return _i2c && _i2c->hasConnect(RTC_ADDR);
  }

  bool IRtc::readDateTime(RtcDateTime& date_time, bool has_century) const
  {
    uint8_t data[RTC_TIME_SIZE];
    if (!_i2c || !_i2c->readRegister8(RTC_ADDR, RTC_TIME_REG, data, sizeof(data)))
      return false;

    const auto decode = [](uint8_t value) -> uint8_t
    { return (value >> 4) * 10u + (value & 0x0Fu); };
    const auto is_bcd = [](uint8_t value) -> bool
    { return (value & 0x0Fu) < 10u && (value >> 4) < 10u; };
    const uint8_t seconds = data[0] & 0x7Fu;
    const uint8_t minutes = data[1] & 0x7Fu;
    const uint8_t hours = data[2] & ((data[2] & 0x40u) ? 0x1Fu : 0x3Fu);
    const uint8_t day = data[4] & 0x3Fu;
    const uint8_t month = data[5] & 0x1Fu;
    if (!is_bcd(seconds) || !is_bcd(minutes) || !is_bcd(hours) || !is_bcd(day) || !is_bcd(month) || !is_bcd(data[6]))
      return false;

    const uint8_t decoded_seconds = decode(seconds);
    const uint8_t decoded_minutes = decode(minutes);
    const uint8_t decoded_hours = decode(hours);
    const uint8_t decoded_day = decode(day);
    const uint8_t decoded_month = decode(month);
    const uint16_t decoded_year = 2000u + decode(data[6]) + ((has_century && (data[5] & 0x80u)) ? 100u : 0u);
    if (decoded_seconds > 59u || decoded_minutes > 59u || decoded_month < 1u || decoded_month > 12u)
      return false;

    if (decoded_day < 1u || decoded_day > daysInMonth(decoded_year, decoded_month))
      return false;

    RtcDateTime result{};
    result.second = decoded_seconds;
    result.minute = decoded_minutes;
    if (data[2] & 0x40u)
    {
      if (decoded_hours < 1u || decoded_hours > 12u)
        return false;

      result.hour = decoded_hours % 12u + ((data[2] & 0x20u) ? 12u : 0u);
    }
    else
    {
      if (decoded_hours > 23u)
        return false;

      result.hour = decoded_hours;
    }
    result.day_of_month = decoded_day;
    result.month = decoded_month;
    result.year = decoded_year;

    date_time = result;
    return true;
  }

  bool IRtc::writeDateTime(const RtcDateTime& date_time, bool has_century, uint8_t seconds_flags) const
  {
    if (date_time.year < 2000u || date_time.year > (has_century ? 2199u : 2099u) ||
        date_time.month < 1u || date_time.month > 12u || date_time.hour > 23u ||
        date_time.minute > 59u || date_time.second > 59u)
      return false;

    if (date_time.day_of_month < 1u || date_time.day_of_month > daysInMonth(date_time.year, date_time.month))
      return false;

    const auto encode = [](uint8_t value) -> uint8_t
    { return (value / 10u << 4) | (value % 10u); };

    const uint8_t data[RTC_TIME_SIZE] = {
        static_cast<uint8_t>(encode(date_time.second) | seconds_flags),
        encode(date_time.minute),
        encode(date_time.hour),
        static_cast<uint8_t>(date_time.dayOfWeek() + 1u),
        encode(date_time.day_of_month),
        static_cast<uint8_t>(encode(date_time.month) | ((has_century && date_time.year >= 2100u) ? 0x80u : 0u)),
        encode(date_time.year % 100u)};
    return _i2c && _i2c->writeRegister8(RTC_ADDR, RTC_TIME_REG, data, sizeof(data));
  }
}  // namespace pixeler
