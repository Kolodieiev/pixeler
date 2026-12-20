#include "Atgm336h.h"

namespace pixeler
{
  Atgm336h::Atgm336h(HardwareSerial& serial, int8_t pin_rx, int8_t pin_tx, uint32_t baud_rate)
      : NmeaGps(serial, pin_rx, pin_tx, baud_rate)
  {
  }

  Atgm336h::~Atgm336h() = default;
}  // namespace pixeler
