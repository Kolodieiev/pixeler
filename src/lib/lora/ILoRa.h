/**
 * @file ILoRa.h
 * @brief Абстрактний інтерфейс для керування LoRa-модулями (UART та SPI)
 */
#pragma once

#include <Arduino.h>

namespace pixeler
{
  class ILoRa
  {
  public:
    enum TransmitPower : uint8_t
    {
      TR_POWER_MAX = 0,
      TR_POWER_HIGH,
      TR_POWER_MID,
      TR_POWER_LOW
    };

    enum Mode : uint8_t
    {
      MODE_SLEEP = 0,
      MODE_NORMAL
    };

    enum AirDataRate : uint8_t
    {
      AIR_DATA_RATE_0_3K = 0,
      AIR_DATA_RATE_1_2K = 1,
      AIR_DATA_RATE_2_4K = 2,
      AIR_DATA_RATE_4_8K = 3,
      AIR_DATA_RATE_9_6K = 4,
      AIR_DATA_RATE_19_2K = 5,
      AIR_DATA_RATE_38_4K = 6,
      AIR_DATA_RATE_62_5K = 7
    };

    ILoRa(AirDataRate min_data_rate,
          AirDataRate max_data_rate,
          uint8_t max_pack_len,
          uint8_t max_channel);

    virtual ~ILoRa() = default;

    ILoRa(const ILoRa&) = delete;
    ILoRa& operator=(const ILoRa&) = delete;
    ILoRa(ILoRa&&) = delete;
    ILoRa& operator=(ILoRa&&) = delete;

    /**
     * @brief Ініціалізує шину зв'язку та радіомодуль.
     * Після успішної ініціалізації модуль перебуває у MODE_SLEEP.
     *
     * @return true - Якщо ініціалізацію виконано успішно.
     * @return false - Інакше.
     */
    virtual bool init() = 0;

    /**
     * @brief Деініціалізує модуль та переводить його в режим сну.
     */
    virtual void end() = 0;

    /**
     * @brief Застосовує поточні локальні налаштування (канал, швидкість, потужність) до модуля.
     *
     * @param save_to_flash Зберегти налаштування в енергонезалежну пам'ять модуля (актуально для UART-модулів).
     * @return true - Якщо налаштування успішно застосовано.
     * @return false - Інакше.
     */
    virtual bool applySettings(bool save_to_flash = false) = 0;

    /**
     * @brief Переводить модуль у вказаний режим роботи.
     *
     * @param mode MODE_NORMAL (прийом/передача) або MODE_SLEEP (глибокий сон).
     */
    virtual void setMode(Mode mode) = 0;

    /**
     * @brief Надсилає пакет довільної довжини.
     *
     * @param data Буфер із даними для передачі.
     * @param len Кількість байтів (1 .. getMaxPacketLen()).
     * @return true - Якщо пакет успішно передано.
     * @return false - Інакше.
     */
    virtual bool sendPacket(const uint8_t* data, uint8_t len) = 0;

    /**
     * @brief Надсилає пакет фіксованої довжини, заданої через setPacketLen().
     *
     * @param data Буфер розміром не менше getPacketLen() байтів.
     * @return true - Якщо пакет успішно передано.
     * @return false - Інакше.
     */
    bool sendPacket(const uint8_t* data);

    /**
     * @brief Перевіряє наявність повністю прийнятого пакета (неблокуючий виклик).
     *
     * @return true - Якщо пакет готовий до зчитування.
     * @return false - Інакше.
     */
    virtual bool packetAvailable() = 0;

    /**
     * @brief Зчитує прийнятий пакет у вихідний буфер.
     * Якщо прийнятий пакет перевищує max_len, він відкидається, а метод повертає 0.
     *
     * @param out_buff Вихідний буфер.
     * @param max_len Максимальний розмір вихідного буфера в байтах.
     * @return uint8_t - Фактична кількість зчитаних байтів (0, якщо пакет відсутній або завеликий).
     */
    virtual uint8_t readPacket(uint8_t* out_buff, uint8_t max_len) = 0;

    /**
     * @brief Зчитує пакет фіксованої довжини, заданої через setPacketLen().
     *
     * @param out_buff Вихідний буфер розміром не менше getPacketLen() байтів.
     * @return true - Якщо зчитано рівно getPacketLen() байтів.
     * @return false - Інакше.
     */
    bool readPacket(uint8_t* out_buff);

    /**
     * @brief Очищує вхідний буфер приймача.
     */
    virtual void flushRx() = 0;

    /**
     * @brief Перевіряє апаратний стан зайнятості модуля (AUX або BUSY).
     *
     * @return true - Якщо модуль зайнятий.
     * @return false - Якщо модуль готовий.
     */
    virtual bool isBusy() const = 0;

    /**
     * @brief Повертає максимально допустимий розмір корисного навантаження одного пакета.
     *
     * @return uint8_t
     */
    virtual uint8_t getMaxPacketLen() const;

    /**
     * @brief Повертає рівень сигналу останнього прийнятого пакета (дБм), якщо підтримується модулем.
     *
     * @return int16_t
     */
    virtual int16_t getLastRssi() const;

    /**
     * @brief Повертає відношення сигнал/шум останнього прийнятого пакета (дБ), якщо підтримується модулем.
     *
     * @return int8_t
     */
    virtual int8_t getLastSnr() const;

    /**
     * @brief Встановлює фіксований розмір пакета для роботи з кадрами фіксованої довжини (наприклад, Codec2).
     * Значення 0 переводить прийом у режим змінної довжини.
     *
     * @param len Розмір пакета в байтах (0 .. getMaxPacketLen()).
     * @return true - Якщо значення коректне.
     * @return false - Інакше.
     */
    bool setPacketLen(uint8_t len);

    /**
     * @brief Повертає налаштований розмір пакета.
     *
     * @return uint8_t
     */
    uint8_t getPacketLen() const;

    /**
     * @brief Встановлює номер радіоканалу. Для застосування викличте applySettings().
     *
     * @param channel Номер каналу (0 .. getMaxChannel()). Значення вище максимуму обмежується.
     */
    virtual void setChannel(uint8_t channel);

    /**
     * @brief Повертає локальне значення номера каналу.
     *
     * @return uint8_t
     */
    uint8_t getChannel() const;

    /**
     * @brief Встановлює швидкість передачі в ефірі. Для застосування викличте applySettings().
     *
     * @param rate Швидкість передачі; обмежується діапазоном модуля.
     */
    virtual void setAirDataRate(AirDataRate rate);

    /**
     * @brief Повертає локальне значення швидкості передачі в ефірі.
     *
     * @return AirDataRate
     */
    AirDataRate getAirDataRate() const;

    /**
     * @brief Встановлює рівень потужності передавача. Для застосування викличте applySettings().
     *
     * @param power Рівень потужності.
     */
    virtual void setTransmitPower(TransmitPower power);

    /**
     * @brief Повертає локальне значення потужності передавача.
     *
     * @return TransmitPower
     */
    TransmitPower getTransmitPower() const;

    /**
     * @brief Повертає поточний режим роботи модуля.
     *
     * @return Mode
     */
    Mode getMode() const;

    /**
     * @brief Повертає максимально доступний індекс каналу (діапазон 0 .. getMaxChannel()).
     *
     * @return uint8_t
     */
    uint8_t getMaxChannel() const;

    /**
     * @brief Повертає мінімальну підтримувану швидкість передачі.
     *
     * @return AirDataRate
     */
    AirDataRate getMinAirDataRate() const;

    /**
     * @brief Повертає максимальну підтримувану швидкість передачі.
     *
     * @return AirDataRate
     */
    AirDataRate getMaxAirDataRate() const;

    /**
     * @brief Повертає стан ініціалізації модуля.
     *
     * @return true - Якщо модуль ініціалізовано.
     * @return false - Інакше.
     */
    bool isInited() const;

  protected:
    const AirDataRate _MIN_AIR_DATA_RATE;
    const AirDataRate _MAX_AIR_DATA_RATE;
    const uint8_t _MAX_PACK_LEN;
    const uint8_t _MAX_CHANNEL;

    AirDataRate _air_data_rate{AIR_DATA_RATE_9_6K};
    TransmitPower _transmit_power{TR_POWER_MAX};
    Mode _mode{MODE_SLEEP};
    uint8_t _channel{23};
    uint8_t _packet_len{0};
    bool _is_inited{false};
  };
}  // namespace pixeler
