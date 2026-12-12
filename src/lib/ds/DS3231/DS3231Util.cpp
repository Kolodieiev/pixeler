#include "DS3231Util.h"

#include <stdint.h>

namespace pixeler
{

  uint8_t bcdToUint8(uint8_t value)
  {
    return value - 6 * (value >> 4);
  }

  uint8_t uint8ToBcd(uint8_t value)
  {
    return value + 6 * (value / 10);
  }

  uint8_t bcdToBin24Hour(uint8_t bcd_hour)
  {
    uint8_t hour;
    if (bcd_hour & 0x40)
    {
      const bool is_pm = (bcd_hour & 0x20) != 0;

      hour = bcdToUint8(bcd_hour & 0x1f) % 12u;
      if (is_pm)
        hour += 12;
    }
    else
      hour = bcdToUint8(bcd_hour);

    return hour;
  }

  uint8_t strToUint8(const char* text)
  {
    uint8_t value = 0;

    while ('0' == *text || *text == ' ')
      text++;

    while ('0' <= *text && *text <= '9')
    {
      value *= 10;
      value += *text - '0';
      text++;
    }

    return value;
  }
}  // namespace pixeler
