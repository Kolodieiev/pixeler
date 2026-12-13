#pragma once
#include <inttypes.h>

#include "defines.h"

namespace pixeler
{
#if !defined(ISR_ATTR)
#define ISR_ATTR ICACHE_RAM_ATTR
#endif

  extern uint8_t bcdToUint8(uint8_t value);
  extern uint8_t uint8ToBcd(uint8_t value);
  extern uint8_t bcdToBin24Hour(uint8_t bcd_hour);
  extern uint8_t strToUint8(const char* text);
}  // namespace pixeler
