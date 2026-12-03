/**
 * @file IGps.h
 * @brief Спільний інтерфейс джерела координат GPS.
 */
#pragma once

#include <Arduino.h>

namespace pixeler
{
  struct GpsDateTime
  {
    uint32_t updated_at{0};
    uint16_t year{0};
    uint8_t month{0};
    uint8_t day{0};
    uint8_t hour{0};
    uint8_t minute{0};
    uint8_t second{0};
    bool valid{false};
  };

  struct GpsFix
  {
    float latitude{0.0f};
    float longitude{0.0f};
    uint32_t updated_at{0};
    GpsDateTime date_time;
    bool valid{false};
  };

  class IGps
  {
  public:
    virtual ~IGps() = default;

    /**
     * @brief Запускає приймач координат.
     * @return true Якщо ініціалізація успішна.
     */
    virtual bool begin() = 0;

    /**
     * @brief Зупиняє приймач і звільняє його ресурси.
     */
    virtual void end() = 0;

    /**
     * @brief Неблокуюче обробляє доступні дані приймача.
     */
    virtual void poll() = 0;

    /**
     * @brief Повертає останній стан позиції приймача.
     * @return GpsFix Знімок, актуальність якого перевіряється за updated_at.
     */
    virtual GpsFix getFix() const = 0;
  };
}  // namespace pixeler
