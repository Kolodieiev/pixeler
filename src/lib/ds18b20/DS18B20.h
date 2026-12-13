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
    /**
     * @brief Скидає шину та перевіряє імпульс присутності.
     *
     * @return true Якщо лінія низька під час перевірки. false - інакше.
     */
    bool reset();

    /**
     * @brief Передає байт молодшим бітом першим.
     *
     * @param value Байт для передачі.
     */
    void writeByte(uint8_t value);

    /**
     * @brief Зчитує байт молодшим бітом першим.
     *
     * @return Прочитаний байт.
     */
    uint8_t readByte();

    /**
     * @brief Передає один біт на шину.
     *
     * @param value Значення біта.
     */
    void writeBit(bool value);

    /**
     * @brief Зчитує один біт із шини.
     *
     * @return true Якщо прочитано одиницю. false - якщо нуль.
     */
    bool readBit();

    /**
     * @brief Вибирає пристрій за його ROM-адресою.
     *
     * @param address Адреса пристрою.
     */
    void select(const Address& address);

    /**
     * @brief Скидає шину, вибирає пристрій і надсилає команду.
     *
     * @param address Адреса пристрою.
     * @param command Команда пристрою.
     * @return true Якщо отримано імпульс присутності. false - інакше.
     */
    bool sendCommand(const Address& address, uint8_t command);

    /**
     * @brief Обчислює CRC-8 для даних 1-Wire.
     *
     * @param data Дані для перевірки.
     * @param length Кількість байтів.
     * @return Обчислене значення CRC.
     */
    uint8_t crc8(const uint8_t* data, uint8_t length) const;

    portMUX_TYPE _timing_lock = portMUX_INITIALIZER_UNLOCKED;
    const uint8_t _PIN;
    bool _is_inited{false};
  };
}  // namespace pixeler
