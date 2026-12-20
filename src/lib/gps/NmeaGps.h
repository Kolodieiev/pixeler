/**
 * @file NmeaGps.h
 * @brief Спільна реалізація приймача NMEA через UART.
 */
#pragma once

#include <HardwareSerial.h>

#include "IGps.h"

namespace pixeler
{
  class NmeaGps : public IGps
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
    explicit NmeaGps(HardwareSerial& serial, int8_t pin_rx, int8_t pin_tx, uint32_t baud_rate);
    ~NmeaGps() override;
    NmeaGps(const NmeaGps&) = delete;
    NmeaGps& operator=(const NmeaGps&) = delete;

    /**
     * @brief Налаштовує та запускає UART приймача.
     *
     * @return true Якщо приймач запущено; false у разі помилки або зайнятого UART.
     */
    bool begin() override;

    /**
     * @brief Зупиняє UART, зайнятий цим приймачем.
     */
    void end() override;

    /**
     * @brief Неблокуюче обробляє доступні байти NMEA.
     */
    void poll() override;

    /**
     * @brief Повертає останній стан приймача.
     *
     * @return Знімок стану GPS.
     */
    GpsFix getFix() const override;

  private:
    /**
     * @brief Позначає позицію і, за потреби, дату недійсними.
     *
     * @param invalidate_date Чи скинути ознаку достовірності дати.
     */
    void invalidatePosition(bool invalidate_date);

    /**
     * @brief Перевіряє checksum отриманого повідомлення та відокремлює її від полів.
     *
     * @return true Якщо checksum коректна; false інакше.
     */
    bool validateChecksum();

    /**
     * @brief Перевіряє та обробляє отримане повідомлення NMEA.
     */
    void parseSentence();

    /**
     * @brief Оновлює стан приймача за перевіреними полями NMEA.
     *
     * @param fields Масив полів повідомлення.
     * @param field_count Кількість полів.
     */
    void parseFields(const char* const* fields, uint8_t field_count);

    /**
     * @brief Оновлює кількість видимих супутників із повідомлення GSV.
     *
     * @param fields Масив полів повідомлення.
     * @param field_count Кількість полів.
     */
    void parseVisibleSatellites(const char* const* fields, uint8_t field_count);

    /**
     * @brief Оновлює позицію, час і кількість супутників із RMC або GGA.
     *
     * @param fields Масив полів повідомлення.
     * @param field_count Кількість полів.
     * @param rmc Чи є повідомлення типу RMC.
     * @param gga Чи є повідомлення типу GGA.
     */
    void parsePosition(const char* const* fields, uint8_t field_count, bool rmc, bool gga);

    /**
     * @brief Перетворює поле координати NMEA на десяткові градуси.
     *
     * @param text Поле координати.
     * @param hemisphere Поле півкулі.
     * @param latitude Чи є координата широтою.
     * @param[out] result Координата в градусах.
     * @return true Якщо координата коректна; false інакше.
     */
    bool parseCoordinate(const char* text, const char* hemisphere, bool latitude, float& result) const;

    /**
     * @brief Перетворює поля дати та часу NMEA на UTC.
     *
     * @param date Поле дати.
     * @param time Поле часу.
     * @param[out] result Прочитані дата та час.
     * @return true Якщо дата й час коректні; false інакше.
     */
    bool parseDateTime(const char* date, const char* time, GpsDateTime& result) const;

  private:
    GpsFix _fix;
    HardwareSerial* _serial;
    const uint32_t _BAUD_RATE;
    const int8_t _PIN_RX;
    const int8_t _PIN_TX;
    char _sentence[128]{};
    uint8_t _length{0};
    bool _receiving{false};
    bool _started{false};
  };
}  // namespace pixeler
