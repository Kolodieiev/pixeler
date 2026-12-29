#pragma once
#include <Arduino.h>

namespace pixeler
{
  class I2C_Bus;

  class Tea5767
  {
  public:
    enum Clock : uint8_t
    {
      CLOCK_32768_HZ,
      CLOCK_13_MHZ,
      CLOCK_6_5_MHZ
    };

    enum SearchLevel : uint8_t
    {
      SEARCH_LOW = 1,
      SEARCH_MID = 2,
      SEARCH_HIGH = 3
    };

    struct Settings
    {
      bool mute{false};
      bool mono{false};
      bool mute_right{false};
      bool mute_left{false};
      bool standby{false};
      bool japan_band{false};
      bool high_side_injection{true};
      bool soft_mute{true};
      bool high_cut{true};
      bool stereo_noise_cancelling{true};
      bool de_emphasis_75us{false};
      bool port1{false};
      bool port2{false};
      bool search_indicator{false};
    };

    struct Status
    {
      uint32_t frequency_khz;
      uint8_t signal_level;
      uint8_t if_counter;
      bool ready;
      bool band_limit;
      bool stereo;
    };

    /**
     * @brief Ініціалізує приймач із заданою частотою опорного генератора.
     *
     * @param clock Частота генератора, встановленого на модулі.
     * @param frequency_khz Початкова частота прийому в кГц.
     * @param bus Вказівник на шину I2C (nullptr — шина за замовчуванням, порт 0).
     * @return true Якщо приймач ініціалізовано. false - інакше.
     */
    bool begin(Clock clock, uint32_t frequency_khz = 87500u, I2C_Bus* bus = nullptr);

    /**
     * @brief Застосовує налаштування приймача.
     *
     * @param settings Налаштування приймача.
     * @return true Якщо налаштування застосовано. false - інакше.
     */
    bool configure(const Settings& settings);

    /**
     * @brief Налаштовує приймач на задану частоту.
     *
     * @param frequency_khz Частота прийому в кГц у діапазоні 76000–108000.
     * @return true Якщо частоту задано. false - інакше.
     */
    bool tune(uint32_t frequency_khz);

    /**
     * @brief Запускає апаратний пошук від поточної частоти.
     *
     * @param upwards Напрямок пошуку: true - вгору, false - вниз.
     * @param level Мінімальний рівень сигналу для зупинки пошуку.
     * @return true Якщо пошук запущено. false - інакше.
     */
    bool search(bool upwards, SearchLevel level);

    /**
     * @brief Зупиняє пошук на поточній частоті.
     *
     * @return true Якщо команду зупинки надіслано. false - інакше.
     */
    bool stopSearch();

    /**
     * @brief Зчитує стан і поточну частоту приймача.
     *
     * @param[out] out_status Стан приймача.
     * @return true Якщо стан прочитано. false - інакше.
     */
    bool readStatus(Status& out_status) const;

  private:
    /**
     * @brief Записує керувальні байти та зберігає їх після успіху.
     *
     * @param control Масив із п'яти керувальних байтів.
     * @return true Якщо байти записано. false - інакше.
     */
    bool writeControl(const uint8_t* control);

    I2C_Bus* _i2c{nullptr};
    uint32_t _reference_hz{0u};
    uint8_t _control[5]{};
    bool _is_inited{false};
  };
}  // namespace pixeler
