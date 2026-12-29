#pragma once
#include "../IBmp.h"

namespace pixeler
{
  class BMP280 : public IBmp
  {
  public:
    enum Oversampling : uint8_t
    {
      OVERSAMPLING_1 = 1,
      OVERSAMPLING_2,
      OVERSAMPLING_4,
      OVERSAMPLING_8,
      OVERSAMPLING_16
    };

    /**
     * @brief Створює об'єкт датчика з обраною I2C-адресою.
     *
     * @param address Семибітна адреса 0x76 або 0x77.
     */
    explicit BMP280(uint8_t address = 0x76u);

    /**
     * @brief Ініціалізує BMP280 і зчитує калібрувальні коефіцієнти.
     *
     * @param bus Вказівник на шину I2C (nullptr — шина за замовчуванням, порт 0).
     * @return true Якщо датчик ініціалізовано. false - інакше.
     */
    bool begin(I2C_Bus* bus = nullptr) override;

    /**
     * @brief Встановлює передискретизацію температури й тиску.
     *
     * @param temperature Передискретизація температури.
     * @param pressure Передискретизація тиску.
     * @return true Якщо налаштування допустимі. false - інакше.
     */
    bool setOversampling(Oversampling temperature, Oversampling pressure);

    /**
     * @brief Виконує одноразове вимірювання температури й тиску.
     *
     * @param[out] sample Результат вимірювання.
     * @return true Якщо вимірювання виконано. false - інакше.
     */
    bool read(BmpSample& sample) const override;

  private:
    /**
     * @brief Перевіряє, чи датчик не зайнятий вимірюванням або завантаженням калібрування.
     *
     * @return true Якщо датчик готовий. false - якщо він зайнятий або читання стану не вдалося.
     */
    bool isReady() const;

    I2C_Bus* _i2c{nullptr};
    uint16_t _t1{0};
    int16_t _t2{0};
    int16_t _t3{0};
    uint16_t _p1{0};
    int16_t _p2{0};
    int16_t _p3{0};
    int16_t _p4{0};
    int16_t _p5{0};
    int16_t _p6{0};
    int16_t _p7{0};
    int16_t _p8{0};
    int16_t _p9{0};
    const uint8_t _ADDRESS;
    Oversampling _temperature_oversampling{OVERSAMPLING_1};
    Oversampling _pressure_oversampling{OVERSAMPLING_1};
    bool _is_inited{false};
  };
}  // namespace pixeler
