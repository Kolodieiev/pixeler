/**
 * @file Neo6m.h
 * @brief Приймач NEO-6M через UART і повідомлення NMEA.
 */
#pragma once

#include <HardwareSerial.h>

#include "IGps.h"

namespace pixeler
{
  class Neo6m final : public IGps
  {
  public:
    explicit Neo6m(HardwareSerial& serial, int8_t pin_rx, int8_t pin_tx, uint32_t baud_rate);
    ~Neo6m() override;
    Neo6m(const Neo6m&) = delete;
    Neo6m& operator=(const Neo6m&) = delete;

    bool begin() override;
    void end() override;
    void poll() override;
    GpsFix getFix() const override;

  private:
    void parseSentence();
    bool parseCoordinate(const char* text, const char* hemisphere, bool latitude, float& result) const;
    bool parseDateTime(const char* date, const char* time, GpsDateTime& result) const;

  private:
    HardwareSerial* _serial;
    GpsFix _fix;
    const uint32_t _BAUD_RATE;
    const int8_t _PIN_RX;
    const int8_t _PIN_TX;
    char _sentence[128]{};
    uint8_t _length{0};
    bool _receiving{false};
    bool _started{false};
  };
}  // namespace pixeler
