/**
 * @file ILoRaUart.h
 * @brief Абстрактний базовий клас для UART-модулів LoRa сімейства Ebyte (E32, E220)
 */
#pragma once

#include <HardwareSerial.h>

#include "ILoRa.h"

namespace pixeler
{
  struct UartPinConfig
  {
    HardwareSerial* serial{&Serial1};
    int8_t pin_rx{-1};  // Пін RX мікроконтролера (з'єднується з TXD модуля)
    int8_t pin_tx{-1};  // Пін TX мікроконтролера (з'єднується з RXD модуля)
    int8_t pin_m0{-1};
    int8_t pin_m1{-1};
    int8_t pin_aux{-1};
  };

  class ILoRaUart : public ILoRa
  {
  public:
    ILoRaUart(const UartPinConfig& pins,
              AirDataRate min_data_rate,
              AirDataRate max_data_rate,
              uint8_t max_pack_len,
              uint8_t max_channel);

    ~ILoRaUart() override;

    using ILoRa::sendPacket;
    using ILoRa::readPacket;

    /**
     * @brief Ініціалізує UART1 або UART2 та перевіряє зв'язок із модулем.
     * Після ініціалізації модуль залишається в MODE_SLEEP до виклику setMode(MODE_NORMAL).
     * Перед переходом у MODE_NORMAL необхідно успішно викликати applySettings().
     *
     * @return true - Якщо модуль відповів на читання регістрів.
     * @return false - Інакше.
     */
    bool init() override;

    /**
     * @brief Переводить модуль у режим сну та завершує роботу UART.
     */
    void end() override;

    /**
     * @brief Записує налаштування в регістри модуля та повертає його в попередній режим роботи.
     *
     * @param save_to_flash true - зберегти у flash модуля (0xC0), false - тимчасово в ОЗП (0xC2).
     * @return true - Якщо запис підтверджено модулем.
     * @return false - Інакше.
     */
    bool applySettings(bool save_to_flash = false) override;

    /**
     * @brief Перемикає режим роботи модуля через піни M0/M1 та швидкість UART.
     *
     * @param mode MODE_NORMAL (115200 бод, M0=0, M1=0) або MODE_SLEEP (9600 бод, M0=1, M1=1).
     */
    void setMode(Mode mode) override;

    /**
     * @brief Надсилає пакет даних по UART.
     * Якщо увімкнено фреймінг, автоматично додає синхрозаголовок, довжину та CRC-8.
     *
     * @param data Буфер із даними.
     * @param len Довжина даних (1 .. getMaxPacketLen()).
     * @return true - Якщо пакет передано в UART.
     * @return false - Інакше.
     */
    bool sendPacket(const uint8_t* data, uint8_t len) override;

    /**
     * @brief Виконує неблокуючий прийом байтів із UART та перевіряє готовність повного пакета.
     *
     * @return true - Якщо повний валідний пакет готовий до зчитування.
     * @return false - Інакше.
     */
    bool packetAvailable() override;

    /**
     * @brief Копіює прийнятий пакет у буфер користувача.
     * Якщо прийнятий пакет перевищує max_len, він відкидається, а метод повертає 0.
     *
     * @param out_buff Вихідний буфер.
     * @param max_len Розмір вихідного буфера.
     * @return uint8_t - Кількість скопійованих байтів (0, якщо пакета немає або він завеликий).
     */
    uint8_t readPacket(uint8_t* out_buff, uint8_t max_len) override;

    /**
     * @brief Очищує апаратний буфер UART та внутрішній стан приймача.
     */
    void flushRx() override;

    /**
     * @brief Перевіряє стан піна AUX.
     *
     * @return true - Якщо AUX == LOW (модуль зайнятий).
     * @return false - Якщо AUX == HIGH або пін AUX не підключено.
     */
    bool isBusy() const override;

    /**
     * @brief Повертає максимальний розмір корисного навантаження з урахуванням стану фреймінгу.
     *
     * @return uint8_t
     */
    uint8_t getMaxPacketLen() const override;

    /**
     * @brief Вмикає або вимикає легкий 4-байтовий фреймінг [0xAA, 0x55, len, payload..., crc8].
     * Увімкнений режим (за замовчуванням) захищає голосовий потік Codec2 від розсинхронізації та битих пакетів.
     *
     * @param enabled true - використовувати фреймінг, false - прозорий режим без заголовків.
     */
    void setFramingEnabled(bool enabled);

    /**
     * @brief Повертає стан фреймінгу пакетів.
     *
     * @return true - Якщо фреймінг увімкнено.
     * @return false - Інакше.
     */
    bool isFramingEnabled() const;

  protected:
    /**
     * @brief Очікує завершення поточної операції модуля (AUX == HIGH) з таймаутом.
     *
     * @return true - Якщо модуль звільнився в межах таймауту.
     * @return false - Якщо вичерпано таймаут.
     */
    bool waitWhileBusy() const;

    /**
     * @brief Очікує надходження заданої кількості байтів відповіді в режимі конфігурації.
     *
     * @param resp_size Очікувана кількість байтів.
     * @return true - Якщо байти надійшли вчасно.
     * @return false - Якщо вичерпано таймаут.
     */
    bool waitResponse(size_t resp_size) const;

    /**
     * @brief Готує тіньові регістри конкретного модуля перед записом.
     */
    virtual void configShadowReg() = 0;

    /**
     * @brief Записує тіньові регістри в модуль (викликається в режимі конфігурації).
     *
     * @param save_to_flash true - зберегти постійно (0xC0), false - тимчасово (0xC2).
     * @return true - Якщо модуль підтвердив запис.
     * @return false - Інакше.
     */
    virtual bool writeRegisters(bool save_to_flash) = 0;

    /**
     * @brief Читає поточні регістри модуля (викликається в режимі конфігурації).
     *
     * @return true - Якщо регістри успішно зчитано.
     * @return false - Інакше.
     */
    virtual bool readRegisters() = 0;

    /**
     * @brief Повертає повний розмір пакета на лінії (з урахуванням оверхеду фреймінгу).
     *
     * @param payload_len Розмір корисного навантаження.
     * @return uint8_t
     */
    uint8_t calcWireLen(uint8_t payload_len) const;

    HardwareSerial* _serial;

  private:
    enum RxFrameState : uint8_t
    {
      RX_SYNC_0 = 0,
      RX_SYNC_1,
      RX_LEN,
      RX_PAYLOAD,
      RX_CRC
    };

    /**
     * @brief Перемикає апаратний режим модуля та переналаштовує UART.
     *
     * @param mode Режим, у який потрібно перевести модуль.
     * @return true - Якщо перемикання виконано успішно.
     * @return false - Якщо модуль не готовий або UART не запущено.
     */
    bool enterMode(Mode mode);
    void pollRx();
    void resetRxState();
    static uint8_t calcCrc8(uint8_t init_byte, const uint8_t* data, uint8_t len);

    uint32_t _last_rx_byte_ms{0};
    UartPinConfig _pins;
    uint8_t _rx_buf[200]{};
    RxFrameState _rx_state{RX_SYNC_0};
    uint8_t _rx_pos{0};
    uint8_t _rx_expected_len{0};
    uint8_t _rx_ready_len{0};
    bool _rx_ready{false};
    bool _use_framing{true};
    bool _uart_started{false};
    bool _settings_valid{false};
  };
}  // namespace pixeler
