#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>

namespace pixeler
{
  class DS18B20
  {
  public:
    struct Address
    {
      uint8_t bytes[8];
    };

    /**
     * @brief Створює об'єкт датчика.
     *
     * @param pin GPIO, підключений до лінії даних.
     */
    explicit DS18B20(uint8_t pin);

    DS18B20(const DS18B20&) = delete;
    DS18B20& operator=(const DS18B20&) = delete;

    /**
     * @brief Ініціалізує шину та перевіряє наявність пристроїв.
     *
     * @return true Якщо на шині є відповідь присутності. false - інакше.
     */
    bool begin();

    /**
     * @brief Знаходить адреси датчиків DS18B20 на шині.
     *
     * @param[out] addresses Масив для знайдених адрес.
     * @param capacity Кількість елементів масиву.
     * @param[out] count Кількість знайдених адрес; при помилці дорівнює нулю.
     * @return true Якщо пошук завершено і всі адреси вмістилися. false - при помилці або нестачі місця.
     */
    bool findSensors(Address* addresses, uint8_t capacity, uint8_t& count);

    /**
     * @brief Запускає вимірювання і зчитує температуру вибраного датчика.
     *
     * @param address Адреса датчика, знайдена на шині.
     * @param[out] temperature_c Температура в градусах Цельсія; не змінюється при помилці.
     * @return true Якщо вимірювання та перевірка CRC успішні. false - інакше.
     */
    bool read(const Address& address, float& temperature_c);

  private:
    bool reset();
    void writeByte(uint8_t value);
    uint8_t readByte();
    void writeBit(bool value);
    bool readBit();
    void select(const Address& address);
    uint8_t crc8(const uint8_t* data, uint8_t length) const;

    portMUX_TYPE _timing_lock = portMUX_INITIALIZER_UNLOCKED;
    const uint8_t _PIN;
    bool _is_inited{false};
  };
}  // namespace pixeler
