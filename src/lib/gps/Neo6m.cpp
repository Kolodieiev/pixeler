#include "Neo6m.h"

namespace pixeler
{
  Neo6m::Neo6m(HardwareSerial& serial, int8_t pin_rx, int8_t pin_tx, uint32_t baud_rate)
      : NmeaGps(serial, pin_rx, pin_tx, baud_rate)
  {
  }

  Neo6m::~Neo6m() = default;
}  // namespace pixeler
