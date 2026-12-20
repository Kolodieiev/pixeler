/**
 * @file Atgm336h.h
 * @brief Приймач ATGM336H через UART і повідомлення NMEA.
 */
#pragma once

#include "NmeaGps.h"

namespace pixeler
{
  class Atgm336h final : public NmeaGps
  {
  public:
    /**
     * @brief Створює приймач на заданому UART.
     *
     * @param serial UART, який має існувати довше за приймач.
     * @param pin_rx Контакт приймання даних.
     * @param pin_tx Контакт передавання даних.
     * @param baud_rate Швидкість UART.
     */
    explicit Atgm336h(HardwareSerial& serial, int8_t pin_rx, int8_t pin_tx, uint32_t baud_rate);
    ~Atgm336h() override;
    Atgm336h(const Atgm336h&) = delete;
    Atgm336h& operator=(const Atgm336h&) = delete;
  };
}  // namespace pixeler
