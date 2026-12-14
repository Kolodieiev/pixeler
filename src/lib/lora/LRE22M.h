/**
 * @file LRE22M.h
 * @brief Драйвер SPI-модуля LoRa сімейства Ebyte E22-400M30S (SX1268 + PA/LNA 30 дБм + TCXO 32 МГц)
 * @details Підтримує стандартний інтерфейс ILoRa (канали 0..83: 410.125 + CH * 1 МГц, пресети швидкості
 * 0.3..62.5 кбіт/с), а також пряме тонке налаштування частоти, SF/BW/CR, SyncWord та зчитування RSSI/SNR.
 */
#pragma once

#include <SPI.h>

#include <atomic>

#include "ILoRa.h"

namespace pixeler
{
  struct SpiPinConfig
  {
    SPIClass* spi{&SPI};
    uint32_t spi_freq_hz{8000000u};
    int8_t pin_sck{-1};
    int8_t pin_miso{-1};
    int8_t pin_mosi{-1};
    int8_t pin_cs{-1};
    int8_t pin_rst{-1};
    int8_t pin_busy{-1};
    int8_t pin_dio1{-1};
    int8_t pin_rxen{-1};
    int8_t pin_txen{-1};
    bool init_spi_bus{true};
    bool use_dio2_rf_switch{true};
  };

  class LRE22M final : public ILoRa
  {
  public:
    enum SpreadingFactor : uint8_t
    {
      SF_5 = 5,
      SF_6 = 6,
      SF_7 = 7,
      SF_8 = 8,
      SF_9 = 9,
      SF_10 = 10,
      SF_11 = 11,
      SF_12 = 12
    };

    enum Bandwidth : uint8_t
    {
      BW_31_25K = 0x02,
      BW_62_5K = 0x03,
      BW_125K = 0x04,
      BW_250K = 0x05,
      BW_500K = 0x06
    };

    enum CodingRate : uint8_t
    {
      CR_4_5 = 0x01,
      CR_4_6 = 0x02,
      CR_4_7 = 0x03,
      CR_4_8 = 0x04
    };

    /**
     * @brief Створює екземпляр драйвера E22-400M30S (SX1268).
     *
     * @param pins Конфігурація шини SPI, пінів керування (CS, RST, BUSY, DIO1) та RF-перемикача (RXEN, TXEN).
     */
    explicit LRE22M(const SpiPinConfig& pins);

    ~LRE22M() override;

    using ILoRa::sendPacket;
    using ILoRa::readPacket;

    /**
     * @brief Ініціалізує SPI, виконує апаратне скидання SX1268, калібрування TCXO (2.2 В на DIO3)
     * та перевіряє зв'язок із чипом. Після ініціалізації модуль залишається в MODE_SLEEP (warm sleep).
     *
     * @return true - Якщо чип SX1268 успішно ініціалізовано.
     * @return false - Інакше.
     */
    bool init() override;

    /**
     * @brief Від'єднує переривання DIO1, переводить SX1268 у холодний сон та вимикає RF-перемикач.
     */
    void end() override;

    /**
     * @brief Застосовує поточні радіопараметри до SX1268 та зберігає поточний режим роботи.
     *
     * @param save_to_flash Ігнорується (SX1268 не має внутрішньої flash для конфігурації).
     * @return true - Якщо параметри успішно застосовано.
     * @return false - Інакше.
     */
    bool applySettings(bool save_to_flash = false) override;

    /**
     * @brief Переводить модуль у MODE_NORMAL (безперервний RX) або MODE_SLEEP (warm sleep).
     *
     * @param mode Цільовий режим роботи.
     */
    void setMode(Mode mode) override;

    /**
     * @brief Надсилає пакет довжиною 1..255 байтів та повертає модуль у режим прийому.
     * Перед передачею необхідно зчитати або скинути готовий вхідний пакет.
     *
     * @param data Буфер із даними.
     * @param len Довжина корисного навантаження в байтах.
     * @return true - Якщо передачу завершено без таймауту.
     * @return false - Інакше.
     */
    bool sendPacket(const uint8_t* data, uint8_t len) override;

    /**
     * @brief Перевіряє готовність прийнятого валідного пакета (CRC OK).
     * За підключеного DIO1 не звертається до SPI, поки не надійде переривання.
     * До зчитування або скидання готового пакета приймач зупинено.
     *
     * @return true - Якщо пакет готовий до зчитування.
     * @return false - Інакше.
     */
    bool packetAvailable() override;

    /**
     * @brief Зчитує прийнятий пакет безпосередньо з FIFO SX1268 у буфер користувача (zero-copy).
     * Якщо прийнятий пакет перевищує max_len, він відкидається, а метод повертає 0.
     *
     * @param out_buff Вихідний буфер.
     * @param max_len Розмір вихідного буфера.
     * @return uint8_t - Кількість зчитаних байтів (0, якщо пакета немає або він завеликий).
     */
    uint8_t readPacket(uint8_t* out_buff, uint8_t max_len) override;

    /**
     * @brief Скидає прапори прийому та очищує IRQ у SX1268.
     */
    void flushRx() override;

    /**
     * @brief Перевіряє стан апаратного піна BUSY чипа SX1268.
     *
     * @return true - Якщо BUSY == HIGH.
     * @return false - Якщо чип готовий приймати SPI-команди.
     */
    bool isBusy() const override;

    /**
     * @brief Повертає RSSI останнього прийнятого пакета в дБм.
     *
     * @return int16_t
     */
    int16_t getLastRssi() const override;

    /**
     * @brief Повертає SNR останнього прийнятого пакета в дБ.
     *
     * @return int8_t
     */
    int8_t getLastSnr() const override;

    /**
     * @brief Встановлює номер каналу (410.125 + CH * 1 МГц) та скасовує довільну частоту setFrequencyHz().
     *
     * @param channel Номер каналу (0 .. 83).
     */
    void setChannel(uint8_t channel) override;

    /**
     * @brief Встановлює пресет швидкості та скасовує ручні параметри setLoRaParams().
     *
     * @param rate Швидкість передачі в ефірі.
     */
    void setAirDataRate(AirDataRate rate) override;

    /**
     * @brief Встановлює рівень потужності та скасовує ручне значення setChipTxPowerDbm().
     *
     * @param power Рівень потужності.
     */
    void setTransmitPower(TransmitPower power) override;

    /**
     * @brief Задає точну несучу частоту в Гц (діапазон 410000000 .. 493000000 Гц).
     * Для застосування викличте applySettings().
     *
     * @param freq_hz Частота в Гц.
     */
    void setFrequencyHz(uint32_t freq_hz);

    /**
     * @brief Напряму задає параметри модуляції LoRa (SF, BW, CR) замість таблиці AirDataRate.
     * Для застосування викличте applySettings().
     *
     * @param sf Коефіцієнт розширення (SF_5 .. SF_12).
     * @param bw Ширина смуги (BW_31_25K .. BW_500K).
     * @param cr Швидкість кодування (CR_4_5 .. CR_4_8).
     */
    void setLoRaParams(SpreadingFactor sf, Bandwidth bw, CodingRate cr);

    /**
     * @brief Задає вихідну потужність передкаскаду SX1268 у дБм (-9 .. +18 дБм).
     * На E22-400M30S обмеження +18 дБм захищає зовнішній PA (~30 дБм / 1 Вт на антені).
     * Для застосування викличте applySettings().
     *
     * @param dbm Потужність SX1268 у дБм.
     */
    void setChipTxPowerDbm(int8_t dbm);

    /**
     * @brief Задає 16-бітне слово синхронізації LoRa (приватна мережа: 0x1424, публічна: 0x3444).
     * Для застосування викличте applySettings().
     *
     * @param sync_word Слово синхронізації.
     */
    void setSyncWord(uint16_t sync_word);

    /**
     * @brief Вмикає або вимикає апаратний CRC-16 LoRa (за замовчуванням увімкнено).
     * Для застосування викличте applySettings().
     *
     * @param enabled true - CRC увімкнено, false - вимкнено.
     */
    void setCrcEnabled(bool enabled);

  private:
    static void IRAM_ATTR onDio1Isr(void* arg);

    /**
     * @brief Ініціалізує та калібрує радіочип після апаратного скидання.
     *
     * @return true - Якщо радіочип успішно налаштовано.
     * @return false - Якщо чип не відповідає або сталася помилка обміну.
     */
    bool initRadio();
    bool waitWhileBusy() const;
    void wakeUp();
    void enterSleep(uint8_t sleep_cfg);
    void setRfSwitch(bool tx_en, bool rx_en) const;
    bool enterRx();
    bool capturePacket();

    void writeCommand(uint8_t opcode, const uint8_t* params, uint8_t len);
    void readCommand(uint8_t opcode, uint8_t* out_data, uint8_t len);
    void writeRegister(uint16_t addr, const uint8_t* data, uint8_t len);
    void readRegister(uint16_t addr, uint8_t* out_data, uint8_t len);
    void writeBuffer(uint8_t offset, const uint8_t* data, uint8_t len);
    void readBuffer(uint8_t offset, uint8_t* out_data, uint8_t len);

    void setStandby(uint8_t stdby_cfg);
    void setRfFrequency(uint32_t freq_hz);
    void calibrateImage(uint32_t freq_hz);
    void applyModulationParams();
    void applyPacketParams(uint8_t payload_len);
    void applyTxPower(int8_t chip_dbm);
    uint16_t getIrqStatus();
    void clearIrqStatus(uint16_t mask);

    void resolvePresetParams();
    uint32_t resolveFrequencyHz() const;
    int8_t resolveChipTxPowerDbm() const;
    bool needsLdro() const;
    uint32_t calcTxTimeoutMs(uint8_t payload_len) const;

    SPISettings _spi_settings;
    SpiPinConfig _pins;
    uint32_t _custom_freq_hz{0};
    uint16_t _sync_word{0x1424u};
    int16_t _last_rssi{0};
    int8_t _last_snr{0};
    int8_t _custom_tx_power_dbm{0};
    SpreadingFactor _sf{SF_7};
    Bandwidth _bw{BW_250K};
    CodingRate _cr{CR_4_5};
    uint8_t _rx_buf_offset{0};
    uint8_t _rx_ready_len{0};
    uint8_t _configured_payload_len{255u};
    std::atomic<bool> _dio1_triggered{false};
    bool _rx_ready{false};
    bool _crc_enabled{true};
    bool _use_custom_rf_params{false};
    bool _use_custom_freq{false};
    bool _use_custom_power{false};
    bool _io_ok{true};
    bool _rx_active{false};
  };
}  // namespace pixeler
