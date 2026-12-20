/**
 * @file Neo6m.h
 * @brief Приймач NEO-6M через UART і повідомлення NMEA.
 */
#pragma once

#include "NmeaGps.h"

namespace pixeler
{
  class Neo6m final : public NmeaGps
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
    explicit Neo6m(HardwareSerial& serial, int8_t pin_rx, int8_t pin_tx, uint32_t baud_rate);
    ~Neo6m() override;
    Neo6m(const Neo6m&) = delete;
    Neo6m& operator=(const Neo6m&) = delete;
  };
}  // namespace pixeler
