/**
 * @file I2S_Out_Bus.h
 * @brief Абстрація над бібліотекою I2S для надсилання даних на зовнішню звукову карту
 * @details Не повинен бути реалізований в користувацькому коді.
 * Доступ до класу повинен виконуватися тільки через глобальний об'єкт "_i2s_out".
 * Піни, до яких підключено аудіовихід, налаштовуються в файлі "i2s_config.h"
 */
#pragma once

#include <driver/i2s_std.h>

#include "defines.h"

namespace pixeler
{
  class I2S_Out_Bus
  {
  public:
    I2S_Out_Bus() = default;
    I2S_Out_Bus(const I2S_Out_Bus&) = delete;
    I2S_Out_Bus& operator=(const I2S_Out_Bus&) = delete;
    I2S_Out_Bus(I2S_Out_Bus&&) = delete;
    I2S_Out_Bus& operator=(I2S_Out_Bus&&) = delete;

    /**
     * @brief Ініціалізує 0-вий канал на шині I2S в режимі виводу.
     *
     * @param sample_rate Кількість вибірок за секунду.
     * @return true - Якщо ініціалізацію виконано успішно.
     * @return false - Інакше.
     */
    bool init(uint32_t sample_rate = 16000ul);

    /**
     * @brief Змінює частоту дискретизації.
     * Автоматично вимикає канал перед зміною та вмикає після зміни частоти дискретизації.
     * Також самостійно обнуляє перші 128 байтів буферу I2S.
     *
     * @param sample_rate Кількість вибірок за секунду.
     */
    void reconfigSampleRate(uint32_t sample_rate);

    /**
     * @brief Встановлює формат передачі даних I2S LSB.
     *
     * @param comm_fmt false: I2S communication format за замовчуванням I2S_COMM_FORMAT_I2S_MSB (AC101, PCM5102A)
     * true: I2S_COMM_FORMAT_I2S_LSB для деяких ЦАПів (PT8211)
     */
    void setI2SCommFMT_LSB(bool comm_fmt);

    /**
     * @brief Деініціалізує ініціалізований раніше канал на шині I2S.
     */
    void deinit();

    /**
     * @brief Активує канал виводу аудіоданих на ініціалізованій шині I2S.
     *
     * @return esp_err_t
     */
    esp_err_t enable();

    /**
     * @brief Деактивує канал виводу аудіоданих на ініціалізованій шині I2S.
     */
    void disable();

    /**
     * @brief Очищує буфер каналу аудіовиходу.
     */
    void clearBuffer();

    /**
     * @brief Копіює дані із зовнішнього буфера в буфер шини I2S.
     *
     * @param buffer Зовнішній буфер з 16-бітними PCM-семплами.
     * @param buff_len Кількість int16_t семплів у буфері.
     * @param only_left_chan Прапор, який вказує на тип аудіоданих у буфері.
     * Якщо true - дані перед відтворенням будуть розширені по схемі left_chann -> stereo.
     * Якщо false - дані будуть відтворені в стерео режимі як є.
     * @return size_t - Кількість успішно скопійованих байтів.
     */
    size_t write(const int16_t* buffer, size_t buff_len, bool only_left_chan = false);

    /**
     * @brief Повертає значення прапора, який вказує на стан ініціалізації I2S-каналу аудіовиходу.
     *
     * @return true - Якщо канал було успішно ініціалізовано.
     * @return false - Інакше.
     */
    bool isInited() const;

  private:
    i2s_std_clk_config_t _clk_cfg{};
    i2s_chan_handle_t _i2s_tx_handle{nullptr};

    bool _is_inited{false};
    bool _is_enabled{false};
    bool _comm_fmt{false};
  };

  /**
   * @brief Глобальний об'єкт для виводу аудіо по шині I2S.
   */
  extern I2S_Out_Bus _i2s_out;
}  // namespace pixeler
